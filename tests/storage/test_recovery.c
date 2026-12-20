#define _POSIX_C_SOURCE 200809L
#include "storage/database_manager.h"
#include "storage/record_manager.h"
#include "storage/table_scan.h"
#include <assert.h>
#include <stdio.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

static const Schema schema = {.column_count = 1,
    .columns = {{.name = "id", .type = TYPE_INT, .primary_key = true}}};
static const char path[] = "recover.db";
static Database db;
static Table table;
enum Stop { NONE, REDO_WRITE, UNDO_SYNC, META_SYNC, INTERRUPT_ROLLBACK, UPDATE };
static enum Stop stop;

// Linker wrappers stop the child after actual I/O without production failpoints.
int __real_disk_write_page(DiskManager *, PageId, const void *);
int __wrap_disk_write_page(DiskManager *d, PageId id, const void *data)
{
    int rc = __real_disk_write_page(d, id, data);
    if (!rc && stop == REDO_WRITE)
        _exit(42);
    return rc;
}

int __real_log_flush_until(LogManager *, LSN);
int __wrap_log_flush_until(LogManager *log, LSN target)
{
    int rc = __real_log_flush_until(log, target);
    if (!rc && target && ((stop == UNDO_SYNC && target == db.transaction.pending_clr) ||
                          (stop == META_SYNC && target == db.transaction.clr_meta)))
        _exit(42);
    return rc;
}

static void insert(unsigned key)
{
    Value v = {.type = TYPE_INT, .integer = key};
    RecordId rid;
    assert(!table_insert(table, &v, 1, &rid));
}

static void crash(enum Stop point)
{
    pid_t child = fork();
    assert(child >= 0);
    if (!child) {
        stop = point;
        assert(!database_open(&db, path));
        assert(point == UPDATE || point == INTERRUPT_ROLLBACK);
        assert(!database_open_table(&db, "t", &table));
        assert(!transaction_begin(&db));
        for (unsigned i = 0; i < 180; i++)
            assert(!table_delete(table, i));
        assert(db.disk.free_head);
        PageId reused = db.disk.free_head;
        Table temp;
        assert(!database_create_table(&db, "temp", &schema, &temp));
        assert(temp.catalog_id == reused);
        for (unsigned i = 300; i < 600; i++)
            insert(i);
        assert(!database_sync(&db));
        if (point == INTERRUPT_ROLLBACK) {
            stop = UNDO_SYNC;
            transaction_rollback(&db);
            _exit(1);
        }
        _exit(42);
    }
    int status;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 42);
}

static LSN verify(PageId pages)
{
    assert(!database_open(&db, path));
    assert(!db.log.history.active && db.transaction.state == TX_IDLE);
    assert(!database_open_table(&db, "t", &table));
    Table temp;
    assert(database_open_table(&db, "temp", &temp) == RECORD_NOT_FOUND);
    assert(db.disk.page_count == pages && !db.disk.free_head);
    TableScan scan;
    assert(!table_scan_begin(table, &scan));
    RecordId rid;
    Tuple row;
    for (unsigned i = 0; i < 200; i++) {
        assert(!table_find(table, i, &rid) && !table_read(table, rid, &row));
        Value value;
        assert(!tuple_decode(&schema, &row, &value, 1) && value.integer == i);
        assert(table_scan_next(&scan, &row, &rid) == SCAN_ROW);
    }
    assert(table_scan_next(&scan, &row, &rid) == SCAN_END);
    table_scan_end(&scan);
    LSN last = db.log.durable_lsn;
    assert(!database_close(&db));
    return last;
}

int main(void)
{
    assert(!database_open(&db, path));
    Page old_header;
    assert(!disk_read_page(&db.disk, 0, &old_header));
    assert(!transaction_begin(&db));
    assert(!database_create_table(&db, "t", &schema, &table));
    for (unsigned i = 0; i < 200; i++)
        insert(i);
    assert(!transaction_commit(&db));
    PageId pages = db.disk.page_count;
    assert(!database_close(&db));

    // An older, checksummed header and a torn first page must both be repaired.
    int fd = open(path, O_RDWR);
    assert(fd >= 0 && pwrite(fd, &old_header, PAGE_SIZE, 0) == PAGE_SIZE);
    assert(!close(fd));
    assert(!truncate(path, PAGE_SIZE + 99));
    crash(REDO_WRITE);
    verify(pages);
    crash(UPDATE);
    crash(UNDO_SYNC);
    crash(UNDO_SYNC);
    crash(META_SYNC);
    LSN end = verify(pages);
    assert(verify(pages) == end + 2); // close and post-recovery checkpoints
    crash(INTERRUPT_ROLLBACK);
    verify(pages);
    assert(!rename("recover.db.wal", "missing.wal"));
    assert(database_open(&db, path) == -1);
    puts("[PASS] restart during REDO, UNDO and rollback, torn pages, index and reuse");
}
