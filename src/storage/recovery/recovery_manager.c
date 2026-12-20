#include "recovery_manager.h"
#include "../disk/file_io.h"
#include "storage/crc32c.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    LSN lsn;
    uint64_t offset;
    TransactionId undo_tx;
    PageId id;
    uint32_t checksum;
} Image;

typedef struct {
    PageId count, catalog, free_head, next_table;
} Metadata;
_Static_assert(sizeof(Metadata) == 16, "WAL metadata layout");

typedef struct {
    Metadata meta;
    LSN meta_lsn;
    PageId high_water;
    Image *images;
    size_t capacity;
    TransactionManager tx;
} Analysis;

static int allocate_image(Analysis *a, PageId id)
{
    if (id != a->meta.count || id == UINT32_MAX)
        return -1;
    if (id >= a->capacity) {
        size_t n = a->capacity ? a->capacity * 2 : 16;
        if (n > SIZE_MAX / sizeof(Image))
            return -1;
        Image *images = realloc(a->images, n * sizeof(Image));
        if (!images)
            return -1;
        a->images = images;
        a->capacity = n;
    }
    // Reallocation after CLR_META starts a new lifetime for this page ID.
    a->images[id] = (Image){.id = id};
    if (++a->meta.count > a->high_water)
        a->high_water = a->meta.count;
    return 0;
}

static int save_undo(TransactionManager *tx, const Page *page, LSN lsn)
{
    if (tx->count == tx->capacity) {
        size_t n = tx->capacity ? tx->capacity * 2 : 4;
        if (n > SIZE_MAX / sizeof(UndoEntry))
            return -1;
        UndoEntry *entries = realloc(tx->undo, n * sizeof(UndoEntry));
        if (!entries)
            return -1;
        tx->undo = entries;
        tx->capacity = n;
    }
    tx->undo[tx->count++] = (UndoEntry){.page = *page, .lsn = lsn};
    return 0;
}

static int analyze_page(Analysis *a, uint64_t offset, const LogRecord *r)
{
    TransactionManager *tx = &a->tx;
    if (r->type == LOG_ALLOC_PAGE && allocate_image(a, r->page_id))
        return -1;
    if (!r->page_id || r->page_id >= a->meta.count)
        return -1;
    Image *image = &a->images[r->page_id];
    Page p;
    memcpy(&p, r->payload + (r->type == LOG_CLR ? sizeof(LSN) : 0), sizeof p);
    uint32_t crc = p.h.checksum;
    p.h.checksum = 0;
    if (p.h.id != r->page_id || crc32c(&p, sizeof p) != crc)
        return -1;
    p.h.checksum = crc;
    if (r->type == LOG_UNDO) {
        if (r->page_id >= tx->page_count || image->undo_tx == r->transaction_id ||
            p.h.page_lsn != image->lsn || crc != image->checksum)
            return -1;
        image->undo_tx = r->transaction_id;
        return save_undo(tx, &p, r->lsn);
    }
    if (p.h.page_lsn != r->lsn)
        return -1;
    if (r->type == LOG_CLR) {
        LSN source;
        memcpy(&source, r->payload, sizeof source);
        if (!tx->count || tx->undo[tx->count - 1].lsn != source)
            return -1;
        Page *before = &tx->undo[--tx->count].page;
        before->h.page_lsn = r->lsn;
        before->h.checksum = crc;
        if (memcmp(before, &p, sizeof p))
            return -1;
    } else if (r->page_id < tx->page_count && image->undo_tx != r->transaction_id)
        return -1;
    image->lsn = r->lsn;
    image->offset = offset;
    image->checksum = crc;
    return 0;
}

static int analyze(uint64_t offset, const LogRecord *r, void *context)
{
    Analysis *a = context;
    TransactionManager *tx = &a->tx;
    Metadata m;
    switch (r->type) {
    case LOG_BEGIN:
        if (memcmp(&a->meta, r->payload, sizeof m))
            return -1;
        tx->transaction_id = r->transaction_id;
        tx->begin_lsn = r->lsn;
        tx->page_count = a->meta.count;
        tx->catalog = a->meta.catalog;
        tx->free_head = a->meta.free_head;
        tx->next_table = a->meta.next_table;
        tx->abort_lsn = tx->clr_meta = 0;
        return 0;
    case LOG_META_UPDATE:
        memcpy(&m, r->payload, sizeof m);
        if (m.count != a->meta.count || m.catalog >= m.count ||
            m.free_head >= m.count || !m.next_table)
            return -1;
        a->meta = m;
        a->meta_lsn = r->lsn;
        return 0;
    case LOG_ABORT:
        tx->abort_lsn = r->lsn;
        return 0;
    case LOG_CLR_META: {
        LSN source;
        memcpy(&source, r->payload, sizeof source);
        m = (Metadata){tx->page_count, tx->catalog, tx->free_head, tx->next_table};
        if (tx->count || tx->clr_meta || source != tx->begin_lsn ||
            memcmp(&m, r->payload + sizeof source, sizeof m))
            return -1;
        a->meta = m;
        a->meta_lsn = tx->clr_meta = r->lsn;
        return 0;
    }
    case LOG_COMMIT:
        tx->count = 0;
        return 0;
    case LOG_END:
        return tx->clr_meta ? 0 : -1;
    case LOG_CHECKPOINT:
        return 0; // log_open tracks the latest checkpoint; history is retained.
    default:
        return analyze_page(a, offset, r);
    }
}

static int by_lsn(const void *left, const void *right)
{
    const Image *a = left, *b = right;
    return (a->lsn > b->lsn) - (a->lsn < b->lsn);
}

static int redo(Database *db, Analysis *a)
{
    DiskManager *d = &db->disk;
    if (d->metadata_lsn > a->meta_lsn || d->page_count > a->high_water)
        return -1;

    // Every record is a full image. Only the last image of each surviving
    // page can affect the result, including uncommitted changes and CLRs.
    size_t pending = 0;
    for (PageId id = 1; id < a->meta.count; id++) {
        Image image = a->images[id];
        Page p;
        if (!disk_read_page(d, id, &p)) {
            if (p.h.page_lsn > image.lsn)
                return -1;
            if (p.h.page_lsn == image.lsn && p.h.checksum == image.checksum)
                continue;
        } else if (errno != EBADMSG && errno != EIO)
            return -1;
        a->images[pending++] = image;
    }
    if (pending)
        qsort(a->images, pending, sizeof(Image), by_lsn);
    if (file_recover_size(d, a->meta.count, a->high_water))
        return -1;
    for (size_t i = 0; i < pending; i++) {
        Image *image = &a->images[i];
        LogRecord r;
        if (log_read(&db->log, image->offset, &r) || r.lsn != image->lsn)
            return -1;
        const uint8_t *bytes = r.payload + (r.type == LOG_CLR ? sizeof(LSN) : 0);
        if (disk_write_page(d, image->id, bytes))
            return -1;
    }
    d->catalog = a->meta.catalog;
    d->free_head = a->meta.free_head;
    d->next_table = a->meta.next_table;
    d->metadata_lsn = a->meta_lsn;
    return 0;
}

int recovery_run(Database *db)
{
    Analysis a = {.meta = {.count = 1, .next_table = 1}, .high_water = 1};
    int rc = log_scan(&db->log, analyze, &a);
    if (!rc)
        rc = redo(db, &a);
    free(a.images);
    if (rc || !db->log.history.active) {
        free(a.tx.undo);
        if (rc || file_sync_db(&db->disk))
            return -1;
    } else {
        // Resume the same rollback protocol, including WAL-before-data.
        db->transaction = a.tx;
        db->transaction.log = &db->log;
        db->transaction.state = a.tx.abort_lsn ? TX_ABORTING : TX_ACTIVE;
        if (transaction_rollback(db)) {
            free(db->transaction.undo);
            db->transaction = (TransactionManager){0};
            return -1;
        }
    }
    uint32_t count;
    return disk_get_page_count(&db->disk, &count) || count != db->disk.page_count ? -1 : 0;
}
