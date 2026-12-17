#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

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

    DiskManager disk;
    Table table;
    RecordId rid;
    Value values[] = {
        {.type = TYPE_INT, .integer = 100},
        {.type = TYPE_INT, .integer = 200},
    };

    assert(disk_open(&disk, path) == 0);
    assert(catalog_create(&disk, "items", &schema, &table) == RECORD_OK);
    assert(table_insert(table, values, 2, &rid) == RECORD_OK);
    puts("[PASS] INSERT");

    check_row(table, 100, 200);
    puts("[PASS] SELECT");

    assert(table_insert(table, values, 2, &rid) == RECORD_DUPLICATE);
    puts("[PASS] DUPLICATE KEY");

    values[1].integer = 300;
    assert(table_update(table, 100, values, 2) == RECORD_OK);
    check_row(table, 100, 300);
    puts("[PASS] UPDATE");

    assert(disk_sync(&disk) == 0);
    assert(disk_close(&disk) == 0);
    assert(disk_open(&disk, path) == 0);
    assert(catalog_open(&disk, "items", &table) == RECORD_OK);
    check_row(table, 100, 300);
    puts("[PASS] PERSISTENCE");

    assert(table_delete(table, 100) == RECORD_OK);
    assert(table_find(table, 100, &rid) == RECORD_NOT_FOUND);
    puts("[PASS] DELETE");

    assert(disk_sync(&disk) == 0);
    assert(disk_close(&disk) == 0);
    assert(remove(path) == 0);
    return 0;
}
