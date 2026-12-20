#include "storage/page_allocator.h"
#include "../buffer/buffer_update.h"
#include "../disk/file_io.h"

int page_allocate(Database *d, uint16_t type, PageId owner, Page *p)
{
    TransactionManager *tx = &d->transaction;
    if (tx->state != TX_ACTIVE)
        return -1;
    if (type < CATALOG_PAGE || type > BRANCH_PAGE || !owner || !p)
        return transaction_write_result(tx, -1);
    PageId id = d->disk.free_head;
    PageId next = 0;
    if (id) {
        if (buffer_load(&d->buffer, id, p) || p->h.type != FREE_PAGE)
            return transaction_write_result(tx, -1);
        next = p->h.next;
    } else {
        if (!buffer_can_replace(&d->buffer) || disk_allocate_page(&d->disk, &id))
            return transaction_write_result(tx, -1);
    }
    page_init(p, id);
    p->h.type = type;
    p->h.owner = owner;
    if (buffer_store(&d->buffer, p))
        return -1;
    d->disk.free_head = next;
    return 0;
}

static int mark_free(Page *page, const void *arg)
{
    if (page->h.type == FREE_PAGE)
        return -1;
    page_init(page, page->h.id);
    page->h.type = FREE_PAGE;
    page->h.next = *(const PageId *)arg;
    return 0;
}

int page_release(Database *d, PageId id)
{
    if (buffer_update(&d->buffer, id, mark_free, &d->disk.free_head))
        return -1;
    fsm_remove(&d->fsm, id);
    d->disk.free_head = id;
    return 0;
}
