#include "storage/database_manager.h"
#include "storage/page_allocator.h"
#include "storage/record_manager.h"
#include "storage/table_scan.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Two length fields, a uint32 key and the string terminator.
enum {
    ROW_OVERHEAD = 2 * 2 + 4 + 1,
    MAX_TEXT = MAX_TUPLE_SIZE - ROW_OVERHEAD,
    HALF_TEXT = PAYLOAD / 2 - SLOT_BYTES - ROW_OVERHEAD
};

static const Schema schema = {
    .column_count = 2,
    .columns = {
        {.name = "id", .type = TYPE_INT, .primary_key = true},
        {.name = "text", .type = TYPE_VARCHAR, .size = MAX_TEXT},
    },
};

static RecordId insert(Table t, uint32_t key, const char *text)
{
    Value v[] = {{.type = TYPE_INT, .integer = key}, {.type = TYPE_VARCHAR, .text = text}};
    RecordId r;
    assert(table_insert(t, v, 2, &r) == RECORD_OK);
    return r;
}

static void check_scan(Table t, const unsigned *keys, size_t count)
{
    TableScan scan;
    Tuple row;
    RecordId rid, found;
    assert(!table_scan_begin(t, &scan));
    for (size_t i = 0; i < count; i++) {
        assert(table_scan_next(&scan, &row, &rid) == SCAN_ROW);
        Value values[2];
        assert(!tuple_decode(&schema, &row, values, 2));
        assert(values[0].integer == keys[i]);
        assert(!table_find(t, keys[i], &found));
        assert(rid.page_id == found.page_id && rid.slot_id == found.slot_id);
    }
    assert(table_scan_next(&scan, &row, &rid) == SCAN_END);
    assert(table_scan_next(&scan, &row, &rid) == SCAN_END);
    table_scan_end(&scan);
    assert(table_scan_next(&scan, &row, &rid) == SCAN_ERROR);
}

static void check_allocator(Database *d)
{
    Page p;
    assert(!page_allocate(d, HEAP_PAGE, 1, &p));
    PageId id = p.h.id;
    uint32_t count = d->disk.page_count;
    assert(!transaction_commit(d) && !transaction_begin(d));
    const BufferFrame *held = buffer_pin(&d->buffer, id);
    assert(held && page_release(d, id) == -1);
    buffer_unpin(&d->buffer, held);
    assert(!transaction_rollback(d) && !transaction_begin(d));
    assert(!page_release(d, id));
    assert(!transaction_commit(d) && !transaction_begin(d));
    assert(page_release(d, id) == -1);
    assert(!transaction_rollback(d) && !transaction_begin(d));
    assert(!page_allocate(d, LEAF_PAGE, 2, &p));
    assert(p.h.id == id && p.h.owner == 2 && p.h.type == LEAF_PAGE);
    assert(d->disk.page_count == count && !page_release(d, id));
}

int main(void)
{
    Database db;
    Table t, other;
    assert(!database_open(&db, "foundation.db"));
    assert(db.buffer.disk == &db.disk);
    assert(!transaction_begin(&db));
    check_allocator(&db);
    assert(!database_create_table(&db, "t", &schema, &t));
    assert(!database_create_table(&db, "other", &schema, &other));
    check_scan(t, NULL, 0);

    // Two equal tuples and two slots exactly fill the first page.
    char text[MAX_TEXT + 1];
    memset(text, 'x', sizeof text);
    text[HALF_TEXT] = 0;
    RecordId first = insert(t, 9, text);
    RecordId second = insert(t, 2, text);
    text[HALF_TEXT] = 'x';
    text[2040] = 0; // Only 1999 bytes remain available for another tuple.
    RecordId third = insert(t, 4, text);
    text[HALF_TEXT] = 0;
    assert(first.page_id == second.page_id && third.page_id != first.page_id);
    insert(other, 9, "separate");
    // A broken link must not silently truncate a scan.
    Page saved, broken;
    assert(!buffer_load(&db.buffer, first.page_id, &saved));
    broken = saved;
    broken.h.next = 0;
    assert(!buffer_store(&db.buffer, &broken));
    TableScan scan;
    Tuple row;
    RecordId rid;
    assert(!table_scan_begin(t, &scan));
    assert(table_scan_next(&scan, &row, &rid) == SCAN_ERROR);
    table_scan_end(&scan);
    assert(!buffer_store(&db.buffer, &saved));
    assert(!table_delete(t, 9));
    check_scan(t, (unsigned[]){2, 4}, 2);
    assert(!transaction_commit(&db) && !database_close(&db));

    assert(!database_open(&db, "foundation.db"));
    assert(db.buffer.disk == &db.disk);
    assert(!database_open_table(&db, "t", &t));
    TableInfo info;
    assert(!catalog_info(t, &info) && !fsm_ready(&db.fsm, info.id));
    assert(!transaction_begin(&db));
    RecordId reused = insert(t, 7, text);
    assert(reused.page_id == first.page_id && reused.slot_id == first.slot_id);
    assert(fsm_ready(&db.fsm, info.id));
    check_scan(t, (unsigned[]){7, 2, 4}, 3);

    Value v[] = {{.type = TYPE_INT, .integer = 7}, {.type = TYPE_VARCHAR, .text = ""}};
    assert(!table_update(t, 7, v, 2));
    assert(fsm_find(&db.fsm, info.id, HALF_TEXT - SLOT_BYTES) == first.page_id);
    text[HALF_TEXT] = 'x';
    text[2040] = 'x';
    text[MAX_TEXT] = 0;
    v[1].text = text;
    assert(!table_update(t, 7, v, 2));
    check_scan(t, (unsigned[]){2, 4, 7}, 3);
    assert(!table_delete(t, 2));
    assert(fsm_find(&db.fsm, info.id, 1) == third.page_id);
    assert(!table_delete(t, 4));
    assert(!fsm_find(&db.fsm, info.id, 1));
    assert(!database_open_table(&db, "other", &other));
    check_scan(other, (unsigned[]){9}, 1);
    assert(!table_delete(t, 7));
    check_scan(t, NULL, 0);
    assert(!transaction_commit(&db) && !database_close(&db));
    assert(!db.buffer.disk);
    assert(database_sync(&db) == -1);
    assert(database_close(&db) == -1);
    assert(database_open_table(&db, "t", &t) == RECORD_ERROR);
    assert(!buffer_pin(&db.buffer, 1));
    assert(!buffer_can_replace(&db.buffer));
    puts("[PASS] database lifecycle, allocator, heap scan and free-space map");
}
