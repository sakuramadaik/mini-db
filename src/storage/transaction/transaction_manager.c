#include "storage/database_manager.h"
#include "../disk/file_io.h"
#include "../buffer/buffer_update.h"
#include <stdlib.h>

static void finish(TransactionManager *tx)
{
    free(tx->undo);
    *tx = (TransactionManager){.transaction_id = tx->transaction_id};
}

int transaction_begin(Database *db)
{
    if (db->transaction.transaction_id == UINT64_MAX)
        return -1;
    if (db->transaction.state != TX_IDLE || buffer_has_pins(&db->buffer) || database_sync(db))
        return -1;
    const DiskManager *d = &db->disk;
    db->transaction = (TransactionManager){
        .state = TX_ACTIVE, .transaction_id = db->transaction.transaction_id + 1,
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
        if (tx->undo[i].h.id == before->h.id)
            return 0;

    if (tx->count == tx->capacity) {
        if (tx->capacity > SIZE_MAX / sizeof(Page) / 2)
            return transaction_write_result(tx, -1);
        size_t capacity = tx->capacity ? tx->capacity * 2 : 4;
        Page *pages = realloc(tx->undo, capacity * sizeof(Page));
        if (!pages)
            return transaction_write_result(tx, -1);
        tx->undo = pages;
        tx->capacity = capacity;
    }
    tx->undo[tx->count++] = *before;
    return 0;
}

int transaction_commit(Database *db)
{
    TransactionManager *tx = &db->transaction;
    if (tx->state != TX_ACTIVE || buffer_has_pins(&db->buffer))
        return -1;
    if (database_sync(db))
        return -1;
    finish(tx);
    return 0;
}

int transaction_rollback(Database *db)
{
    TransactionManager *tx = &db->transaction;
    if (tx->state == TX_IDLE || buffer_discard_all(&db->buffer))
        return -1;

    // Retain all images on I/O failure so the caller can retry rollback.
    tx->state = TX_FAILED;
    fsm_destroy(&db->fsm);
    DiskManager *d = &db->disk;
    for (size_t i = 0; i < tx->count; i++) {
        const Page *page = &tx->undo[i];
        if (disk_write_page(d, page->h.id, page))
            return -1;
    }
    if (file_truncate_pages(d, tx->page_count))
        return -1;
    d->catalog = tx->catalog;
    d->free_head = tx->free_head;
    d->next_table = tx->next_table;
    if (file_sync_db(d))
        return -1;
    db->rollback_generation++;
    finish(tx);
    return 0;
}
