#include "storage/buffer_manager.h"

static int write_back(DiskManager *d, BufferFrame *f)
{
    if (f->dirty && disk_write_page(d, f->page.h.id, &f->page))
        return -1;
    f->dirty = false;
    return 0;
}

int buffer_flush(DiskManager *d)
{
    for (unsigned i = 0; i < BUFFER_FRAMES; i++)
        if (write_back(d, &d->pool->frames[i]))
            return -1;
    return 0;
}

BufferFrame *buffer_pin(DiskManager *d, PageId id)
{
    if (!id || id >= d->page_count)
        return NULL;
    BufferManager *b = d->pool;
    BufferFrame *v = NULL;
    for (unsigned i = 0; i < BUFFER_FRAMES; i++) {
        BufferFrame *f = &b->frames[i];
        if (f->page.h.id == id) {
            f->pins++;
            f->used = ++b->hits + b->misses;
            return f;
        }
        if (!f->pins && (!v || f->used < v->used))
            v = f;
    }
    b->misses++;
    if (!v || write_back(d, v))
        return NULL;
    Page p;
    if (disk_read_page(d, id, &p) || p.h.id != id)
        return NULL;
    *v = (BufferFrame){.page = p, .pins = 1, .used = b->hits + b->misses};
    return v;
}

void buffer_unpin(BufferFrame *f, bool dirty)
{
    if (f->pins) {
        f->dirty |= dirty;
        f->pins--;
    }
}

int buffer_load(DiskManager *d, PageId id, Page *p)
{
    BufferFrame *f = buffer_pin(d, id);
    if (!f)
        return -1;
    *p = f->page;
    buffer_unpin(f, false);
    return 0;
}

int buffer_store(DiskManager *d, const Page *p)
{
    BufferFrame *f = buffer_pin(d, p->h.id);
    if (!f)
        return -1;
    f->page = *p;
    buffer_unpin(f, true);
    return 0;
}

bool buffer_can_replace(const DiskManager *d)
{
    for (size_t i = 0; i < BUFFER_FRAMES; i++)
        if (!d->pool->frames[i].pins)
            return true;
    return false;
}
