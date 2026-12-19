#include "storage/page_allocator.h"
#include "storage/buffer_manager.h"
#include "storage/free_space_manager.h"

int page_allocate(DiskManager *d, uint16_t type, PageId owner, Page *p)
{
    if (type < CATALOG_PAGE || type > BRANCH_PAGE || !owner)
        return -1;
    PageId id = d->free_head;
    if (id) {
        BufferFrame *f = buffer_pin(d, id);
        if (!f)
            return -1;
        if (f->pins != 1 || f->page.h.type != FREE_PAGE) {
            buffer_unpin(f, false);
            return -1;
        }
        d->free_head = f->page.h.next;
        buffer_unpin(f, false);
    } else {
        // Do not extend the file if every frame is held by the caller.
        if (!buffer_can_replace(d) || disk_allocate_page(d, &id))
            return -1;
    }
    page_init(p, id);
    p->h.type = type;
    p->h.owner = owner;
    return buffer_store(d, p);
}

int page_release(DiskManager *d, PageId id)
{
    BufferFrame *f = buffer_pin(d, id);
    if (!f)
        return -1;
    if (f->pins != 1 || f->page.h.type == FREE_PAGE) {
        buffer_unpin(f, false);
        return -1;
    }
    fsm_remove(d->fsm, id);
    page_init(&f->page, id);
    f->page.h.type = FREE_PAGE;
    f->page.h.next = d->free_head;
    d->free_head = id;
    buffer_unpin(f, true);
    return 0;
}
