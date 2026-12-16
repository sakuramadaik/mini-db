#include "storage/record_manager.h"

// Adapter for the original two-column API.
static const Schema schema = {2, {{"id", TYPE_INT, 0, 0, 1}, {"code", TYPE_INT, 0, 0, 0}}};
static int open_default(RecordManager *rm, Table *t)
{
    return catalog_open(rm->disk, "__default", t);
}

void record_manager_init(RecordManager *rm, DiskManager *d)
{
    rm->disk = d;
}

int record_insert(RecordManager *rm, const Record *r, RecordId *out)
{
    Table t;
    int rc = open_default(rm, &t);
    if (rc == RECORD_NOT_FOUND)
        rc = catalog_create(rm->disk, "__default", &schema, &t);
    Value v[] = {{.type = TYPE_INT, .integer = r->id}, {.type = TYPE_INT, .integer = r->code}};
    return rc ? rc : table_insert(t, v, 2, out);
}

int record_find(RecordManager *rm, uint32_t key, RecordId *out)
{
    Table t;
    int rc = open_default(rm, &t);
    return rc ? rc : table_find(t, key, out);
}

int record_read(RecordManager *rm, RecordId id, Record *r)
{
    Table t;
    Tuple row;
    Value v[2];
    if (open_default(rm, &t) || table_read(t, id, &row) || tuple_decode(&schema, &row, v, 2))
        return -1;
    *r = (Record){v[0].integer, v[1].integer};
    return 0;
}

int record_update(RecordManager *rm, uint32_t key, uint32_t code)
{
    Table t;
    int rc = open_default(rm, &t);
    Value v[] = {{.type = TYPE_INT, .integer = key}, {.type = TYPE_INT, .integer = code}};
    return rc ? rc : table_update(t, key, v, 2);
}

int record_delete(RecordManager *rm, uint32_t key)
{
    Table t;
    int rc = open_default(rm, &t);
    return rc ? rc : table_delete(t, key);
}
