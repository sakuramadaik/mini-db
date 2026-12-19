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
    DiskManager *disk;
    BufferFrame frames[BUFFER_FRAMES];
    uint64_t hits, misses;
} BufferManager;
BufferFrame *buffer_pin(BufferManager *, PageId);
void buffer_unpin(BufferFrame *, bool dirty);
int buffer_flush(BufferManager *);
int buffer_load(BufferManager *, PageId, Page *);
int buffer_store(BufferManager *, const Page *);
bool buffer_can_replace(const BufferManager *buffer);
