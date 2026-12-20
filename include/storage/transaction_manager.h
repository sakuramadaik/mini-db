#pragma once
#include <stddef.h>
#include "storage/page_manager.h"

struct Database;
typedef enum { TX_IDLE, TX_ACTIVE, TX_FAILED } TransactionState;

typedef struct {
    TransactionState state;
    PageId catalog, free_head, page_count, next_table;
    Page *undo;
    size_t count, capacity;
} TransactionManager;

int transaction_begin(struct Database *db);
int transaction_commit(struct Database *db);
int transaction_rollback(struct Database *db);

// Storage hooks. An unsuccessful mutation aborts the entire transaction.
int transaction_record_undo(TransactionManager *tx, const Page *before);
int transaction_write_result(TransactionManager *tx, int result);
