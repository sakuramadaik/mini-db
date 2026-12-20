#include "storage/database_manager.h"
#include "storage/page_allocator.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    LSN undo, redo;
    unsigned updates;
} Counts;

static int inspect(uint64_t offset, const LogRecord *r, void *arg)
{
    (void)offset;
    Counts *c = arg;
    if (r->transaction_id != 2)
        return 0;
    if (r->type == LOG_UNDO) {
        assert(!c->undo && r->page_id == 1);
        c->undo = r->lsn;
    }
    if (r->type == LOG_REDO) {
        Page p;
        memcpy(&p, r->payload, sizeof p);
        assert(p.h.page_lsn == r->lsn && p.h.id == 1);
        c->updates++;
        assert(p.data[0] == c->updates);
        c->redo = r->lsn;
    }
    return 0;
}

static void check_steal(Database *db)
{
    Page p, disk;
    assert(!transaction_begin(db));
    for (unsigned i = 0; i <= BUFFER_FRAMES; i++)
        assert(!page_allocate(db, HEAP_PAGE, 1, &p));
    assert(db->log.durable_lsn >= db->disk.metadata_lsn);
    assert(!transaction_commit(db));
    assert(!transaction_begin(db));
    assert(!buffer_load(&db->buffer, 1, &p));
    for (unsigned i = 1; i <= 3; i++) {
        p.data[0] = i;
        assert(!buffer_store(&db->buffer, &p));
        if (i == 2) {
            for (PageId id = 2; id <= BUFFER_FRAMES + 1; id++)
                assert(!buffer_load(&db->buffer, id, &disk));
            assert(!disk_read_page(&db->disk, 1, &disk));
            assert(disk.data[0] == 2 && disk.h.page_lsn <= db->log.durable_lsn);
            assert(!buffer_load(&db->buffer, 1, &p));
        }
    }
    Counts c = {0};
    assert(!log_scan(&db->log, inspect, &c));
    assert(c.updates == 3 && db->transaction.count == 1 && db->transaction.undo[0].lsn == c.undo);
    assert(!transaction_commit(db));
    assert(db->log.durable_lsn == c.redo + 1);
    assert(!disk_read_page(&db->disk, 1, &disk) && disk.h.page_lsn < c.redo);
    assert(!database_sync(db));
    assert(!disk_read_page(&db->disk, 1, &disk) && disk.h.page_lsn == c.redo);
}

static void check_failures(Database *db)
{
    Page p, before;
    int fd = db->log.fd;
    assert(!transaction_begin(db));
    assert(!buffer_load(&db->buffer, 1, &p));
    before = p;
    p.data[0]++;
    assert(!buffer_store(&db->buffer, &p));
    db->log.fd = -1;
    assert(buffer_flush(&db->buffer) == -1);
    for (PageId id = 2; id <= BUFFER_FRAMES; id++)
        assert(!buffer_load(&db->buffer, id, &p));
    assert(buffer_load(&db->buffer, BUFFER_FRAMES + 1, &p) == -1);
    assert(!disk_read_page(&db->disk, 1, &p) && !memcmp(&p, &before, sizeof p));
    assert(database_sync(db) == -1 && db->transaction.state == TX_FAILED);
    db->log.fd = fd;
    assert(!transaction_rollback(db));

    assert(!transaction_begin(db));
    db->log.fd = -1;
    assert(page_allocate(db, HEAP_PAGE, 1, &p) == -1);
    uint32_t count;
    assert(!disk_get_page_count(&db->disk, &count) && count == BUFFER_FRAMES + 2);
    db->log.fd = fd;
    assert(!transaction_rollback(db));

    assert(!transaction_begin(db));
    assert(!buffer_load(&db->buffer, 1, &p));
    before = p;
    p.data[0]++;
    assert(!buffer_store(&db->buffer, &p));
    // Force REDO registration to fail after the first successful edit.
    LSN last = db->log.history.last_lsn;
    db->log.history.last_lsn = UINT64_MAX;
    p.data[0]++;
    assert(buffer_store(&db->buffer, &p) == -1 && db->transaction.state == TX_FAILED);
    db->log.history.last_lsn = last;
    assert(buffer_flush(&db->buffer) == -1);
    assert(!disk_read_page(&db->disk, 1, &p) && !memcmp(&p, &before, sizeof p));
    assert(!transaction_rollback(db));

    assert(!transaction_begin(db));
    assert(!database_sync(db));
    db->log.fd = -1; // Only the COMMIT record remains to be written.
    assert(transaction_commit(db) == -1 && db->transaction.state == TX_COMMITTING);
    db->log.fd = fd;
    assert(transaction_rollback(db) == -1 && database_sync(db) == -1);
    assert(buffer_load(&db->buffer, 1, &p) == -1);
    assert(database_close(db) == -1);
    assert(!database_open(db, "wal.db") && !db->log.history.active);
    assert(!database_close(db));
}

int main(void)
{
    Database db;
    assert(!database_open(&db, "wal.db"));
    check_steal(&db);
    assert(!database_close(&db));
    assert(!database_open(&db, "wal.db") && db.transaction.transaction_id == 2);
    check_failures(&db);
    puts("[PASS] WAL before STEAL, NO-FORCE, extension, failed sync and uncertain commit");
}
