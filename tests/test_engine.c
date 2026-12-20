#include "storage/database_manager.h"
#include "storage/page_allocator.h"
#include "storage/table_scan.h"
#include "storage/record_manager.h"
#include "storage/buffer_manager.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define ROWS 20000
static const Schema users = {4,
                             {{"name", TYPE_VARCHAR, 4000, 1, 0},
                              {"id", TYPE_INT, 0, 0, 1},
                              {"active", TYPE_BOOL, 0, 0, 0},
                              {"balance", TYPE_BIGINT, 0, 0, 0}}};
static const Schema products = {1, {{"id", TYPE_INT, 0, 0, 1}}};
static void check(Table t, unsigned k, const char *name)
{
    RecordId r;
    Tuple row;
    Value v[4];
    assert(!table_find(t, k, &r) && !table_read(t, r, &row));
    assert(!tuple_decode(&users, &row, v, 4));
    assert(v[1].integer == k && v[2].boolean && v[3].bigint == -9000000000LL);
    if (name)
        assert(!v[0].is_null && !strcmp(name, v[0].text));
    else
        assert(v[0].is_null);
}

static int visit(uint32_t k, RecordId r, void *ctx)
{
    unsigned *next = ctx;
    assert(k == (*next)++ && r.page_id);
    return 0;
}

static void cache(void)
{
    Database d;
    assert(!database_open(&d, "cache.db"));
    assert(!transaction_begin(&d));
    const BufferFrame *held[BUFFER_FRAMES];
    Page p;
    for (unsigned i = 0; i < BUFFER_FRAMES; i++) {
        assert(!page_allocate(&d, HEAP_PAGE, 1, &p));
        p.data[0] = 42;
        assert(!buffer_store(&d.buffer, &p));
        held[i] = buffer_pin(&d.buffer, p.h.id);
        assert(held[i]);
    }
    uint32_t count = d.disk.page_count;
    assert(page_allocate(&d, HEAP_PAGE, 1, &p) == -1);
    assert(d.disk.page_count == count && d.transaction.state == TX_FAILED);
    for (unsigned i = 0; i < BUFFER_FRAMES; i++)
        buffer_unpin(&d.buffer, held[i]);
    assert(!transaction_rollback(&d));
    assert(!transaction_begin(&d));
    for (unsigned i = 0; i < BUFFER_FRAMES; i++) {
        assert(!page_allocate(&d, HEAP_PAGE, 1, &p));
        p.data[0] = 42;
        assert(!buffer_store(&d.buffer, &p));
    }
    assert(!buffer_load(&d.buffer, 1, &p));
    assert(!page_allocate(&d, HEAP_PAGE, 1, &p));
    assert(p.h.id == BUFFER_FRAMES + 1);
    assert(d.buffer.frames[0].page.h.id == 1 && d.buffer.frames[1].page.h.id == p.h.id);
    assert(!buffer_load(&d.buffer, 2, &p) && p.data[0] == 42);
    assert(!transaction_commit(&d));
    assert(!database_close(&d));
}

int main(void)
{
    cache();
    Database d;
    Table a, b, other;
    RecordId r;
    assert(!database_open(&d, "engine.db"));
    assert(!transaction_begin(&d));
    assert(!database_create_table(&d, "users", &users, &a));
    assert(!database_create_table(&d, "products", &products, &b));
    assert(!transaction_commit(&d) && !transaction_begin(&d));
    assert(database_create_table(&d, "users", &users, &other) == RECORD_DUPLICATE);
    assert(!transaction_rollback(&d) && !transaction_begin(&d));
    Schema bad = users;
    bad.columns[1].nullable = 1;
    assert(database_create_table(&d, "bad", &bad, &other) == RECORD_ERROR);
    assert(!transaction_rollback(&d) && !transaction_begin(&d));
    Value v[] = {{.type = TYPE_VARCHAR, .text = "abc"},
                 {.type = TYPE_INT},
                 {.type = TYPE_BOOL, .boolean = true},
                 {.type = TYPE_BIGINT, .bigint = -9000000000LL}};
    assert(table_insert(a, v, 3, &r) == RECORD_ERROR);
    assert(!transaction_rollback(&d) && !transaction_begin(&d));
    v[0].type = TYPE_INT;
    assert(table_insert(a, v, 4, &r) == RECORD_ERROR);
    assert(!transaction_rollback(&d) && !transaction_begin(&d));
    v[0].type = TYPE_VARCHAR;
    assert(!table_insert(b, v + 1, 1, &r));
    assert(table_read(a, r, &(Tuple){0}) == RECORD_ERROR);
    assert(!database_open_table(&d, "users", &other));
    for (unsigned i = 0; i < ROWS; i++) {
        v[1].integer = (i * 7919) % ROWS;
        assert(!table_insert(a, v, 4, &r));
    }
    v[1].integer = 0;
    assert(!transaction_commit(&d) && !transaction_begin(&d));
    assert(table_insert(other, v, 4, &r) == RECORD_DUPLICATE);
    assert(!transaction_rollback(&d) && !transaction_begin(&d));
    char large[4001];
    memset(large, 'x', 4000);
    large[4000] = 0;
    v[0].text = large;
    assert(!table_update(other, 0, v, 4));
    v[0].is_null = true;
    v[1].integer = 1;
    assert(!table_update(a, 1, v, 4));
    assert(d.buffer.hits && d.buffer.misses > BUFFER_FRAMES);
    assert(!transaction_commit(&d));
    assert(!database_close(&d) && !database_open(&d, "engine.db"));
    assert(!database_open_table(&d, "users", &a) && !database_open_table(&d, "products", &b));
    assert(!table_find(b, 0, &r));
    check(a, 0, large);
    check(a, 1, NULL);
    for (unsigned i = 2; i < ROWS; i++)
        check(a, i, "abc");
    TableScan scan;
    Tuple row;
    bool seen[ROWS] = {false};
    assert(!table_scan_begin(a, &scan));
    for (unsigned i = 0; i < ROWS; i++) {
        Value fields[4];
        assert(table_scan_next(&scan, &row, &r) == SCAN_ROW);
        assert(!tuple_decode(&users, &row, fields, 4));
        unsigned key = fields[1].integer;
        assert(key < ROWS && !seen[key]);
        seen[key] = true;
    }
    assert(table_scan_next(&scan, &row, &r) == SCAN_END);
    table_scan_end(&scan);
    unsigned next = 133;
    assert(!table_range(a, 133, 19000, visit, &next) && next == 19001);
    assert(!transaction_begin(&d));
    uint32_t pages = d.disk.page_count;
    for (unsigned i = 0; i < ROWS; i++) {
        unsigned k = i * 3571 % ROWS;
        assert(!table_delete(a, k));
        assert(table_find(a, k, &r) == RECORD_NOT_FOUND);
    }
    TableInfo m;
    assert(!catalog_info(a, &m) && !m.root && !m.first && !m.last);
    assert(!transaction_commit(&d));
    assert(!database_close(&d) && !database_open(&d, "engine.db"));
    assert(!database_open_table(&d, "users", &a));
    assert(!transaction_begin(&d));
    for (unsigned i = 0; i < 500; i++) {
        v[1].integer = i;
        assert(!table_insert(a, v, 4, &r));
    }
    assert(d.disk.page_count == pages);
    next = 0;
    assert(!table_range(a, 0, UINT32_MAX, visit, &next) && next == 500);
    assert(!transaction_commit(&d));
    assert(!database_close(&d));
    FILE *f = fopen("engine.db", "r+b");
    assert(f);
    assert(fputc(0, f) == 0);
    assert(!fclose(f));
    assert(database_open(&d, "engine.db") == -1);
    puts("[PASS] cache, catalog, tuples, B+ tree, persistence and page reuse");
}
