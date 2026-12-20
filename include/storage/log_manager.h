#pragma once
#include "storage/page_manager.h"
#include <stddef.h>
typedef uint64_t TransactionId;

#define LOG_BUFFER_SIZE (64u * 1024u)
#define LOG_HEADER_SIZE 32u
#define LOG_RECORD_HEADER_SIZE 48u
#define LOG_MAX_PAYLOAD (PAGE_SIZE + 8u)

typedef enum {
    LOG_BEGIN = 1, LOG_UNDO, LOG_REDO, LOG_ALLOC_PAGE, LOG_META_UPDATE,
    LOG_COMMIT, LOG_ABORT, LOG_CLR, LOG_CLR_META, LOG_END, LOG_CHECKPOINT
} LogType;

typedef struct {
    LogType type;
    LSN lsn, prev_lsn;
    TransactionId transaction_id;
    PageId page_id;
    uint32_t size;
    uint8_t payload[LOG_MAX_PAYLOAD];
} LogRecord;

typedef struct {
    LSN last_lsn, checkpoint_lsn;
    TransactionId last_tx_id;
    bool active, aborting;
} LogHistory;

typedef struct {
    int fd;
    LogHistory history;
    // Byte offsets reconstructed by the validated open-time scan.
    uint64_t restart_offset, restart_metadata;
    LSN written_lsn, durable_lsn, pending_checkpoint;
    uint64_t write_offset;
    size_t used;
    uint8_t *buffer;
} LogManager;

// Both take the DB path and append ".wal". Only create may create a new file.
int log_create(LogManager *, const char *db_path, const uint8_t *database_id);
int log_open(LogManager *, const char *db_path, const uint8_t *database_id);
void log_abandon(LogManager *);
int log_append_clr(LogManager *, LSN undo, Page *restored, LSN *out);
int log_append_page(LogManager *, LogType, Page *);
int log_close(LogManager *);
// A successful BEGIN allocates the next TX ID in history.last_tx_id.
int log_append(LogManager *, LogType, PageId, const void *payload, uint32_t size, LSN *out);
int log_flush_until(LogManager *, LSN target);
int log_flush(LogManager *);
// Read by byte offset, including buffered records. Returns 1 at EOF, 0 on success, -1 on error.
int log_read(const LogManager *, uint64_t offset, LogRecord *out);
typedef int (*LogVisit)(uint64_t offset, const LogRecord *, void *context);
// Read-only visitor. Nonzero stops the scan and is returned to the caller.
int log_scan(const LogManager *, LogVisit visit, void *context);
