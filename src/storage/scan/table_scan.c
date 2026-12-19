#include "storage/table_scan.h"

int table_scan_begin(Table table, TableScan *scan)
{
    if (!scan)
        return SCAN_ERROR;
    *scan = (TableScan){0};
    TableInfo info;
    if (!table.disk || !table.disk->pool || catalog_info(table, &info))
        return SCAN_ERROR;
    scan->cursor = heap_cursor(table.disk, &info);
    return 0;
}

int table_scan_next(TableScan *scan, Tuple *row, RecordId *rid)
{
    if (!scan || !scan->cursor.disk || !scan->cursor.disk->pool || !row || !rid)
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
