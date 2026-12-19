#pragma once
#include "storage/database.h"
#include "storage/tuple.h"

typedef struct {
    uint32_t id;
    char name[NAME_BYTES];
    Schema schema;
    PageId first, last, root;
} TableInfo;
typedef struct {
    Database *db;
    PageId catalog_id;
} Table;
enum { RECORD_ERROR = -1, RECORD_OK = 0, RECORD_NOT_FOUND = 1, RECORD_DUPLICATE = 2 };

int catalog_create(Database *db, const char *name, const Schema *schema, Table *out);
int catalog_open(Database *db, const char *name, Table *out);
int catalog_info(Table table, TableInfo *out);
// Storage 内部でルートやヒープのリンクを更新するために使用する。
int catalog_save(Table table, const TableInfo *info);
