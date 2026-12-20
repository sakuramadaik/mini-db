#include "storage/database_manager.h"
#include "../disk/file_io.h"
#include "../buffer/buffer_update.h"
#include <stdlib.h>
#include <string.h>

static void finish(TransactionManager *tx)
{
    free(tx->undo);
    *tx = (TransactionManager){.transaction_id = tx->transaction_id};
}

static int append_metadata(Database *db, LogType type, PageId count, LSN *lsn)
{
    DiskManager *d = &db->disk;
    uint32_t image[] = {count, d->catalog, d->free_head, d->next_table};
    return log_append(&db->log, type, 0, image, sizeof image, lsn);
}

int transaction_log_metadata(Database *db, PageId count)
{
    if (db->transaction.state != TX_ACTIVE)
        return -1;
    int rc = append_metadata(db, LOG_META_UPDATE, count, &db->disk.metadata_lsn);
    return transaction_write_result(&db->transaction, rc);
}

int transaction_begin(Database *db)
{
    if (db->transaction.transaction_id == UINT64_MAX)
        return -1;
    if (db->transaction.state != TX_IDLE || buffer_has_pins(&db->buffer) || database_sync(db))
        return -1;
    const DiskManager *d = &db->disk;
    LSN begin;
    if (append_metadata(db, LOG_BEGIN, d->page_count, &begin))
        return -1;
    db->transaction = (TransactionManager){
        .state = TX_ACTIVE, .transaction_id = db->log.history.last_tx_id,
        .log = &db->log, .begin_lsn = begin,
        .catalog = d->catalog, .free_head = d->free_head,
        .page_count = d->page_count, .next_table = d->next_table
    };
    return 0;
}

int transaction_write_result(TransactionManager *tx, int result)
{
    if (result && tx->state == TX_ACTIVE)
        tx->state = TX_FAILED;
    return result;
}

int transaction_record_undo(TransactionManager *tx, const Page *before)
{
    if (tx->state != TX_ACTIVE)
        return -1;
    // Appended pages disappear when the file is truncated.
    if (before->h.id >= tx->page_count)
        return 0;
    for (size_t i = 0; i < tx->count; i++)
        if (tx->undo[i].page.h.id == before->h.id)
            return 0;

    if (tx->count == tx->capacity) {
        if (tx->capacity > SIZE_MAX / sizeof(UndoEntry) / 2)
            return transaction_write_result(tx, -1);
        size_t capacity = tx->capacity ? tx->capacity * 2 : 4;
        UndoEntry *pages = realloc(tx->undo, capacity * sizeof(UndoEntry));
        if (!pages)
            return transaction_write_result(tx, -1);
        tx->undo = pages;
        tx->capacity = capacity;
    }
    UndoEntry *entry = &tx->undo[tx->count];
    if (log_append(tx->log, LOG_UNDO, before->h.id, before, sizeof *before, &entry->lsn))
        return transaction_write_result(tx, -1);
    entry->page = *before;
    tx->count++;
    return 0;
}

int transaction_commit(Database *db)
{
    TransactionManager *tx = &db->transaction;
    if (tx->state != TX_ACTIVE || buffer_has_pins(&db->buffer))
        return -1;
    if (database_sync(db))
        return -1;
    LSN commit;
    if (log_append(tx->log, LOG_COMMIT, 0, NULL, 0, &commit))
        return transaction_write_result(tx, -1);
    tx->state = TX_COMMITTING;
    if (log_flush_until(tx->log, commit)) {
        free(tx->undo);
        tx->undo = NULL;
        tx->count = tx->capacity = 0;
        return -1;
    }
    finish(tx);
    return 0;
}

static int restore_pages(Database *db)
{
    TransactionManager *tx = &db->transaction;
    // Pop only after a successful write. A retry reuses the same durable CLR.
    while (tx->count) {
        const UndoEntry *entry = &tx->undo[tx->count - 1];
        Page restored = entry->page;
        if (!tx->pending_clr &&
            log_append_clr(tx->log, entry->lsn, &restored, &tx->pending_clr))
            return -1;
        restored.h.page_lsn = tx->pending_clr;
        if (log_flush_until(tx->log, tx->pending_clr) ||
            file_write_frame(&db->disk, &restored))
            return -1;
        tx->pending_clr = 0;
        tx->count--;
    }
    return 0;
}

static int restore_metadata(Database *db)
{
    TransactionManager *tx = &db->transaction;
    DiskManager *d = &db->disk;
    if (!tx->clr_meta) {
        uint32_t image[] = {tx->page_count, tx->catalog, tx->free_head, tx->next_table};
        uint8_t payload[sizeof tx->begin_lsn + sizeof image];
        memcpy(payload, &tx->begin_lsn, sizeof tx->begin_lsn);
        memcpy(payload + sizeof tx->begin_lsn, image, sizeof image);
        if (log_append(tx->log, LOG_CLR_META, 0, payload, sizeof payload, &tx->clr_meta))
            return -1;
    }
    if (!tx->metadata_restored) {
        if (log_flush_until(tx->log, tx->clr_meta) || file_truncate_pages(d, tx->page_count))
            return -1;
        d->catalog = tx->catalog;
        d->free_head = tx->free_head;
        d->next_table = tx->next_table;
        d->metadata_lsn = tx->clr_meta;
        tx->metadata_restored = true;
    }
    return file_sync_db(d);
}

int transaction_rollback(Database *db)
{
    TransactionManager *tx = &db->transaction;
    if (tx->state != TX_ABORTING) {
        if ((tx->state != TX_ACTIVE && tx->state != TX_FAILED) ||
            buffer_discard_all(&db->buffer))
            return -1;
        tx->state = TX_ABORTING;
        fsm_destroy(&db->fsm);
    }
    if (!tx->abort_lsn && log_append(tx->log, LOG_ABORT, 0, NULL, 0, &tx->abort_lsn))
        return -1;
    if (!tx->end_lsn) {
        if (restore_pages(db) || restore_metadata(db) ||
            log_append(tx->log, LOG_END, 0, NULL, 0, &tx->end_lsn))
            return -1;
    }
    if (log_flush_until(tx->log, tx->end_lsn))
        return -1;
    db->rollback_generation++;
    finish(tx);
    return 0;
}
