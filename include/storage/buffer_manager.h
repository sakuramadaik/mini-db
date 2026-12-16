#pragma once
#include <stddef.h>
#include "storage/page_manager.h"

#define BUFFER_FRAMES 16
typedef struct {
    Page page;
    uint64_t used;
    unsigned pins;
    bool dirty;
} BufferFrame;
typedef struct BufferManager {
    BufferFrame frames[BUFFER_FRAMES];
    uint64_t hits, misses;
} BufferManager;
BufferFrame *buffer_pin(DiskManager *, PageId);
void buffer_unpin(BufferFrame *, bool dirty);
int buffer_flush(DiskManager *);
int buffer_load(DiskManager *, PageId, Page *);
int buffer_store(DiskManager *, const Page *);
int buffer_new(DiskManager *, uint16_t type, PageId owner, Page *);
int buffer_free(DiskManager *, PageId);
