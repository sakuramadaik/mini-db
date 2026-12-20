#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "storage/checkpoint_manager.h"
#include "storage/database_manager.h"
#include "storage/record_manager.h"
#include "storage/table_scan.h"
#include <assert.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

// One row per heap page forces dirty eviction without an explicit flush.
enum { ROWS = BUFFER_FRAMES + 4 };
static char padding[2401];
static const Schema schema = {.column_count = 3, .columns = {
    {.name = "key", .type = TYPE_INT, .primary_key = true},
    {.name = "value", .type = TYPE_INT},
    {.name = "padding", .type = TYPE_VARCHAR, .size = 2400}
}};
static Database db;
static Table table;
static const char path[] = "faults.db";
static const char wal[] = "faults.db.wal";

typedef enum {
    OFF, BEGIN_ONLY, INSERT_ROW, DELETE_ROW, UPDATE_ROW, CREATE_TABLE, EVICT,
    SHORT_WAL, WAL_WRITE_ERROR, WAL_SYNC_ERROR, COMMIT_WRITE_ERROR, COMMIT_SYNC_ERROR,
    AFTER_COMMIT, AFTER_WAL, AFTER_DB, DB_SYNC_ERROR, MARKER_SYNC_ERROR,
    BEFORE_MARKER_SYNC, AFTER_MARKER_SYNC
} Fault;
static Fault fault;

static void crash(void)
{
    kill(getpid(), SIGKILL);
    _exit(2);
}

ssize_t __real_pwrite64(int, const void *, size_t, off_t);
ssize_t __wrap_pwrite64(int fd, const void *bytes, size_t len, off_t offset)
{
    if (fd == db.log.fd) {
        if (fault == SHORT_WAL) {
            // Leave BEGIN, a complete UNDO header and only part of its payload.
            size_t prefix = 2 * LOG_RECORD_HEADER_SIZE + 16 + 7;
            assert(len > prefix);
            fault = WAL_WRITE_ERROR;
            return __real_pwrite64(fd, bytes, prefix, offset);
        }
        if (fault == WAL_WRITE_ERROR || fault == COMMIT_WRITE_ERROR) {
            errno = EIO;
            return -1;
        }
    }
    return __real_pwrite64(fd, bytes, len, offset);
}

int __real_fsync(int);
int __wrap_fsync(int fd)
{
    if ((fd == db.disk.fd && fault == DB_SYNC_ERROR) ||
        (fd == db.log.fd && (fault == WAL_SYNC_ERROR || fault == COMMIT_SYNC_ERROR ||
                             fault == MARKER_SYNC_ERROR))) {
        errno = EIO;
        return -1;
    }
    if (fd == db.log.fd && fault == BEFORE_MARKER_SYNC)
        crash();
    int rc = __real_fsync(fd);
    if (!rc && ((fd == db.disk.fd && fault == AFTER_DB) ||
                (fd == db.log.fd && fault == AFTER_MARKER_SYNC)))
        crash();
    return rc;
}

int __real_log_flush(LogManager *);
int __wrap_log_flush(LogManager *log)
{
    int rc = __real_log_flush(log);
    if (!rc && fault == AFTER_WAL)
        crash();
    return rc;
}

static void put(unsigned key, unsigned value, bool insert)
{
    RecordId rid;
    Value v[] = {{.type = TYPE_INT, .integer = key}, {.type = TYPE_INT, .integer = value},
                 {.type = TYPE_VARCHAR, .text = padding}};
    assert(!(insert ? table_insert(table, v, 3, &rid) : table_update(table, key, v, 3)));
}

static void check_row(const Tuple *row, unsigned key, unsigned expected)
{
    Value v[3];
    assert(!tuple_decode(&schema, row, v, 3));
    assert(v[0].integer == key && v[1].integer == (key ? key : expected));
    assert(!strcmp(v[2].text, padding));
}

static void run_child(Fault point, unsigned value)
{
    assert(!database_open(&db, path));
    assert(!database_open_table(&db, "items", &table));
    RecordId rid;
    Page before, after;
    assert(!table_find(table, 0, &rid));
    assert(!disk_read_page(&db.disk, rid.page_id, &before));
    assert(!transaction_begin(&db));
    if (point == BEGIN_ONLY)
        crash();
    if (point == INSERT_ROW)
        put(ROWS, value, true);
    else if (point == DELETE_ROW)
        assert(!table_delete(table, 0));
    else if (point == CREATE_TABLE) {
        Table other;
        assert(!database_create_table(&db, "other", &schema, &other));
    } else
        put(0, value, false);

    if (point == EVICT) {
        for (unsigned i = 1; i < ROWS; i++)
            put(i, value, false);
        assert(!disk_read_page(&db.disk, rid.page_id, &after));
        assert(after.h.page_lsn > before.h.page_lsn && after.h.page_lsn <= db.log.durable_lsn);
        crash();
    }
    if (point <= CREATE_TABLE) {
        assert(!log_flush(&db.log));
        crash();
    }

    LSN durable = db.log.durable_lsn;
    if (point <= COMMIT_SYNC_ERROR) {
        fault = point;
        if (point == COMMIT_WRITE_ERROR || point == COMMIT_SYNC_ERROR) {
            assert(transaction_commit(&db) == -1 && db.transaction.state == TX_COMMITTING);
            assert(transaction_rollback(&db) == -1);
        } else {
            assert(buffer_flush(&db.buffer) == -1);
            if (point == SHORT_WAL)
                assert(fault == WAL_WRITE_ERROR);
        }
        assert(db.log.durable_lsn == durable);
        assert(!disk_read_page(&db.disk, rid.page_id, &after));
        assert(!memcmp(&before, &after, sizeof before));
        crash();
    }

    assert(!transaction_commit(&db));
    assert(!disk_read_page(&db.disk, rid.page_id, &after));
    assert(!memcmp(&before, &after, sizeof before));
    if (point == AFTER_COMMIT)
        crash();
    fault = point;
    LSN previous = db.log.history.checkpoint_lsn;
    int rc = checkpoint_execute(&db);
    if (point == DB_SYNC_ERROR || point == MARKER_SYNC_ERROR) {
        assert(rc == -1 && db.log.history.checkpoint_lsn == previous);
        crash();
    }
    _exit(3); // The requested boundary was never reached.
}

static void verify(const DiskManager *base, unsigned expected)
{
    assert(!database_open(&db, path));
    assert(!db.log.history.active && db.transaction.state == TX_IDLE);
    assert(db.disk.page_count == base->page_count && db.disk.free_head == base->free_head);
    assert(db.disk.catalog == base->catalog && db.disk.next_table == base->next_table);
    assert(!memcmp(db.disk.database_id, base->database_id, DATABASE_ID_SIZE));
    struct stat st;
    assert(!fstat(db.disk.fd, &st) && st.st_size == (off_t)base->page_count * PAGE_SIZE);
    assert(!database_open_table(&db, "items", &table));
    Table other;
    assert(database_open_table(&db, "other", &other) == RECORD_NOT_FOUND);
    TableScan scan;
    assert(!table_scan_begin(table, &scan));
    bool seen[ROWS] = {false};
    Tuple row;
    RecordId rid;
    for (unsigned i = 0; i < ROWS; i++) {
        assert(table_scan_next(&scan, &row, &rid) == SCAN_ROW);
        Value v[3];
        assert(!tuple_decode(&schema, &row, v, 3));
        unsigned key = v[0].integer;
        assert(key < ROWS && !seen[key]);
        seen[key] = true;
        check_row(&row, key, expected);
        RecordId indexed;
        assert(!table_find(table, key, &indexed));
        assert(indexed.page_id == rid.page_id && indexed.slot_id == rid.slot_id);
        assert(!table_read(table, indexed, &row));
        check_row(&row, key, expected);
    }
    assert(table_scan_next(&scan, &row, &rid) == SCAN_END);
    table_scan_end(&scan);
    assert(table_find(table, ROWS, &rid) == RECORD_NOT_FOUND);
    assert(!database_close(&db));
}

static void flip(const char *name, long offset)
{
    FILE *f = fopen(name, "r+b");
    assert(f && !fseek(f, offset, SEEK_SET));
    int byte = fgetc(f);
    assert(byte != EOF && !fseek(f, offset, SEEK_SET));
    assert(fputc(byte ^ 1, f) != EOF && !fclose(f));
}

int main(void)
{
    memset(padding, 'x', sizeof padding - 1);
    assert(!database_open(&db, path) && !transaction_begin(&db));
    assert(!database_create_table(&db, "items", &schema, &table));
    for (unsigned i = 0; i < ROWS; i++)
        put(i, i, true);
    assert(!transaction_commit(&db));
    DiskManager base = db.disk;
    assert(!database_close(&db));

    unsigned expected = 0;
    for (Fault point = BEGIN_ONLY; point <= AFTER_MARKER_SYNC; point++) {
        unsigned value = 100 + point;
        pid_t child = fork();
        assert(child >= 0);
        if (!child)
            run_child(point, value);
        int status;
        assert(waitpid(child, &status, 0) == child);
        assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);
        // With fsync alone failing the complete COMMIT remains in the OS cache.
        if (point >= COMMIT_SYNC_ERROR)
            expected = value;
        verify(&base, expected);
    }
    // A damaged PageLSN cannot be used to skip REDO. The WAL is retained.
    flip(path, PAGE_SIZE + 31);
    verify(&base, expected);
    // Even a damaged record before the last checkpoint must be rejected.
    flip(wal, LOG_HEADER_SIZE + LOG_RECORD_HEADER_SIZE);
    assert(database_open(&db, path) == -1);
    flip(wal, LOG_HEADER_SIZE + LOG_RECORD_HEADER_SIZE);
    assert(!database_open(&db, "foreign.db") && !database_close(&db));
    assert(!rename(wal, "original.wal") && !rename("foreign.db.wal", wal));
    assert(database_open(&db, path) == -1);
    assert(!rename(wal, "foreign.db.wal") && !rename("original.wal", wal));
    verify(&base, expected);
    puts("[PASS] SIGKILL, WAL write/fsync errors, checkpoint boundaries and foreign WAL");
}
