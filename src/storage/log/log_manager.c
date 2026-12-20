#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "storage/log_manager.h"
#include "storage/crc32c.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// The storage format requires a little-endian host. memcpy avoids unaligned loads.
static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, sizeof v); }
static void put64(uint8_t *p, uint64_t v) { memcpy(p, &v, sizeof v); }
static uint32_t get32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof v);
    return v;
}
static uint64_t get64(const uint8_t *p)
{
    uint64_t v;
    memcpy(&v, p, sizeof v);
    return v;
}

static int transfer(int fd, uint8_t *p, size_t length, off_t offset, bool writing)
{
    while (length) {
        ssize_t n = writing ? pwrite(fd, p, length, offset) : pread(fd, p, length, offset);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (!n)
                errno = EIO;
            return -1;
        }
        p += n;
        length -= n;
        offset += n;
    }
    return 0;
}

static int sync_file(int fd)
{
    int rc;
    do {
        rc = fsync(fd);
    } while (rc && errno == EINTR);
    return rc;
}

static bool valid_shape(LogType type, PageId page, uint32_t size)
{
    switch (type) {
    case LOG_BEGIN:
    case LOG_META_UPDATE:
        return !page && size == 16;
    case LOG_UNDO:
    case LOG_REDO:
    case LOG_ALLOC_PAGE:
        return page && size == PAGE_SIZE;
    case LOG_CLR:
        return page && size == PAGE_SIZE + 8;
    case LOG_CLR_META:
        return !page && size == 24;
    case LOG_COMMIT:
    case LOG_ABORT:
    case LOG_END:
    case LOG_CHECKPOINT:
        return !page && !size;
    default:
        return false;
    }
}

// Derive the same identifiers on append and replay. Only publish after validation.
static int advance(LogHistory *h, LogType type, TransactionId *tx, LSN *prev)
{
    if (h->last_lsn == UINT64_MAX)
        return -1;
    *prev = 0;
    *tx = 0;
    if (type == LOG_CHECKPOINT) {
        if (h->active)
            return -1;
        h->checkpoint_lsn = h->last_lsn + 1;
    } else if (type == LOG_BEGIN) {
        if (h->active || h->last_tx_id == UINT64_MAX)
            return -1;
        h->active = true;
        *tx = ++h->last_tx_id;
    } else {
        bool compensation = type == LOG_CLR || type == LOG_CLR_META || type == LOG_END;
        if (!h->active || compensation != h->aborting)
            return -1;
        *tx = h->last_tx_id;
        *prev = h->last_lsn;
        if (type == LOG_ABORT)
            h->aborting = true;
        if (type == LOG_COMMIT || type == LOG_END)
            h->active = h->aborting = false;
    }
    h->last_lsn++;
    return 0;
}

static int drain(LogManager *log)
{
    if (!log->used)
        return 0;
    if (transfer(log->fd, log->buffer, log->used, log->write_offset, true))
        return -1;
    log->write_offset += log->used;
    log->used = 0;
    log->written_lsn = log->history.last_lsn;
    return 0;
}

int log_flush_until(LogManager *log, LSN target)
{
    if (!log->buffer || target > log->history.last_lsn)
        return -1;
    if (target <= log->durable_lsn)
        return 0;
    if ((target > log->written_lsn && drain(log)) || sync_file(log->fd))
        return -1;
    log->durable_lsn = log->written_lsn;
    if (log->pending_checkpoint && log->pending_checkpoint <= log->durable_lsn) {
        log->history.checkpoint_lsn = log->pending_checkpoint;
        log->pending_checkpoint = 0;
    }
    return 0;
}

int log_flush(LogManager *log)
{
    return log_flush_until(log, log->history.last_lsn);
}

int log_append(LogManager *log, LogType type, PageId page, const void *payload,
               uint32_t size, LSN *out)
{
    if (!log->buffer || !out || (size && !payload) || !valid_shape(type, page, size))
        return -1;
    LogHistory next = log->history;
    TransactionId tx;
    LSN prev;
    uint32_t length = LOG_RECORD_HEADER_SIZE + size;
    if (advance(&next, type, &tx, &prev) ||
        log->write_offset + log->used > (uint64_t)INT64_MAX - length)
        return -1;
    if (log->used + length > LOG_BUFFER_SIZE && drain(log))
        return -1;

    uint8_t *p = log->buffer + log->used;
    put32(p, length);
    put32(p + 4, type);
    put64(p + 8, next.last_lsn);
    put64(p + 16, tx);
    put64(p + 24, prev);
    put32(p + 32, page);
    put32(p + 36, 0); // reserved
    if (size)
        memcpy(p + LOG_RECORD_HEADER_SIZE, payload, size);
    put32(p + 40, crc32c(p + LOG_RECORD_HEADER_SIZE, size));
    put32(p + 44, crc32c(p, 44));
    log->used += length;
    if (type == LOG_CHECKPOINT) {
        log->pending_checkpoint = next.last_lsn;
        next.checkpoint_lsn = log->history.checkpoint_lsn;
    }
    log->history = next;
    *out = next.last_lsn;
    return 0;
}

// A drain never splits a record between disk and memory.
static int fetch(const LogManager *log, uint64_t offset, uint8_t *dst, size_t size)
{
    if (offset < log->write_offset) {
        if (size > log->write_offset - offset)
            return -1;
        return transfer(log->fd, dst, size, offset, false);
    }
    memcpy(dst, log->buffer + (offset - log->write_offset), size);
    return 0;
}

enum { INCOMPLETE_PAYLOAD = 2 };

static int read_record(const LogManager *log, uint64_t offset, LogRecord *r)
{
    uint64_t end = log->write_offset + log->used;
    if (!log->buffer || offset < LOG_HEADER_SIZE || offset > end)
        return -1;
    if (offset == end)
        return 1;
    uint8_t header[LOG_RECORD_HEADER_SIZE];
    if (end - offset < sizeof header || fetch(log, offset, header, sizeof header))
        return -1;
    uint32_t length = get32(header);
    if (get32(header + 44) != crc32c(header, 44) || get32(header + 36) ||
        length < sizeof header || length > sizeof header + LOG_MAX_PAYLOAD)
        return -1;
    r->size = length - sizeof header;
    r->type = get32(header + 4);
    r->lsn = get64(header + 8);
    r->transaction_id = get64(header + 16);
    r->prev_lsn = get64(header + 24);
    r->page_id = get32(header + 32);
    if (!valid_shape(r->type, r->page_id, r->size))
        return -1;
    if (length > end - offset)
        return INCOMPLETE_PAYLOAD;
    if (fetch(log, offset + sizeof header, r->payload, r->size) ||
        get32(header + 40) != crc32c(r->payload, r->size))
        return -1;
    return 0;
}

int log_read(const LogManager *log, uint64_t offset, LogRecord *out)
{
    int rc = read_record(log, offset, out);
    return rc == INCOMPLETE_PAYLOAD ? -1 : rc;
}

static int scan(const LogManager *log, LogHistory *history, uint64_t *offset,
                LogVisit visit, void *context, LogManager *opening)
{
    uint64_t metadata = 0;
    *offset = LOG_HEADER_SIZE;
    *history = (LogHistory){0};
    for (;;) {
        LogRecord r;
        int rc = read_record(log, *offset, &r);
        if (rc == 1)
            return 0;
        if (rc < 0)
            return -1;
        TransactionId tx;
        LSN prev;
        LogHistory next = *history;
        if (advance(&next, r.type, &tx, &prev) || r.lsn != next.last_lsn ||
            r.transaction_id != tx || r.prev_lsn != prev)
            return -1;
        if (rc == INCOMPLETE_PAYLOAD)
            return visit ? -1 : INCOMPLETE_PAYLOAD;
        if (visit && (rc = visit(*offset, &r, context)))
            return rc;
        if (opening) {
            if (r.type == LOG_META_UPDATE || r.type == LOG_CLR_META)
                metadata = *offset;
            if (r.type == LOG_CHECKPOINT) {
                opening->restart_offset = *offset + LOG_RECORD_HEADER_SIZE + r.size;
                opening->restart_metadata = metadata;
            }
        }
        *history = next;
        *offset += LOG_RECORD_HEADER_SIZE + r.size;
    }
}

int log_scan(const LogManager *log, LogVisit visit, void *context)
{
    LogHistory history;
    uint64_t offset;
    return visit ? scan(log, &history, &offset, visit, context, NULL) : -1;
}

static int start(LogManager *log, const char *path, const uint8_t *id, bool create)
{
    *log = (LogManager){.fd = -1};
    if (!path || !*path || !id)
        return -1;
    size_t n = strlen(path);
    char *name = malloc(n + sizeof ".wal");
    if (!name)
        return -1;
    memcpy(name, path, n);
    memcpy(name + n, ".wal", sizeof ".wal");
    int fd = open(name, O_RDWR | (create ? O_CREAT | O_EXCL : 0), 0600);
    free(name);
    if (fd < 0)
        return -1;

    LogManager tmp = {.fd = fd, .write_offset = LOG_HEADER_SIZE};
    uint8_t header[LOG_HEADER_SIZE] = {'M','W','A','L'};
    put32(header + 4, 1);
    put32(header + 8, PAGE_SIZE);
    memcpy(header + 12, id, DATABASE_ID_SIZE);
    put32(header + 28, crc32c(header, 28));
    tmp.buffer = malloc(LOG_BUFFER_SIZE);
    if (!tmp.buffer)
        goto fail;
    if (create) {
        if (transfer(fd, header, sizeof header, 0, true))
            goto fail;
    } else {
        struct stat st;
        uint8_t stored[LOG_HEADER_SIZE];
        if (fstat(fd, &st) || st.st_size < LOG_HEADER_SIZE ||
            transfer(fd, stored, sizeof stored, 0, false) || memcmp(stored, header, sizeof header))
            goto fail;
        tmp.write_offset = st.st_size;
        uint64_t end;
        int rc = scan(&tmp, &tmp.history, &end, NULL, NULL, &tmp);
        if (rc == INCOMPLETE_PAYLOAD) {
            if (ftruncate(fd, end))
                goto fail;
            tmp.write_offset = end;
        } else if (rc)
            goto fail;
    }
    // Reopened records may still be in the OS cache after a process crash.
    if (sync_file(fd))
        goto fail;
    tmp.durable_lsn = tmp.written_lsn = tmp.history.last_lsn;
    *log = tmp;
    return 0;
fail:
    free(tmp.buffer);
    close(fd);
    return -1;
}

int log_create(LogManager *log, const char *path, const uint8_t *id)
{
    return start(log, path, id, true);
}

int log_open(LogManager *log, const char *path, const uint8_t *id)
{
    return start(log, path, id, false);
}

// A failed COMMIT sync must not be retried implicitly by close.
void log_abandon(LogManager *log)
{
    close(log->fd);
    free(log->buffer);
    *log = (LogManager){.fd = -1};
}

static void stamp_page(const LogManager *log, Page *page)
{
    // Single writer: the page image must carry its own record's LSN.
    page->h.page_lsn = log->history.last_lsn + 1;
    page->h.checksum = 0;
    page->h.checksum = crc32c(page, sizeof *page);
}

int log_append_clr(LogManager *log, LSN undo, Page *restored, LSN *out)
{
    uint8_t payload[sizeof undo + sizeof *restored];
    stamp_page(log, restored);
    memcpy(payload, &undo, sizeof undo);
    memcpy(payload + sizeof undo, restored, sizeof *restored);
    return log_append(log, LOG_CLR, restored->h.id, payload, sizeof payload, out);
}

int log_append_page(LogManager *log, LogType type, Page *page)
{
    if (type != LOG_REDO && type != LOG_ALLOC_PAGE)
        return -1;
    stamp_page(log, page);
    LSN lsn;
    return log_append(log, type, page->h.id, page, sizeof *page, &lsn);
}

int log_close(LogManager *log)
{
    if (log_flush(log))
        return -1;
    int rc = close(log->fd);
    free(log->buffer);
    *log = (LogManager){.fd = -1};
    return rc;
}
