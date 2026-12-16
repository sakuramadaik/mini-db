#include "storage/heap_manager.h"
#include "storage/buffer_manager.h"

static int load(DiskManager *d, const TableInfo *m, PageId id, Page *p)
{
    return buffer_load(d, id, p) || p->h.owner != m->id || p->h.type != HEAP_PAGE ? -1 : 0;
}

int heap_insert(DiskManager *d, TableInfo *m, const Tuple *t, RecordId *r)
{
    Page p;
    unsigned limit = d->page_count;
    for (PageId id = m->last; id; id = p.h.prev) {
        if (!limit-- || load(d, m, id, &p))
            return -1;
        int rc = page_add(&p, t, &r->slot_id);
        if (rc < 0)
            return -1;
        if (!rc) {
            r->page_id = id;
            return buffer_store(d, &p);
        }
    }
    if (buffer_new(d, HEAP_PAGE, m->id, &p) || page_add(&p, t, &r->slot_id))
        return -1;
    p.h.prev = m->last;
    r->page_id = p.h.id;
    if (buffer_store(d, &p))
        return -1;
    if (m->last) {
        Page prev;
        if (load(d, m, m->last, &prev))
            return -1;
        prev.h.next = p.h.id;
        if (buffer_store(d, &prev))
            return -1;
    } else
        m->first = p.h.id;
    m->last = p.h.id;
    return 0;
}

int heap_read(DiskManager *d, const TableInfo *m, RecordId r, Tuple *t)
{
    Page p;
    if (load(d, m, r.page_id, &p))
        return -1;
    return page_get(&p, r.slot_id, t);
}

int heap_replace(DiskManager *d, const TableInfo *m, RecordId r, const Tuple *t)
{
    Page p;
    if (load(d, m, r.page_id, &p))
        return -1;
    int rc = page_replace(&p, r.slot_id, t);
    return rc ? rc : buffer_store(d, &p);
}

int heap_delete(DiskManager *d, TableInfo *m, RecordId r)
{
    Page p, q;
    if (load(d, m, r.page_id, &p) || page_delete(&p, r.slot_id))
        return -1;
    if (page_get_record_count(&p))
        return buffer_store(d, &p);
    if (p.h.prev) {
        if (load(d, m, p.h.prev, &q))
            return -1;
        q.h.next = p.h.next;
        if (buffer_store(d, &q))
            return -1;
    } else
        m->first = p.h.next;
    if (p.h.next) {
        if (load(d, m, p.h.next, &q))
            return -1;
        q.h.prev = p.h.prev;
        if (buffer_store(d, &q))
            return -1;
    } else
        m->last = p.h.prev;
    return buffer_free(d, r.page_id);
}
