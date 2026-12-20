#pragma once
#include "storage/heap_manager.h"

enum { SCAN_ERROR = -1, SCAN_ROW = 0, SCAN_END = 1 };

typedef struct {
    HeapCursor cursor;
    uint64_t rollback_generation;
    Page page;
    SlotId slot;
    bool loaded;
} TableScan;

// Read-only traversal in heap order. Do not modify the table during a scan.
int table_scan_begin(Table table, TableScan *scan);
int table_scan_next(TableScan *scan, Tuple *row, RecordId *rid);
void table_scan_end(TableScan *scan);
