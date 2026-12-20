#include "storage/database_manager.h"
#include "storage/page_allocator.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    Database *db;
    LSN begin, undo[2];
    unsigned step;
} Check;

static int check_abort(uint64_t offset, const LogRecord *r, void *ctx)
{
    (void)offset;
    Check *c = ctx;
    if (r->transaction_id != 2 || (!c->step && r->type != LOG_ABORT))
        return 0;
    static const LogType order[] = {LOG_ABORT, LOG_CLR, LOG_CLR, LOG_CLR_META, LOG_END};
    assert(c->step < sizeof order / sizeof *order && r->type == order[c->step]);
    LSN source;
    if (r->type == LOG_CLR) {
        PageId id = 3 - c->step;
        memcpy(&source, r->payload, sizeof source);
        assert(r->page_id == id && source == c->undo[id - 1]);
        Page p;
        assert(!disk_read_page(&c->db->disk, id, &p));
        assert(p.h.page_lsn == r->lsn && p.h.type == HEAP_PAGE);
        assert(!memcmp(&p, r->payload + sizeof source, sizeof p));
    } else if (r->type == LOG_CLR_META) {
        memcpy(&source, r->payload, sizeof source);
        uint32_t expected[] = {3, 0, 0, 1};
        assert(source == c->begin && r->lsn == c->db->disk.metadata_lsn);
        assert(!memcmp(r->payload + sizeof source, expected, sizeof expected));
    }
    c->step++;
    return 0;
}

int main(void)
{
    Database db;
    Page p;
    assert(!database_open(&db, "clr.db"));
    assert(!transaction_begin(&db));
    for (int i = 0; i < 2; i++)
        assert(!page_allocate(&db, HEAP_PAGE, 1, &p));
    assert(!transaction_commit(&db));
    assert(!transaction_begin(&db));
    assert(!page_allocate(&db, HEAP_PAGE, 1, &p));
    assert(!page_release(&db, 1) && !page_release(&db, 2));
    assert(!database_sync(&db));
    TransactionManager *tx = &db.transaction;
    assert(tx->count == 2);
    Check c = {.db = &db, .begin = tx->begin_lsn, .undo = {tx->undo[0].lsn, tx->undo[1].lsn}};
    int wal = db.log.fd, disk = db.disk.fd;
    db.log.fd = -1;
    assert(transaction_rollback(&db) == -1 && tx->state == TX_ABORTING);
    LSN pending = tx->pending_clr;
    assert(pending && db.log.durable_lsn < pending);
    assert(!disk_read_page(&db.disk, 2, &p) && p.h.type == FREE_PAGE);
    assert(transaction_commit(&db) == -1 && buffer_load(&db.buffer, 1, &p) == -1);
    db.log.fd = wal;
    db.disk.fd = -1;
    assert(transaction_rollback(&db) == -1 && tx->pending_clr == pending);
    assert(db.log.durable_lsn == pending && tx->count == 2);
    db.disk.fd = disk;
    assert(!transaction_rollback(&db));
    assert(db.log.durable_lsn == db.log.history.last_lsn);
    assert(!database_close(&db) && !database_open(&db, "clr.db"));
    assert(db.disk.page_count == 3 && !db.disk.free_head);
    assert(!log_scan(&db.log, check_abort, &c) && c.step == 5);

    // Appended pages have no UNDO. A failed CLR_META sync must prevent truncation.
    assert(!transaction_begin(&db));
    assert(!page_allocate(&db, HEAP_PAGE, 1, &p));
    wal = db.log.fd;
    db.log.fd = -1;
    assert(transaction_rollback(&db) == -1 && tx->clr_meta > db.log.durable_lsn);
    LSN meta = tx->clr_meta;
    uint32_t count;
    assert(!disk_get_page_count(&db.disk, &count) && count == 4);
    db.log.fd = wal;
    assert(!transaction_rollback(&db) && db.disk.metadata_lsn == meta);
    assert(db.log.durable_lsn == meta + 1 && db.disk.page_count == 3);
    assert(!database_close(&db));
    puts("[PASS] reverse CLR, durable page and metadata compensation, retry and END");
}
