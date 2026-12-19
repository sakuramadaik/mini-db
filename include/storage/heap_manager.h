#pragma once
#include "storage/catalog_manager.h"

int heap_insert(Database *, TableInfo *, const Tuple *, RecordId *);
int heap_read(Database *, const TableInfo *, RecordId, Tuple *);
int heap_replace(Database *, const TableInfo *, RecordId, const Tuple *);
int heap_delete(Database *, TableInfo *, RecordId);

// Shared forward traversal for scans and lazy free-space reconstruction.
typedef struct {
    Database *db;
    PageId owner, prev, next, last;
    uint32_t remaining;
} HeapCursor;

HeapCursor heap_cursor(Database *db, const TableInfo *info);
int heap_next_page(HeapCursor *cursor, Page *out);
