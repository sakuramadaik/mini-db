#include "storage/record_manager.h"
#include "storage/heap_manager.h"

int table_find(Table t, uint32_t key, RecordId *r)
{
    TableInfo m;
    if (catalog_info(t, &m))
        return -1;
    return index_find(t.disk, &m, key, r);
}

int table_read(Table t, RecordId r, Tuple *out)
{
    TableInfo m;
    if (catalog_info(t, &m))
        return -1;
    return heap_read(t.disk, &m, r, out);
}

int table_range(Table t, uint32_t lo, uint32_t hi, RangeVisit visit, void *ctx)
{
    TableInfo m;
    if (!visit || catalog_info(t, &m))
        return -1;
    return index_range(t.disk, &m, lo, hi, visit, ctx);
}

int table_insert(Table t, const Value *v, size_t count, RecordId *r)
{
    TableInfo m;
    Tuple row;
    DiskManager *d = t.disk;
    if (!r || catalog_info(t, &m) || tuple_encode(&m.schema, v, count, &row))
        return -1;
    uint32_t key = v[schema_key(&m.schema)].integer;
    RecordId other;
    int rc = index_find(d, &m, key, &other);
    if (rc != RECORD_NOT_FOUND)
        return rc ? rc : RECORD_DUPLICATE;
    if (heap_insert(d, &m, &row, r))
        return -1;
    if (index_insert(d, &m, key, *r)) {
        heap_delete(d, &m, *r);
        return -1;
    }
    return catalog_save(t, &m);
}

int table_update(Table t, uint32_t key, const Value *v, size_t count)
{
    TableInfo m;
    Tuple row;
    DiskManager *d = t.disk;
    if (catalog_info(t, &m) || tuple_encode(&m.schema, v, count, &row) ||
        v[schema_key(&m.schema)].integer != key)
        return -1;
    RecordId old, fresh;
    int rc = index_find(d, &m, key, &old);
    if (rc)
        return rc;
    rc = heap_replace(d, &m, old, &row);
    if (rc <= 0)
        return rc;
    // A growing row may need a different page. Install the new RID before freeing the old one.
    if (heap_insert(d, &m, &row, &fresh))
        return -1;
    if (index_relocate(d, &m, key, fresh)) {
        heap_delete(d, &m, fresh);
        return -1;
    }
    if (heap_delete(d, &m, old))
        return -1;
    return catalog_save(t, &m);
}

int table_delete(Table t, uint32_t key)
{
    TableInfo m;
    RecordId r;
    if (catalog_info(t, &m))
        return -1;
    int rc = index_find(t.disk, &m, key, &r);
    if (rc)
        return rc;
    if (index_remove(t.disk, &m, key) || heap_delete(t.disk, &m, r))
        return -1;
    return catalog_save(t, &m);
}
