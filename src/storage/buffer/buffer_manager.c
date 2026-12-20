#include "buffer_update.h"
#include "../disk/file_io.h"

static bool available(const BufferManager *b)
{
    return b->disk && (!b->transaction || transaction_readable(b->transaction));
}

static int write_back(BufferManager *b, BufferFrame *f)
{
    if (f->dirty && (!b->log || !f->page.h.page_lsn ||
                     log_flush_until(b->log, f->page.h.page_lsn) ||
                     file_write_frame(b->disk, &f->page)))
        return -1;
    f->dirty = false;
    return 0;
}

int buffer_flush(BufferManager *b)
{
    if (!available(b))
        return -1;
    for (unsigned i = 0; i < BUFFER_FRAMES; i++)
        if (write_back(b, &b->frames[i]))
            return -1;
    return 0;
}

static BufferFrame *pin(BufferManager *b, PageId id)
{
    if (!available(b) || !id || id >= b->disk->page_count)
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

const BufferFrame *buffer_pin(BufferManager *b, PageId id)
{
    return pin(b, id);
}

bool buffer_has_pins(const BufferManager *b)
{
    for (size_t i = 0; i < BUFFER_FRAMES; i++)
        if (b->frames[i].pins)
            return true;
    return false;
}

int buffer_discard_transaction(BufferManager *b)
{
    if (!b->transaction || b->transaction->state == TX_IDLE || buffer_has_pins(b))
        return -1;
    // A single writer assigns a fresh PageLSN on every successful edit.
    // Older dirty frames may still be the only cached copy of committed data.
    for (size_t i = 0; i < BUFFER_FRAMES; i++) {
        PageHeader *h = &b->frames[i].page.h;
        TransactionManager *tx = b->transaction;
        bool discard = h->id >= tx->page_count || h->page_lsn > tx->begin_lsn;
        // An edit can fail after UNDO registration but before REDO publication.
        for (size_t j = 0; !discard && j < tx->count; j++)
            discard = tx->undo[j].page.h.id == h->id;
        if (discard)
            b->frames[i] = (BufferFrame){0};
    }
    return 0;
}

void buffer_unpin(BufferManager *b, const BufferFrame *frame)
{
    for (size_t i = 0; i < BUFFER_FRAMES; i++) {
        BufferFrame *f = &b->frames[i];
        if (f == frame && f->pins) {
            f->pins--;
            return;
        }
    }
}

int buffer_load(BufferManager *b, PageId id, Page *p)
{
    BufferFrame *f = pin(b, id);
    if (!f)
        return -1;
    *p = f->page;
    f->pins--;
    return 0;
}

int buffer_update(BufferManager *b, PageId id, PageEdit edit, const void *arg)
{
    TransactionManager *tx = b->transaction;
    if (!tx || tx->state != TX_ACTIVE)
        return -1;
    BufferFrame *f = pin(b, id);
    if (!f)
        return transaction_write_result(tx, -1);
    // A reader must never observe a partial edit. Keep the frame pinned until done.
    int rc = -1;
    if (f->pins == 1 && !transaction_record_undo(tx, &f->page)) {
        Page candidate = f->page;
        if (!edit(&candidate, arg) && candidate.h.id == id &&
            !log_append_page(tx->log, LOG_REDO, &candidate)) {
            f->page = candidate;
            f->dirty = true;
            rc = 0;
        }
    }
    f->pins--;
    return transaction_write_result(tx, rc);
}

static int replace_page(Page *page, const void *arg)
{
    *page = *(const Page *)arg;
    return 0;
}

int buffer_store(BufferManager *b, const Page *p)
{
    return buffer_update(b, p->h.id, replace_page, p);
}

bool buffer_can_replace(const BufferManager *b)
{
    if (!available(b))
        return false;
    for (size_t i = 0; i < BUFFER_FRAMES; i++)
        if (!b->frames[i].pins)
            return true;
    return false;
}
