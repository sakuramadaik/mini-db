#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "storage/database_manager.h"
#include "storage/record_manager.h"

static const Schema schema = {
    .column_count = 2,
    .columns = {
        {.name = "id", .type = TYPE_INT, .primary_key = true},
        {.name = "code", .type = TYPE_INT},
    },
};

static void check_row(Table table, uint32_t id, uint32_t code)
{
    RecordId rid;
    Tuple row;
    Value values[2];
    assert(table_find(table, id, &rid) == RECORD_OK);
    assert(table_read(table, rid, &row) == RECORD_OK);
    assert(tuple_decode(&schema, &row, values, 2) == 0);
    assert(values[0].integer == id);
    assert(values[1].integer == code);
}

int main(void)
{
    // 単独実行時も既存の DB を上書きしない。
    char path[] = "storage-XXXXXX";
    int fd = mkstemp(path);
    assert(fd >= 0);
    assert(close(fd) == 0);

    Database db;
    Table table;
    RecordId rid;
    Value values[] = {
        {.type = TYPE_INT, .integer = 100},
        {.type = TYPE_INT, .integer = 200},
    };

    assert(database_open(&db, path) == 0);
    assert(!transaction_begin(&db));
    assert(database_create_table(&db, "items", &schema, &table) == RECORD_OK);
    assert(table_insert(table, values, 2, &rid) == RECORD_OK);
    puts("[PASS] INSERT");

    check_row(table, 100, 200);
    puts("[PASS] SELECT");

    assert(!transaction_commit(&db) && !transaction_begin(&db));
    assert(table_insert(table, values, 2, &rid) == RECORD_DUPLICATE);
    assert(!transaction_rollback(&db) && !transaction_begin(&db));
    puts("[PASS] DUPLICATE KEY");

    values[1].integer = 300;
    assert(table_update(table, 100, values, 2) == RECORD_OK);
    check_row(table, 100, 300);
    puts("[PASS] UPDATE");

    assert(!transaction_commit(&db));
    assert(database_close(&db) == 0);
    assert(database_open(&db, path) == 0);
    assert(database_open_table(&db, "items", &table) == RECORD_OK);
    check_row(table, 100, 300);
    puts("[PASS] PERSISTENCE");

    assert(!transaction_begin(&db));
    assert(table_delete(table, 100) == RECORD_OK);
    assert(table_find(table, 100, &rid) == RECORD_NOT_FOUND);
    puts("[PASS] DELETE");

    assert(!transaction_commit(&db));
    assert(database_close(&db) == 0);
    char wal[sizeof path + 4];
    snprintf(wal, sizeof wal, "%s.wal", path);
    assert(!remove(wal));
    assert(remove(path) == 0);
    return 0;
}
