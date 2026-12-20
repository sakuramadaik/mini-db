#include "storage/crc32c.h"
#include "storage/database_manager.h"
#include "storage/record_manager.h"
#include "storage/page_allocator.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static void reject_v1(void)
{
    // Empty v1 database, including next_table = 1.
    uint8_t old[4096] = {'M', 'D', 'B', '1', 1, [9] = 16, [12] = 1, [24] = 1};
    FILE *f = fopen("v1.db", "wb");
    assert(f && fwrite(old, 1, sizeof old, f) == sizeof old && !fclose(f));
    Database db;
    assert(database_open(&db, "v1.db") == -1 && errno == ENOTSUP);
    uint8_t bytes[4096];
    f = fopen("v1.db", "rb");
    assert(f && fread(bytes, 1, sizeof bytes, f) == sizeof bytes);
    assert(!memcmp(old, bytes, sizeof old) && fgetc(f) == EOF && !fclose(f));
}

static void flip_byte(long offset)
{
    FILE *f = fopen("v2.db", "r+b");
    assert(f && !fseek(f, offset, SEEK_SET));
    int c = fgetc(f);
    assert(c != EOF && !fseek(f, offset, SEEK_SET));
    assert(fputc(c ^ 1, f) != EOF && !fclose(f));
}

static void check_images(void)
{
    Database db;
    assert(!database_open(&db, "v2.db"));
    uint8_t id[16];
    memcpy(id, db.disk.database_id, sizeof id);
    assert(memcmp(id, (uint8_t[16]){0}, sizeof id));
    assert(!db.disk.metadata_lsn);
    assert(!transaction_begin(&db));
    Page p;
    assert(!page_allocate(&db, HEAP_PAGE, 1, &p));
    PageId pid = p.h.id;
    assert(pid == 1);
    assert(!buffer_load(&db.buffer, pid, &p) && p.h.page_lsn);
    p.h.page_lsn = UINT64_C(0x1122334455667788);
    assert(!buffer_store(&db.buffer, &p) && !transaction_commit(&db));
    LSN meta = db.disk.metadata_lsn, redo = db.log.history.last_lsn - 1;
    assert(meta && redo > meta);
    assert(!database_close(&db));

    FILE *f = fopen("v2.db", "rb");
    for (int i = 0; i < 2; i++) {
        uint8_t bytes[4096];
        assert(f && fread(bytes, 1, sizeof bytes, f) == sizeof bytes);
        if (!i) {
            assert(bytes[4] == 2 && !memcmp(bytes + 40, &meta, sizeof meta));
            assert(!memcmp(bytes + 48, id, sizeof id));
        } else {
            assert(bytes[0] == 1 && !memcmp(bytes + 24, &redo, sizeof redo));
        }
        uint32_t stored;
        memcpy(&stored, bytes + 32, 4);
        memset(bytes + 32, 0, 4);
        assert(crc32c(bytes, sizeof bytes) == stored);
    }
    assert(fgetc(f) == EOF && !fclose(f));
    assert(!database_open(&db, "v2.db"));
    assert(!memcmp(id, db.disk.database_id, sizeof id));
    assert(db.disk.metadata_lsn == meta);
    assert(!buffer_load(&db.buffer, pid, &p) && p.h.page_lsn == redo);
    assert(!database_close(&db));

    flip_byte(8191);
    assert(!database_open(&db, "v2.db"));
    assert(buffer_load(&db.buffer, pid, &p) == -1 && errno == EBADMSG);
    assert(!database_close(&db));
    flip_byte(8191);
    flip_byte(48);
    assert(database_open(&db, "v2.db") == -1 && errno == EBADMSG);
}

static void check_tuple(void)
{
    Schema s = {.column_count = 2, .columns = {
        {.name = "id", .type = TYPE_INT, .primary_key = true},
        {.name = "value", .type = TYPE_VARCHAR, .size = 4044}
    }};
    char text[4045];
    memset(text, 'x', sizeof text);
    text[4044] = 0;
    Value v[] = {{.type = TYPE_INT, .integer = 1}, {.type = TYPE_VARCHAR, .text = text}};
    Tuple row;
    assert(tuple_encode(&s, v, 2, &row) == -1);
    text[4043] = 0;
    assert(!tuple_encode(&s, v, 2, &row) && row.size == 4052);
    Page p;
    SlotId slot;
    page_init(&p, 1);
    assert(!page_add(&p, &row, &slot) && !page_insert_capacity(&p));
    assert(page_add(&p, &row, &slot) == 1);
}

static void check_catalog_index(void)
{
    Database db;
    Table t;
    Schema s = {.column_count = MAX_COLUMNS};
    Value values[MAX_COLUMNS] = {0};
    for (unsigned i = 0; i < MAX_COLUMNS; i++) {
        snprintf(s.columns[i].name, NAME_BYTES, "c%u", i);
        s.columns[i].type = values[i].type = TYPE_INT;
    }
    s.columns[0].primary_key = true;
    assert(!database_open(&db, "wide.db"));
    assert(!transaction_begin(&db));
    assert(!database_create_table(&db, "wide", &s, &t));
    assert(!transaction_commit(&db) && !transaction_begin(&db));
    s.column_count++;
    assert(database_create_table(&db, "too_many", &s, &t) == RECORD_ERROR);
    assert(!transaction_rollback(&db) && !transaction_begin(&db));
    RecordId rid;
    TableInfo info;
    Page root;
    for (unsigned k = 1; k <= 129; k++) {
        values[0].integer = k;
        assert(!table_insert(t, values, MAX_COLUMNS, &rid));
        if (k == 128) {
            assert(!catalog_info(t, &info) && !buffer_load(&db.buffer, info.root, &root));
            assert(root.h.type == LEAF_PAGE && root.h.count == 128);
        }
    }
    assert(!transaction_commit(&db));
    assert(!database_close(&db) && !database_open(&db, "wide.db"));
    assert(!database_open_table(&db, "wide", &t) && !catalog_info(t, &info));
    assert(info.schema.column_count == MAX_COLUMNS);
    assert(!buffer_load(&db.buffer, info.root, &root));
    assert(root.h.type == BRANCH_PAGE && root.h.count == 2);
    for (unsigned k = 1; k <= 129; k++)
        assert(!table_find(t, k, &rid));
    assert(!database_close(&db));
}

int main(void)
{
    assert(crc32c("123456789", 9) == 0xe3069283);
    reject_v1();
    check_images();
    check_tuple();
    check_catalog_index();
    puts("[PASS] v2 layout, v1 rejection, CRC32C, tuple, catalog and index limits");
}
