#pragma once
#include "storage/catalog_manager.h"

int heap_insert(DiskManager *, TableInfo *, const Tuple *, RecordId *);
int heap_read(DiskManager *, const TableInfo *, RecordId, Tuple *);
int heap_replace(DiskManager *, const TableInfo *, RecordId, const Tuple *);
int heap_delete(DiskManager *, TableInfo *, RecordId);

// Shared forward traversal for scans and lazy free-space reconstruction.
typedef struct {
    DiskManager *disk;
    PageId owner, prev, next, last;
    uint32_t remaining;
} HeapCursor;

HeapCursor heap_cursor(DiskManager *disk, const TableInfo *info);
int heap_next_page(HeapCursor *cursor, Page *out);
