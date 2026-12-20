#include "storage/page_allocator.h"
#include "storage/catalog_manager.h"
#include "storage/buffer_manager.h"
#include <string.h>

_Static_assert(sizeof(TableInfo) <= PAYLOAD, "schema must fit a catalog page");
_Static_assert(sizeof(Column) == 70 && sizeof(Schema) == 2244 &&
               sizeof(TableInfo) == 2324, "catalog format");
static int decode(const Page *p, TableInfo *m)
{
    memcpy(m, p->data, sizeof *m);
    return p->h.type == CATALOG_PAGE && p->h.owner == m->id && memchr(m->name, 0, NAME_BYTES) &&
                   schema_key(&m->schema) >= 0
               ? 0
               : -1;
}

int catalog_info(Table t, TableInfo *m)
{
    Page p;
    if (buffer_load(&t.db->buffer, t.catalog_id, &p))
        return -1;
    return decode(&p, m);
}

int catalog_save(Table t, const TableInfo *m)
{
    if (!t.db || t.db->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    Page p;
    if (buffer_load(&t.db->buffer, t.catalog_id, &p) || p.h.type != CATALOG_PAGE || p.h.owner != m->id)
        return transaction_write_result(&t.db->transaction, -1);
    memcpy(p.data, m, sizeof *m);
    return buffer_store(&t.db->buffer, &p);
}

int catalog_open(Database *d, const char *name, Table *t)
{
    if (!name || !*name || strlen(name) >= NAME_BYTES)
        return -1;
    unsigned limit = d->disk.page_count;
    for (PageId id = d->disk.catalog; id;) {
        Page p;
        TableInfo m;
        if (!limit-- || buffer_load(&d->buffer, id, &p) || decode(&p, &m))
            return -1;
        if (!strcmp(name, m.name)) {
            *t = (Table){d, id};
            return 0;
        }
        id = p.h.next;
    }
    return RECORD_NOT_FOUND;
}

static int create_table(Database *d, const char *name, const Schema *s, Table *t)
{
    Table other;
    int rc = catalog_open(d, name, &other);
    if (!rc)
        return RECORD_DUPLICATE;
    if (rc != RECORD_NOT_FOUND || schema_key(s) < 0 || d->disk.next_table == UINT32_MAX)
        return -1;
    Page p;
    if (page_allocate(d, CATALOG_PAGE, d->disk.next_table, &p))
        return -1;
    TableInfo m = {.id = d->disk.next_table};
    m.schema.column_count = s->column_count;
    for (unsigned i = 0; i < s->column_count; i++) {
        const Column *src = &s->columns[i];
        Column *dest = &m.schema.columns[i];
        strcpy(dest->name, src->name);
        dest->type = src->type;
        dest->size = src->size;
        dest->nullable = src->nullable;
        dest->primary_key = src->primary_key;
    }
    strcpy(m.name, name);
    p.h.next = d->disk.catalog;
    memcpy(p.data, &m, sizeof m);
    if (buffer_store(&d->buffer, &p))
        return -1;
    d->disk.catalog = p.h.id;
    d->disk.next_table++;
    if (transaction_log_metadata(d, d->disk.page_count))
        return RECORD_ERROR;
    *t = (Table){d, p.h.id};
    return 0;
}

int catalog_create(Database *db, const char *name, const Schema *schema, Table *out)
{
    if (db->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    int rc = out ? create_table(db, name, schema, out) : RECORD_ERROR;
    return transaction_write_result(&db->transaction, rc);
}
