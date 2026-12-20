#include "storage/page_allocator.h"
#include "storage/bptree.h"
#include "storage/buffer_manager.h"
#include <string.h>

// Branch entries store the inclusive maximum and page ID of each child.
// Leaves store actual keys and RIDs. One extra entry is scratch for splits.
#define ORDER 128
#define MAX_DEPTH 16
typedef struct {
    uint32_t key;
    PageId page;
    SlotId slot, reserved;
} Entry;
typedef struct {
    PageHeader h;
    Entry items[ORDER + 1];
} Node;
_Static_assert(sizeof(Entry) == 12, "index format");
_Static_assert(sizeof(Entry) * ORDER <= PAYLOAD, "node overflow");
static int load(Database *d, const TableInfo *m, PageId id, Node *n)
{
    Page p;
    if (buffer_load(&d->buffer, id, &p) || p.h.owner != m->id || !p.h.count || p.h.count > ORDER ||
        (p.h.type != LEAF_PAGE && p.h.type != BRANCH_PAGE))
        return -1;
    n->h = p.h;
    memcpy(n->items, p.data, n->h.count * sizeof(Entry));
    return 0;
}

static int save(Database *d, const Node *n)
{
    Page p = {.h = n->h};
    memcpy(p.data, n->items, n->h.count * sizeof(Entry));
    return buffer_store(&d->buffer, &p);
}

static int create(Database *d, TableInfo *m, unsigned type, Node *n)
{
    Page p;
    if (page_allocate(d, type, m->id, &p))
        return -1;
    n->h = p.h;
    return 0;
}

static Entry child(const Node *n)
{
    return (Entry){n->items[n->h.count - 1].key, n->h.id, 0, 0};
}

static unsigned lower(const Node *n, uint32_t key)
{
    unsigned a = 0, b = n->h.count;
    while (a < b) {
        unsigned mid = (a + b) / 2;
        if (n->items[mid].key < key)
            a = mid + 1;
        else
            b = mid;
    }
    return a;
}

static int leaf(Database *d, const TableInfo *m, uint32_t key, Node *n)
{
    PageId id = m->root;
    if (!id)
        return RECORD_NOT_FOUND;
    for (int depth = 0; depth < MAX_DEPTH; depth++) {
        if (load(d, m, id, n))
            return -1;
        if (n->h.type == LEAF_PAGE)
            return 0;
        unsigned i = lower(n, key);
        if (i == n->h.count)
            return RECORD_NOT_FOUND;
        id = n->items[i].page;
    }
    return -1;
}

static RecordId rid(Entry e)
{
    return (RecordId){e.page, e.slot};
}

int index_find(Database *d, const TableInfo *m, uint32_t key, RecordId *out)
{
    Node n;
    int rc = leaf(d, m, key, &n);
    if (rc)
        return rc;
    unsigned i = lower(&n, key);
    if (i == n.h.count || n.items[i].key != key)
        return RECORD_NOT_FOUND;
    *out = rid(n.items[i]);
    return 0;
}

int index_range(Database *d, const TableInfo *m, uint32_t lo, uint32_t hi, RangeVisit visit,
                void *ctx)
{
    Node n;
    int rc = leaf(d, m, lo, &n);
    if (rc)
        return rc == RECORD_NOT_FOUND ? 0 : rc;
    unsigned limit = d->disk.page_count;
    for (unsigned i = lower(&n, lo);; i = 0) {
        for (; i < n.h.count; i++) {
            Entry e = n.items[i];
            if (e.key > hi)
                return 0;
            rc = visit(e.key, rid(e), ctx);
            if (rc)
                return rc;
        }
        if (!n.h.next)
            return 0;
        if (!limit-- || load(d, m, n.h.next, &n) || n.h.type != LEAF_PAGE)
            return -1;
    }
}

static void add(Node *n, unsigned i, Entry e)
{
    memmove(n->items + i + 1, n->items + i, (n->h.count - i) * sizeof e);
    n->items[i] = e;
    n->h.count++;
}

static void erase(Node *n, unsigned i)
{
    n->h.count--;
    memmove(n->items + i, n->items + i + 1, (n->h.count - i) * sizeof(Entry));
}

// Return a new right sibling to the caller when the split propagates.
static int insert(Database *d, TableInfo *m, Node *n, Entry e, Entry *right, unsigned depth)
{
    if (depth >= MAX_DEPTH)
        return -1;
    unsigned i = lower(n, e.key);
    if (n->h.type == LEAF_PAGE) {
        if (i < n->h.count && n->items[i].key == e.key)
            return RECORD_DUPLICATE;
        add(n, i, e);
    } else {
        if (i == n->h.count)
            i--;
        Node c;
        Entry extra = {0};
        if (load(d, m, n->items[i].page, &c))
            return -1;
        int rc = insert(d, m, &c, e, &extra, depth + 1);
        if (rc)
            return rc;
        n->items[i] = child(&c);
        if (extra.page)
            add(n, i + 1, extra);
    }
    if (n->h.count > ORDER) {
        Node r;
        if (create(d, m, n->h.type, &r))
            return -1;
        r.h.count = n->h.count - ORDER / 2;
        n->h.count = ORDER / 2;
        memcpy(r.items, n->items + n->h.count, r.h.count * sizeof(Entry));
        r.h.next = n->h.next;
        n->h.next = r.h.id;
        if (save(d, &r))
            return -1;
        *right = child(&r);
    }
    return save(d, n);
}

int index_insert(Database *d, TableInfo *m, uint32_t k, RecordId r)
{
    if (!d || d->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    Node n;
    Entry extra = {0};
    if (m->root ? load(d, m, m->root, &n) : create(d, m, LEAF_PAGE, &n))
        return transaction_write_result(&d->transaction, -1);
    int rc = insert(d, m, &n, (Entry){k, r.page_id, r.slot_id, 0}, &extra, 0);
    if (rc)
        return transaction_write_result(&d->transaction, rc);
    if (extra.page) {
        Node root;
        if (create(d, m, BRANCH_PAGE, &root))
            return transaction_write_result(&d->transaction, -1);
        add(&root, 0, child(&n));
        add(&root, 1, extra);
        if (save(d, &root))
            return transaction_write_result(&d->transaction, -1);
        m->root = root.h.id;
    } else
        m->root = n.h.id;
    return 0;
}

int index_relocate(Database *d, TableInfo *m, uint32_t k, RecordId r)
{
    if (!d || d->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    Node n;
    if (leaf(d, m, k, &n))
        return transaction_write_result(&d->transaction, -1);
    unsigned i = lower(&n, k);
    if (i == n.h.count || n.items[i].key != k)
        return transaction_write_result(&d->transaction, -1);
    n.items[i] = (Entry){k, r.page_id, r.slot_id, 0};
    return save(d, &n);
}

// Combine neighbors, then either release the right page or divide evenly.
static int balance(Database *d, TableInfo *m, Node *p, unsigned i, Node *c)
{
    if (p->h.count < 2)
        return -1;
    Node sibling;
    unsigned j = i ? i - 1 : 1;
    if (load(d, m, p->items[j].page, &sibling) || sibling.h.type != c->h.type)
        return -1;
    Node *l = i ? &sibling : c, *r = i ? c : &sibling;
    unsigned left = i ? i - 1 : 0;
    Entry all[ORDER * 2];
    unsigned total = l->h.count + r->h.count;
    memcpy(all, l->items, l->h.count * sizeof(Entry));
    memcpy(all + l->h.count, r->items, r->h.count * sizeof(Entry));
    if (total <= ORDER) {
        l->h.next = r->h.next;
        l->h.count = total;
        erase(p, left + 1);
        if (page_release(d, r->h.id))
            return -1;
    } else {
        l->h.count = total / 2;
        r->h.count = total - l->h.count;
        memcpy(r->items, all + l->h.count, r->h.count * sizeof(Entry));
        p->items[left + 1] = child(r);
        if (save(d, r))
            return -1;
    }
    memcpy(l->items, all, l->h.count * sizeof(Entry));
    p->items[left] = child(l);
    return save(d, l);
}

static int remove_key(Database *d, TableInfo *m, Node *n, uint32_t key, unsigned depth)
{
    if (depth >= MAX_DEPTH)
        return -1;
    unsigned i = lower(n, key);
    if (i == n->h.count)
        return RECORD_NOT_FOUND;
    if (n->h.type == LEAF_PAGE) {
        if (n->items[i].key != key)
            return RECORD_NOT_FOUND;
        erase(n, i);
        return 0;
    }
    Node c;
    if (load(d, m, n->items[i].page, &c))
        return -1;
    int rc = remove_key(d, m, &c, key, depth + 1);
    if (rc)
        return rc;
    if (c.h.count < ORDER / 2)
        return balance(d, m, n, i, &c);
    n->items[i] = child(&c);
    return save(d, &c);
}

int index_remove(Database *d, TableInfo *m, uint32_t key)
{
    if (!d || d->transaction.state != TX_ACTIVE)
        return RECORD_ERROR;
    if (!m->root)
        return transaction_write_result(&d->transaction, RECORD_NOT_FOUND);
    Node n;
    if (load(d, m, m->root, &n))
        return transaction_write_result(&d->transaction, -1);
    int rc = remove_key(d, m, &n, key, 0);
    if (rc)
        return transaction_write_result(&d->transaction, rc);
    if (!n.h.count || (n.h.type == BRANCH_PAGE && n.h.count == 1)) {
        if (page_release(d, n.h.id))
            return transaction_write_result(&d->transaction, -1);
        m->root = n.h.count ? n.items[0].page : 0;
        return 0;
    }
    return save(d, &n);
}
