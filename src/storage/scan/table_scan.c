#include "storage/table_scan.h"

int table_scan_begin(Table table, TableScan *scan)
{
    if (!scan)
        return SCAN_ERROR;
    *scan = (TableScan){0};
    TableInfo info;
    if (!table.db || !table.db->buffer.disk || catalog_info(table, &info))
        return SCAN_ERROR;
    scan->rollback_generation = table.db->rollback_generation;
    scan->cursor = heap_cursor(table.db, &info);
    return 0;
}

int table_scan_next(TableScan *scan, Tuple *row, RecordId *rid)
{
    if (!scan || !scan->cursor.db || !scan->cursor.db->buffer.disk || !row || !rid)
        return SCAN_ERROR;
    // A scan may still hold a local copy of a rolled-back page.
    Database *db = scan->cursor.db;
    if (!transaction_readable(&db->transaction) || scan->rollback_generation != db->rollback_generation)
        return SCAN_ERROR;
    for (;;) {
        if (!scan->loaded) {
            int rc = heap_next_page(&scan->cursor, &scan->page);
            if (rc)
                return rc;
            scan->slot = 0;
            scan->loaded = true;
        }
        int rc = page_next(&scan->page, &scan->slot, row);
        if (rc < 0)
            return SCAN_ERROR;
        if (rc == 0) {
            *rid = (RecordId){scan->page.h.id, scan->slot - 1};
            return SCAN_ROW;
        }
        scan->loaded = false;
    }
}

void table_scan_end(TableScan *scan)
{
    if (scan)
        *scan = (TableScan){0};
}
