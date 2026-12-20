#pragma once
#include <stddef.h>
#include "storage/log_manager.h"

struct Database;
typedef struct {
    Page page;
    LSN lsn;
} UndoEntry;
typedef enum { TX_IDLE, TX_ACTIVE, TX_FAILED, TX_COMMITTING, TX_ABORTING } TransactionState;

typedef struct {
    TransactionState state;
    TransactionId transaction_id; // Last issued ID, zero before the first BEGIN.
    PageId catalog, free_head, page_count, next_table;
    LogManager *log;
    LSN begin_lsn;
    // Successful appends survive failed flushes and data writes.
    LSN abort_lsn, pending_clr, clr_meta, end_lsn;
    bool metadata_restored;
    UndoEntry *undo;
    size_t count, capacity;
} TransactionManager;

static inline bool transaction_readable(const TransactionManager *tx)
{
    return tx->state == TX_IDLE || tx->state == TX_ACTIVE;
}

int transaction_begin(struct Database *db);
int transaction_commit(struct Database *db);
int transaction_rollback(struct Database *db);

// Storage hooks. An unsuccessful mutation aborts the entire transaction.
int transaction_log_metadata(struct Database *db, PageId count);
int transaction_record_undo(TransactionManager *tx, const Page *before);
int transaction_write_result(TransactionManager *tx, int result);
