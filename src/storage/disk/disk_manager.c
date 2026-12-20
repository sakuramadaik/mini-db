#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include "storage/disk_manager.h"

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include "file_io.h"
#include "storage/page_manager.h"

#define DB_MAGIC 0x3142444d
#define DB_VERSION 1
typedef struct {
    uint32_t magic, version, size, count, catalog, free_head, next_table;
    uint8_t reserved[PAGE_SIZE - 28];
} FileHeader;
_Static_assert(sizeof(FileHeader) == PAGE_SIZE, "file format");

/*
 * データファイルを開く。
 * 存在しない場合は新規作成する。
 */
int file_open_db(DiskManager *dm, const char *path)
{
    dm->fd = open(path, O_RDWR | O_CREAT, 0644);

    if (dm->fd == -1) {
        return -1;
    }

    if (disk_get_page_count(dm, &dm->page_count))
        goto fail;
    if (!dm->page_count) {
        dm->catalog = dm->free_head = 0;
        dm->next_table = 1;
        if (ftruncate(dm->fd, PAGE_SIZE))
            goto fail;
        dm->page_count = 1;
        if (file_sync_db(dm))
            goto fail;
    } else {
        FileHeader h;
        if (disk_read_page(dm, 0, &h))
            goto fail;
        if (h.magic != DB_MAGIC || h.version != DB_VERSION || h.size != PAGE_SIZE ||
            h.count != dm->page_count || h.catalog >= h.count || h.free_head >= h.count ||
            !h.next_table) {
            errno = EINVAL;
            goto fail;
        }
        dm->catalog = h.catalog;
        dm->free_head = h.free_head;
        dm->next_table = h.next_table;
    }
    return 0;
fail:
    close(dm->fd);
    dm->fd = -1;
    return -1;
}

int file_close_db(DiskManager *dm)
{
    int status = 0;
    if (close(dm->fd))
        status = -1;
    dm->fd = -1;
    return status;
}

/*
 * 現在のファイルサイズからページ数を取得する。
 */
int disk_get_page_count(DiskManager *dm, uint32_t *page_count)
{
    struct stat st;

    if (fstat(dm->fd, &st) == -1) {
        return -1;
    }

    /* ページサイズの倍数でなければ異常 */
    if (st.st_size % PAGE_SIZE != 0) {
        errno = EINVAL;
        return -1;
    }

    if (st.st_size / PAGE_SIZE > UINT32_MAX) {
        errno = EOVERFLOW;
        return -1;
    }

    *page_count = (uint32_t)(st.st_size / PAGE_SIZE);

    return 0;
}

/*
 * 指定されたページを読み込む。
 */
int disk_read_page(DiskManager *dm, PageId page_id, void *buffer)
{
    off_t offset = (off_t)page_id * PAGE_SIZE;
    size_t total = 0;

    while (total < PAGE_SIZE) {

        ssize_t result =
            pread(dm->fd, (uint8_t *)buffer + total, PAGE_SIZE - total, offset + (off_t)total);

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        if (result == 0) {
            errno = EIO;
            return -1;
        }

        total += (size_t)result;
    }

    return 0;
}

/*
 * 指定されたページを書き込む。
 */
int disk_write_page(DiskManager *dm, PageId page_id, const void *buffer)
{
    off_t offset = (off_t)page_id * PAGE_SIZE;
    size_t total = 0;
    uint32_t page_count;

    if (disk_get_page_count(dm, &page_count) == -1) {
        return -1;
    }

    if (page_id >= page_count) {
        errno = EINVAL;
        return -1;
    }

    while (total < PAGE_SIZE) {

        ssize_t result = pwrite(dm->fd, (const uint8_t *)buffer + total, PAGE_SIZE - total,
                                offset + (off_t)total);

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        if (result == 0) {
            errno = EIO;
            return -1;
        }

        total += (size_t)result;
    }

    return 0;
}

/*
 * ファイル末尾に新規ページを追加する。
 */
int disk_allocate_page(DiskManager *dm, PageId *page_id)
{
    uint32_t page_count;

    if (disk_get_page_count(dm, &page_count) == -1) {
        return -1;
    }

    if (page_count == UINT32_MAX) {
        errno = EOVERFLOW;
        return -1;
    }

    off_t new_size = ((off_t)page_count + 1) * PAGE_SIZE;

    if (ftruncate(dm->fd, new_size) == -1) {
        return -1;
    }

    Page page;
    page_init(&page, page_count);
    if (disk_write_page(dm, page_count, &page)) {
        ftruncate(dm->fd, new_size - PAGE_SIZE);
        return -1;
    }
    dm->page_count = page_count + 1;
    *page_id = page_count;

    return 0;
}

/*
 * OSにファイルの永続化を要求する。
 */
int file_sync_db(DiskManager *dm)
{
    FileHeader h = {DB_MAGIC,    DB_VERSION,    PAGE_SIZE,      dm->page_count,
                    dm->catalog, dm->free_head, dm->next_table, {0}};
    if (disk_write_page(dm, 0, &h))
        return -1;
    return fsync(dm->fd);
}

int file_truncate_pages(DiskManager *disk, PageId count)
{
    if (!count || count > disk->page_count ||
        ftruncate(disk->fd, (off_t)count * PAGE_SIZE))
        return -1;
    disk->page_count = count;
    return 0;
}
