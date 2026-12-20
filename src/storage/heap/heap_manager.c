#include "storage/free_space_manager.h"
#include "storage/page_allocator.h"
#include "storage/heap_manager.h"
#include "storage/buffer_manager.h"

static int load(Database *d, const TableInfo *m, PageId id, Page *p)
{
    return buffer_load(&d->buffer, id, p) || p->h.owner != m->id || p->h.type != HEAP_PAGE ? -1 : 0;
}

HeapCursor heap_cursor(Database *d, const TableInfo *m)
{
    return (HeapCursor){d, m->id, 0, m->first, m->last, d->disk.page_count};
}

int heap_next_page(HeapCursor *c, Page *out)
{
    if (!c->next)
        return c->prev == c->last ? 1 : -1;
    if (!c->remaining || buffer_load(&c->db->buffer, c->next, out) ||
        out->h.type != HEAP_PAGE || out->h.owner != c->owner ||
        out->h.prev != c->prev || (out->h.next == 0) != (c->next == c->last))
        return -1;
    c->remaining--;
    c->prev = c->next;
    c->next = out->h.next;
    return 0;
}

static int ensure_map(Database *d, const TableInfo *m)
{
    if (fsm_ready(&d->fsm, m->id))
        return 0;
    if (fsm_init_table(&d->fsm, m->id))
        return -1;
    HeapCursor cursor = heap_cursor(d, m);
    Page page;
    for (;;) {
        int rc = heap_next_page(&cursor, &page);
        if (rc == 1)
            return 0;
        if (rc < 0 || fsm_update(&d->fsm, &page)) {
            fsm_invalidate(&d->fsm, m->id);
            return -1;
        }
    }
}

// The map is a hint. Allocation failure after a successful write must
// not turn the write into an error. Rebuild on the next insert instead.
static int store_row_page(Database *d, const Page *p)
{
    if (buffer_store(&d->buffer, p))
        return -1;
    if (fsm_ready(&d->fsm, p->h.owner) && fsm_update(&d->fsm, p))
        fsm_invalidate(&d->fsm, p->h.owner);
    return 0;
}

int heap_insert(Database *d, TableInfo *m, const Tuple *t, RecordId *r)
{
    if (!d || d->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    Page p;
    if (!t->size || t->size > MAX_TUPLE_SIZE || ensure_map(d, m))
        return transaction_write_result(&d->transaction, -1);
    PageId id;
    while ((id = fsm_find(&d->fsm, m->id, t->size)) != 0) {
        if (load(d, m, id, &p))
            return transaction_write_result(&d->transaction, -1);
        int rc = page_add(&p, t, &r->slot_id);
        if (rc < 0)
            return transaction_write_result(&d->transaction, -1);
        if (!rc) {
            r->page_id = id;
            return store_row_page(d, &p);
        }
        // Correct an optimistic estimate before looking for another page.
        if (fsm_update(&d->fsm, &p))
            return transaction_write_result(&d->transaction, -1);
    }
    if (page_allocate(d, HEAP_PAGE, m->id, &p) || page_add(&p, t, &r->slot_id))
        return transaction_write_result(&d->transaction, -1);
    p.h.prev = m->last;
    r->page_id = p.h.id;
    if (buffer_store(&d->buffer, &p))
        return transaction_write_result(&d->transaction, -1);
    if (m->last) {
        Page prev;
        if (load(d, m, m->last, &prev))
            return transaction_write_result(&d->transaction, -1);
        prev.h.next = p.h.id;
        if (buffer_store(&d->buffer, &prev))
            return transaction_write_result(&d->transaction, -1);
    } else
        m->first = p.h.id;
    m->last = p.h.id;
    if (fsm_update(&d->fsm, &p))
        fsm_invalidate(&d->fsm, m->id);
    return 0;
}

int heap_read(Database *d, const TableInfo *m, RecordId r, Tuple *t)
{
    Page p;
    if (load(d, m, r.page_id, &p))
        return -1;
    return page_get(&p, r.slot_id, t);
}

int heap_replace(Database *d, const TableInfo *m, RecordId r, const Tuple *t)
{
    if (!d || d->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    Page p;
    if (load(d, m, r.page_id, &p))
        return transaction_write_result(&d->transaction, -1);
    int rc = page_replace(&p, r.slot_id, t);
    // Positive means the caller should relocate this row within the same TX.
    if (rc < 0)
        return transaction_write_result(&d->transaction, rc);
    return rc ? rc : store_row_page(d, &p);
}

int heap_delete(Database *d, TableInfo *m, RecordId r)
{
    if (!d || d->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    Page p, q;
    if (load(d, m, r.page_id, &p) || page_delete(&p, r.slot_id))
        return transaction_write_result(&d->transaction, -1);
    if (page_get_record_count(&p))
        return store_row_page(d, &p);
    if (p.h.prev) {
        if (load(d, m, p.h.prev, &q))
            return transaction_write_result(&d->transaction, -1);
        q.h.next = p.h.next;
        if (buffer_store(&d->buffer, &q))
            return transaction_write_result(&d->transaction, -1);
    } else
        m->first = p.h.next;
    if (p.h.next) {
        if (load(d, m, p.h.next, &q))
            return transaction_write_result(&d->transaction, -1);
        q.h.prev = p.h.prev;
        if (buffer_store(&d->buffer, &q))
            return transaction_write_result(&d->transaction, -1);
    } else
        m->last = p.h.prev;
    return page_release(d, r.page_id);
}
