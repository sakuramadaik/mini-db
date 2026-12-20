#pragma once
#include <stddef.h>
#include "storage/page_manager.h"
#include "storage/transaction_manager.h"

#define BUFFER_FRAMES 16
typedef struct {
    Page page;
    uint64_t used;
    unsigned pins;
    bool dirty;
} BufferFrame;
typedef struct BufferManager {
    DiskManager *disk;
    LogManager *log;
    TransactionManager *transaction;
    BufferFrame frames[BUFFER_FRAMES];
    uint64_t hits, misses;
} BufferManager;
bool buffer_has_pins(const BufferManager *buffer);
// Read-only pin. All changes pass through the update path.
const BufferFrame *buffer_pin(BufferManager *, PageId);
void buffer_unpin(BufferManager *, const BufferFrame *);
int buffer_flush(BufferManager *);
int buffer_load(BufferManager *, PageId, Page *);
int buffer_store(BufferManager *, const Page *);
bool buffer_can_replace(const BufferManager *buffer);
