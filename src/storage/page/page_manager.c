#include "storage/page_manager.h"
#include <string.h>

typedef struct {
    uint16_t offset, size;
} Slot;
void page_init(Page *p, PageId id)
{
    *p = (Page){.h = {.id = id, .type = HEAP_PAGE, .upper = PAYLOAD}};
}

PageId page_get_id(const Page *p)
{
    return p->h.id;
}

_Static_assert(sizeof(Slot) == SLOT_BYTES, "slot format");
static Slot slot(const Page *p, SlotId i)
{
    Slot s;
    memcpy(&s, p->data + i * sizeof s, sizeof s);
    return s;
}

static bool valid(const Page *p)
{
    return p->h.type == HEAP_PAGE && p->h.lower <= p->h.upper && p->h.upper <= PAYLOAD &&
           p->h.lower == sizeof(Slot) * p->h.count;
}

uint32_t page_get_record_count(const Page *p)
{
    unsigned n = 0;
    if (valid(p))
        for (unsigned i = 0; i < p->h.count; i++)
            n += slot(p, i).size != 0;
    return n;
}

int page_get(const Page *p, SlotId i, Tuple *t)
{
    if (!valid(p) || i >= p->h.count)
        return -1;
    Slot s = slot(p, i);
    if (!s.size || s.offset < p->h.upper || s.offset + s.size > PAYLOAD)
        return -1;
    t->size = s.size;
    memcpy(t->bytes, p->data + s.offset, s.size);
    return 0;
}

static int put(Page *p, SlotId i, const Tuple *t)
{
    unsigned low = p->h.lower + (i == p->h.count ? sizeof(Slot) : 0);
    if (!t->size)
        return -1;
    if (low + t->size > p->h.upper)
        return 1;
    p->h.lower = low;
    p->h.upper -= t->size;
    if (i == p->h.count)
        p->h.count++;
    Slot s = {p->h.upper, t->size};
    memcpy(p->data + i * sizeof s, &s, sizeof s);
    memcpy(p->data + s.offset, t->bytes, s.size);
    return 0;
}

int page_add(Page *p, const Tuple *t, SlotId *i)
{
    if (!valid(p))
        return -1;
    for (*i = 0; *i < p->h.count; (*i)++)
        if (!slot(p, *i).size)
            break;
    return put(p, *i, t);
}

// Repack into scratch space so a failed resize leaves all RIDs intact.
int page_replace(Page *p, SlotId i, const Tuple *t)
{
    if (!valid(p) || i >= p->h.count || !slot(p, i).size)
        return -1;
    Page out = {.h = p->h};
    out.h.upper = PAYLOAD;
    for (unsigned j = 0; j < p->h.count; j++) {
        if (j == i || !slot(p, j).size)
            continue;
        Tuple old;
        if (page_get(p, j, &old) || put(&out, j, &old))
            return -1;
    }
    if (t) {
        int rc = put(&out, i, t);
        if (rc)
            return rc;
    }
    *p = out;
    return 0;
}

int page_delete(Page *p, SlotId i)
{
    return page_replace(p, i, NULL);
}

int page_insert_capacity(const Page *p)
{
    if (!valid(p))
        return -1;
    int bytes = p->h.upper - p->h.lower;
    for (SlotId i = 0; i < p->h.count; i++)
        if (!slot(p, i).size)
            return bytes;
    return bytes > (int)sizeof(Slot) ? bytes - (int)sizeof(Slot) : 0;
}

int page_next(const Page *p, SlotId *cursor, Tuple *row)
{
    if (!valid(p))
        return -1;
    while (*cursor < p->h.count) {
        SlotId i = (*cursor)++;
        if (slot(p, i).size)
            return page_get(p, i, row);
    }
    return 1;
}
