#define _POSIX_C_SOURCE 200809L
#include "storage/log_manager.h"
#include "storage/crc32c.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const uint8_t id[DATABASE_ID_SIZE] = {1, 2, 3};
static const uint32_t metadata[] = {2, 1, 0, 2};
static const char path[] = "log.db";
static const char wal[] = "log.db.wal";

static LSN append(LogManager *log, LogType type, PageId page, const void *data, uint32_t size)
{
    LSN expected = log->history.last_lsn + 1, actual;
    assert(!log_append(log, type, page, data, size, &actual));
    assert(actual == expected);
    return actual;
}

typedef struct {
    uint64_t offset;
    LSN seen;
} Scan;

static int check_record(uint64_t offset, const LogRecord *r, void *ctx)
{
    Scan *s = ctx;
    assert(offset == s->offset && r->lsn == ++s->seen);
    s->offset += LOG_RECORD_HEADER_SIZE + r->size;
    if (r->lsn == 1) {
        assert(r->type == LOG_BEGIN && !r->prev_lsn && r->transaction_id == 1);
        assert(!memcmp(r->payload, metadata, sizeof metadata));
    } else if (r->lsn <= 41) {
        assert(r->type == LOG_REDO && r->transaction_id == 1 && r->prev_lsn == r->lsn - 1);
        assert(r->page_id == 1 && r->size == PAGE_SIZE);
        assert(r->payload[PAGE_SIZE - 1] == r->lsn);
    }
    return 0;
}

static void check_stream(void)
{
    LogManager log, other;
    LSN lsn;
    assert(log_open(&log, path, id) == -1);
    assert(access(wal, F_OK) == -1);
    assert(!log_create(&log, path, id));
    assert(log_create(&other, path, id) == -1);
    assert(log_append(&log, LOG_COMMIT, 0, NULL, 0, &lsn) == -1);
    append(&log, LOG_BEGIN, 0, metadata, sizeof metadata);
    assert(log_append(&log, LOG_BEGIN, 0, metadata, sizeof metadata, &lsn) == -1);
    assert(log_append(&log, LOG_REDO, 1, metadata, sizeof metadata, &lsn) == -1);
    assert(log_append(&log, LOG_REDO, 1, metadata, UINT32_MAX, &lsn) == -1);
    assert(log_flush_until(&log, 2) == -1);
    assert(!log.written_lsn && !log.durable_lsn);
    Page p = {.h.id = 1};
    for (unsigned i = 2; i <= 41; i++) {
        p.data[PAYLOAD - 1] = i;
        append(&log, LOG_REDO, 1, &p, sizeof p);
    }
    assert(log.written_lsn > 16 && log.used && !log.durable_lsn);
    int fd = log.fd;
    log.fd = -1;
    assert(log_flush_until(&log, 1) == -1 && !log.durable_lsn);
    assert(log_flush(&log) == -1 && log.used && !log.durable_lsn);
    log.fd = fd;
    Scan scan = {.offset = LOG_HEADER_SIZE};
    assert(!log_scan(&log, check_record, &scan) && scan.seen == 41);
    assert(!log_flush_until(&log, 10) && log.durable_lsn >= 10 && log.used);
    assert(!log_flush_until(&log, 41) && log.durable_lsn == 41 && !log.used);
    append(&log, LOG_COMMIT, 0, NULL, 0);
    assert(!log_flush_until(&log, 41) && log.durable_lsn == 41);
    append(&log, LOG_CHECKPOINT, 0, NULL, 0);
    assert(!log_close(&log));
    assert(log_open(&other, path, (uint8_t[16]){9}) == -1);
    assert(!log_open(&log, path, id));
    assert(log.history.checkpoint_lsn == 43 && log.durable_lsn == 43);
    LogRecord r;
    assert(!log_read(&log, scan.offset, &r) && r.type == LOG_COMMIT && r.prev_lsn == 41);
    assert(log_read(&log, log.write_offset, &r) == 1);
    scan = (Scan){.offset = LOG_HEADER_SIZE};
    assert(!log_scan(&log, check_record, &scan) && scan.seen == 43);
    assert(append(&log, LOG_BEGIN, 0, metadata, 16) == 44 && log.history.last_tx_id == 2);
    LSN undo = append(&log, LOG_UNDO, 1, &p, sizeof p);
    append(&log, LOG_ALLOC_PAGE, 2, &(Page){.h.id = 2}, PAGE_SIZE);
    append(&log, LOG_META_UPDATE, 0, metadata, 16);
    append(&log, LOG_ABORT, 0, NULL, 0);
    assert(!log_close(&log) && !log_open(&log, path, id));
    assert(log.history.aborting && log.history.last_tx_id == 2);
    uint8_t image[LOG_MAX_PAYLOAD];
    memcpy(image, &undo, 8);
    memcpy(image + 8, &p, PAGE_SIZE);
    append(&log, LOG_CLR, 1, image, sizeof image);
    uint64_t begin = 44;
    memcpy(image, &begin, 8);
    memcpy(image + 8, metadata, 16);
    append(&log, LOG_CLR_META, 0, image, 24);
    append(&log, LOG_END, 0, NULL, 0);
    assert(!log_close(&log) && !log_open(&log, path, id));
    assert(!log.history.active && log.history.last_lsn == 51);
    assert(!log_close(&log));
    assert(!remove(wal));
}

static off_t file_size(void)
{
    struct stat st;
    assert(!stat(wal, &st));
    return st.st_size;
}

static void check_tail(void)
{
    LogManager log;
    assert(!log_create(&log, path, id));
    append(&log, LOG_BEGIN, 0, metadata, 16);
    assert(!log_flush(&log));
    off_t boundary = file_size();
    append(&log, LOG_UNDO, 1, &(Page){.h.id = 1}, PAGE_SIZE);
    assert(!log_close(&log));
    assert(!truncate(wal, file_size() - 7));
    assert(!log_open(&log, path, id));
    assert(file_size() == boundary && log.history.last_lsn == 1 && log.history.active);
    assert(append(&log, LOG_COMMIT, 0, NULL, 0) == 2);
    assert(!log_close(&log) && !log_open(&log, path, id));
    assert(!log_close(&log));
    assert(!truncate(wal, boundary + 10));
    assert(log_open(&log, path, id) == -1 && file_size() == boundary + 10);
    assert(!remove(wal));
}

// Recompute header CRC to test structural checks independently of checksum verification.
static void corrupt(unsigned pos, bool reseal)
{
    LogManager log;
    assert(!log_create(&log, path, id));
    append(&log, LOG_BEGIN, 0, metadata, 16);
    append(&log, LOG_REDO, 1, &(Page){.h.id = 1}, PAGE_SIZE);
    append(&log, LOG_COMMIT, 0, NULL, 0);
    assert(!log_close(&log));
    off_t size = file_size();
    FILE *f = fopen(wal, "r+b");
    uint8_t bytes[LOG_HEADER_SIZE + LOG_RECORD_HEADER_SIZE + 16];
    assert(f && fread(bytes, 1, sizeof bytes, f) == sizeof bytes);
    bytes[pos] ^= 1;
    if (reseal) {
        uint32_t crc = crc32c(bytes + LOG_HEADER_SIZE, 44);
        memcpy(bytes + LOG_HEADER_SIZE + 44, &crc, 4);
    }
    rewind(f);
    assert(fwrite(bytes, 1, sizeof bytes, f) == sizeof bytes && !fclose(f));
    assert(log_open(&log, path, id) == -1 && file_size() == size);
    assert(!remove(wal));
}

int main(void)
{
    check_stream();
    check_tail();
    corrupt(28, false); // file header
    corrupt(LOG_HEADER_SIZE, true); // length
    corrupt(LOG_HEADER_SIZE + 8, true); // LSN
    corrupt(LOG_HEADER_SIZE + 16, true); // TX ID
    corrupt(LOG_HEADER_SIZE + 24, true); // PrevLSN
    corrupt(LOG_HEADER_SIZE + 44, false); // record header CRC
    corrupt(LOG_HEADER_SIZE + LOG_RECORD_HEADER_SIZE, false); // payload
    puts("[PASS] WAL buffering, durable LSN, restart, transaction chain and corruption");
}
