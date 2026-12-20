#include "storage/database_manager.h"
#include "storage/record_manager.h"
#include "storage/transaction_manager.h"
#include "storage/table_scan.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const Schema schema = {
    .column_count = 2,
    .columns = {{.name = "id", .type = TYPE_INT, .primary_key = true},
                {.name = "text", .type = TYPE_VARCHAR, .size = 3000}},
};

static int insert(Table t, unsigned key, const char *text)
{
    RecordId rid;
    Value v[] = {{.type = TYPE_INT, .integer = key}, {.type = TYPE_VARCHAR, .text = text}};
    return table_insert(t, v, 2, &rid);
}

static void check_steal(Database *db, Table t)
{
    assert(!transaction_begin(db));
    assert(transaction_begin(db) == -1);
    RecordId r;
    assert(!table_find(t, 1, &r));
    assert(!db->transaction.count);
    Page before, after;
    assert(!disk_read_page(&db->disk, r.page_id, &before));
    Value v[] = {{.type = TYPE_INT, .integer = 1}, {.type = TYPE_VARCHAR, .text = "one"}};
    assert(!table_update(t, 1, v, 2));
    v[1].text = "two";
    assert(!table_update(t, 1, v, 2));
    assert(db->transaction.count == 1);
    for (unsigned i = 2; i <= 24; i++) {
        v[0].integer = i;
        assert(!table_update(t, i, v, 2));
    }
    assert(db->transaction.count == 24);
    assert(!disk_read_page(&db->disk, r.page_id, &after));
    assert(memcmp(&before, &after, sizeof before));
    v[0].integer = 1;
    assert(!table_update(t, 1, v, 2));
    assert(db->transaction.count == 24);
    assert(!transaction_rollback(db));
    assert(!disk_read_page(&db->disk, r.page_id, &after));
    assert(after.h.page_lsn > before.h.page_lsn);
    before.h.page_lsn = after.h.page_lsn;
    before.h.checksum = after.h.checksum;
    assert(!memcmp(&before, &after, sizeof before));
}

static void check_structure(Database *db, Table t)
{
    DiskManager original = db->disk;
    Page *snapshot = malloc(original.page_count * sizeof(Page));
    assert(snapshot);
    for (PageId i = 0; i < original.page_count; i++)
        assert(!disk_read_page(&db->disk, i, &snapshot[i]));

    assert(!transaction_begin(db));
    for (unsigned i = 1; i <= 160; i++)
        assert(!table_delete(t, i));
    assert(db->disk.free_head);
    Table other;
    assert(!database_create_table(db, "other", &schema, &other));
    char large[2501];
    memset(large, 'x', sizeof large - 1);
    large[2500] = 0;
    for (unsigned i = 0; i < 50; i++)
        assert(!insert(other, i, large));
    assert(db->disk.page_count > original.page_count);
    assert(!database_sync(db));
    assert(!transaction_rollback(db));

    uint32_t count;
    assert(!disk_get_page_count(&db->disk, &count) && count == original.page_count);
    for (PageId i = 0; i < count; i++) {
        Page page;
        assert(!disk_read_page(&db->disk, i, &page));
        // disk_read_page has verified CRC32C. Compare all non-WAL bytes.
        if (i) {
            assert(page.h.page_lsn >= snapshot[i].h.page_lsn);
            snapshot[i].h.page_lsn = page.h.page_lsn;
        } else {
            assert(db->disk.metadata_lsn > original.metadata_lsn);
            memcpy((uint8_t *)&snapshot[i] + 40, &db->disk.metadata_lsn, sizeof(LSN));
        }
        snapshot[i].h.checksum = page.h.checksum;
        assert(!memcmp(&page, &snapshot[i], sizeof page));
    }
    free(snapshot);
    assert(database_open_table(db, "other", &other) == RECORD_NOT_FOUND);
    TableInfo info;
    assert(!catalog_info(t, &info) && !fsm_ready(&db->fsm, info.id));
    assert(!transaction_begin(db));
    assert(!insert(t, 161, "again"));
    assert(fsm_ready(&db->fsm, info.id));
    assert(insert(t, 161, "duplicate") == RECORD_DUPLICATE);
    assert(db->transaction.state == TX_FAILED && transaction_commit(db) == -1);
    assert(!transaction_rollback(db));
}

static void check_failed_sync(Database *db, Table t)
{
    assert(!transaction_begin(db));
    assert(!table_delete(t, 1));
    TableScan scan;
    Tuple row;
    RecordId rid;
    assert(!table_scan_begin(t, &scan));
    assert(table_scan_next(&scan, &row, &rid) == SCAN_ROW);

    // Simulate a temporary I/O failure without closing the actual descriptor.
    int fd = db->disk.fd;
    db->disk.fd = -1;
    assert(database_sync(db) == -1 && db->transaction.state == TX_FAILED);
    assert(transaction_rollback(db) == -1 && db->transaction.count);
    db->disk.fd = fd;
    assert(!transaction_rollback(db));
    assert(table_scan_next(&scan, &row, &rid) == SCAN_ERROR);
    table_scan_end(&scan);
    assert(!table_find(t, 1, &rid));
}

int main(void)
{
    Database db;
    Table t;
    assert(!database_open(&db, "tx.db"));
    assert(transaction_commit(&db) == -1 && transaction_rollback(&db) == -1);
    assert(!transaction_begin(&db));
    assert(!database_create_table(&db, "t", &schema, &t));
    char large[2501];
    memset(large, 'a', sizeof large - 1);
    large[2500] = 0;
    for (unsigned i = 1; i <= 160; i++)
        assert(!insert(t, i, i <= 24 ? large : "small"));
    assert(!db.transaction.count);
    assert(!transaction_commit(&db));
    assert(!database_close(&db));
    assert(!database_open(&db, "tx.db"));
    assert(!database_open_table(&db, "t", &t));
    assert(!transaction_begin(&db));
    assert(!insert(t, 161, "committed"));
    assert(db.transaction.count && !transaction_commit(&db));
    assert(!db.transaction.undo);
    assert(!database_sync(&db));
    for (unsigned i = 0; i < BUFFER_FRAMES; i++) {
        BufferFrame *frame = &db.buffer.frames[i];
        assert(!frame->dirty);
        if (frame->page.h.id) {
            Page page;
            assert(!disk_read_page(&db.disk, frame->page.h.id, &page));
            assert(!memcmp(&page, &frame->page, sizeof page));
        }
    }
    assert(!transaction_begin(&db));
    assert(!table_delete(t, 161));
    assert(!transaction_commit(&db));
    assert(!database_sync(&db));
    check_steal(&db, t);
    check_structure(&db, t);
    check_failed_sync(&db, t);

    assert(!transaction_begin(&db));
    assert(!table_delete(t, 1));
    const BufferFrame *f = buffer_pin(&db.buffer, t.catalog_id);
    assert(f && transaction_rollback(&db) == -1 && transaction_commit(&db) == -1);
    buffer_unpin(&db.buffer, f);
    assert(!database_close(&db));
    assert(!database_open(&db, "tx.db"));
    assert(!database_open_table(&db, "t", &t));
    RecordId rid;
    for (unsigned i = 1; i <= 160; i++)
        assert(!table_find(t, i, &rid));
    assert(table_find(t, 161, &rid) == RECORD_NOT_FOUND);
    assert(!database_close(&db));
    puts("[PASS] transaction, STEAL, physical rollback, page reuse and NO-FORCE");
}
