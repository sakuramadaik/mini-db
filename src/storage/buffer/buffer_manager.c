#include "storage/buffer_manager.h"

static int write_back(BufferManager *b, BufferFrame *f)
{
    if (f->dirty && disk_write_page(b->disk, f->page.h.id, &f->page))
        return -1;
    f->dirty = false;
    return 0;
}

int buffer_flush(BufferManager *b)
{
    if (!b->disk)
        return -1;
    for (unsigned i = 0; i < BUFFER_FRAMES; i++)
        if (write_back(b, &b->frames[i]))
            return -1;
    return 0;
}

BufferFrame *buffer_pin(BufferManager *b, PageId id)
{
    if (!b->disk || !id || id >= b->disk->page_count)
        return NULL;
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
    if (!v || write_back(b, v))
        return NULL;
    Page p;
    if (disk_read_page(b->disk, id, &p) || p.h.id != id)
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

int buffer_load(BufferManager *b, PageId id, Page *p)
{
    BufferFrame *f = buffer_pin(b, id);
    if (!f)
        return -1;
    *p = f->page;
    buffer_unpin(f, false);
    return 0;
}

int buffer_store(BufferManager *b, const Page *p)
{
    BufferFrame *f = buffer_pin(b, p->h.id);
    if (!f)
        return -1;
    f->page = *p;
    buffer_unpin(f, true);
    return 0;
}

bool buffer_can_replace(const BufferManager *b)
{
    if (!b->disk)
        return false;
    for (size_t i = 0; i < BUFFER_FRAMES; i++)
        if (!b->frames[i].pins)
            return true;
    return false;
}
