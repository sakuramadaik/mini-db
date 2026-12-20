#include "storage/database_manager.h"
#include "storage/page_allocator.h"
#include "storage/record_manager.h"
#include "storage/table_scan.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const Schema schema = {
    .column_count = 1, .columns = {{.name = "id", .type = TYPE_INT, .primary_key = true}}
};

static void check_idle(Database *db, Table t)
{
    bool dirty[BUFFER_FRAMES];
    for (unsigned i = 0; i < BUFFER_FRAMES; i++)
        dirty[i] = db->buffer.frames[i].dirty;
    Table other;
    RecordId rid;
    Tuple row;
    Value value = {.type = TYPE_INT, .integer = 2};
    Page page;
    uint32_t count = db->disk.page_count;
    assert(database_create_table(db, "other", &schema, &other) == RECORD_ERROR);
    assert(table_insert(t, &value, 1, &rid) == RECORD_ERROR);
    value.integer = 1;
    assert(table_update(t, 1, &value, 1) == RECORD_ERROR);
    assert(table_delete(t, 1) == RECORD_ERROR);
    assert(page_allocate(db, HEAP_PAGE, 1, &page) == -1);
    assert(page_release(db, t.catalog_id) == -1);
    assert(!buffer_load(&db->buffer, t.catalog_id, &page));
    page.h.type = FREE_PAGE;
    assert(buffer_store(&db->buffer, &page) == -1);
    assert(db->transaction.state == TX_IDLE && !db->transaction.count);
    assert(db->disk.page_count == count && !db->disk.free_head);
    assert(!disk_get_page_count(&db->disk, &count) && count == db->disk.page_count);
    assert(database_open_table(db, "other", &other) == RECORD_NOT_FOUND);
    assert(!table_find(t, 1, &rid) && !table_read(t, rid, &row));
    TableScan scan;
    assert(!table_scan_begin(t, &scan));
    assert(table_scan_next(&scan, &row, &rid) == SCAN_ROW);
    assert(table_scan_next(&scan, &row, &rid) == SCAN_END);
    table_scan_end(&scan);
    for (unsigned i = 0; i < BUFFER_FRAMES; i++)
        assert(db->buffer.frames[i].dirty == dirty[i]);
}

int main(void)
{
    Database db;
    Table t;
    assert(!database_open(&db, "explicit.db"));
    assert(database_create_table(&db, "items", &schema, &t) == RECORD_ERROR);
    assert(db.disk.page_count == 1 && db.disk.next_table == 1 && !db.disk.catalog);
    assert(!transaction_begin(&db));
    assert(transaction_begin(&db) == -1 && db.transaction.transaction_id == 1);
    assert(!database_create_table(&db, "items", &schema, &t));
    RecordId rid;
    Value value = {.type = TYPE_INT, .integer = 1};
    assert(!table_insert(t, &value, 1, &rid));
    Page original, page;
    assert(!page_allocate(&db, HEAP_PAGE, 1, &original));
    assert(!transaction_commit(&db));
    check_idle(&db, t);

    assert(!transaction_begin(&db) && db.transaction.transaction_id == 2);
    PageId id = original.h.id;
    const BufferFrame *held = buffer_pin(&db.buffer, id);
    assert(held && !db.transaction.count);
    buffer_unpin(&db.buffer, held);
    assert(!buffer_load(&db.buffer, id, &original));
    assert(!page_release(&db, id) && db.transaction.count == 1);
    assert(!memcmp(&original, &db.transaction.undo[0].page, sizeof original));
    assert(!page_allocate(&db, LEAF_PAGE, 2, &page) && page.h.id == id);
    assert(db.transaction.count == 1);
    assert(!transaction_rollback(&db));
    assert(!buffer_load(&db.buffer, id, &page));
    assert(page.h.page_lsn > original.h.page_lsn);
    original.h.page_lsn = page.h.page_lsn;
    original.h.checksum = page.h.checksum;
    assert(!memcmp(&page, &original, sizeof page));

    assert(!transaction_begin(&db) && db.transaction.transaction_id == 3);
    assert(!table_delete(t, 1));
    assert(database_create_table(&db, "items", &schema, &t) == RECORD_DUPLICATE);
    assert(db.transaction.state == TX_FAILED && transaction_commit(&db) == -1);
    assert(table_insert(t, &value, 1, &rid) == RECORD_ERROR);
    assert(!transaction_rollback(&db));
    check_idle(&db, t);
    db.transaction.transaction_id = UINT64_MAX;
    assert(transaction_begin(&db) == -1 && db.transaction.state == TX_IDLE);
    assert(!database_close(&db));
    puts("[PASS] explicit BEGIN, read-only IDLE, transaction IDs, pin and reuse");
}
