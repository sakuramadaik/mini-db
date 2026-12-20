#include "storage/checkpoint_manager.h"
#include "storage/database_manager.h"
#include "storage/page_allocator.h"
#include <assert.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

static Database db;
static bool stop_after_sync;
static const char path[] = "checkpoint.db";

int __real_file_sync_db(DiskManager *);
int __wrap_file_sync_db(DiskManager *disk)
{
    int rc = __real_file_sync_db(disk);
    if (stop_after_sync && !rc)
        _exit(42); // Data is durable but the CHECKPOINT marker is still absent.
    return rc;
}

static void store(PageId id, unsigned char value)
{
    Page p;
    assert(!buffer_load(&db.buffer, id, &p));
    p.data[0] = value;
    assert(!buffer_store(&db.buffer, &p));
}

static void check(PageId id, unsigned char cached, unsigned char disk)
{
    Page p;
    assert(!buffer_load(&db.buffer, id, &p) && p.data[0] == cached);
    assert(!disk_read_page(&db.disk, id, &p) && p.data[0] == disk);
}

static void crash(bool during_checkpoint)
{
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        assert(!database_open(&db, path));
        assert(!transaction_begin(&db));
        if (!during_checkpoint) {
            Page p;
            assert(!db.log.history.checkpoint_lsn);
            assert(!page_allocate(&db, HEAP_PAGE, 1, &p));
            assert(!page_allocate(&db, HEAP_PAGE, 1, &p));
        }
        store(1, during_checkpoint ? 50 : 10);
        assert(!transaction_commit(&db));
        assert(db.log.durable_lsn == db.log.history.last_lsn);
        if (during_checkpoint) {
            stop_after_sync = true;
            checkpoint_execute(&db);
            _exit(1);
        }
        check(1, 10, 0);
        _exit(42);
    }
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 42);
}

int main(void)
{
    crash(false);
    assert(!database_open(&db, path));
    check(1, 10, 10);
    LSN first = db.log.history.checkpoint_lsn;
    assert(first && first == db.log.durable_lsn);
    assert(!transaction_begin(&db));
    store(1, 20);
    store(2, 21);
    assert(checkpoint_execute(&db) == -1);
    assert(!transaction_commit(&db));
    check(1, 20, 10);
    assert(!transaction_begin(&db));
    check(1, 20, 10);
    store(1, 30);
    assert(!transaction_rollback(&db));
    check(1, 20, 20);
    check(2, 21, 0); // An unrelated committed dirty frame must survive rollback.

    int fd = db.disk.fd;
    db.disk.fd = -1;
    assert(checkpoint_execute(&db) == -1 && db.log.history.checkpoint_lsn == first);
    db.disk.fd = fd;
    int wal = db.log.fd;
    db.log.fd = -1;
    assert(checkpoint_execute(&db) == -1 && db.log.history.checkpoint_lsn == first);
    db.log.fd = wal;
    assert(!checkpoint_execute(&db));
    check(2, 21, 21);
    assert(db.log.history.checkpoint_lsn == db.log.durable_lsn && db.log.durable_lsn > first);
    assert(!transaction_begin(&db));
    store(2, 40);
    assert(!database_close(&db));
    crash(true);
    LogManager log;
    assert(!log_open(&log, path, db.disk.database_id));
    assert(log.history.checkpoint_lsn && log.history.checkpoint_lsn < log.history.last_lsn);
    assert(!log_close(&log));
    assert(!database_open(&db, path));
    check(1, 50, 50);
    check(2, 21, 21);
    assert(!database_close(&db));
    puts("[PASS] NO-FORCE, rollback isolation, checkpoint failure and restart");
}
