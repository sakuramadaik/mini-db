#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include "storage/disk_manager.h"

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

/*
 * データファイルを開く。
 * 存在しない場合は新規作成する。
 */
int disk_open(DiskManager *dm, const char *path)
{
    dm->fd = open(path, O_RDWR | O_CREAT, 0644);

    if (dm->fd == -1) {
        return -1;
    }

    return 0;
}

/*
 * データファイルを閉じる。
 */
int disk_close(DiskManager *dm)
{
    int result = close(dm->fd);

    dm->fd = -1;

    return result;
}

/*
 * 現在のファイルサイズからページ数を取得する。
 */
int disk_get_page_count(
    DiskManager *dm,
    uint32_t *page_count
)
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
int disk_read_page(
    DiskManager *dm,
    PageId page_id,
    void *buffer
)
{
    off_t offset = (off_t)page_id * PAGE_SIZE;
    size_t total = 0;

    while (total < PAGE_SIZE) {

        ssize_t result = pread(
            dm->fd,
            (uint8_t *)buffer + total,
            PAGE_SIZE - total,
            offset + (off_t)total
        );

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
int disk_write_page(
    DiskManager *dm,
    PageId page_id,
    const void *buffer
)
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

        ssize_t result = pwrite(
            dm->fd,
            (const uint8_t *)buffer + total,
            PAGE_SIZE - total,
            offset + (off_t)total
        );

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
int disk_allocate_page(
    DiskManager *dm,
    PageId *page_id
)
{
    uint32_t page_count;

    if (disk_get_page_count(dm, &page_count) == -1) {
        return -1;
    }

    if (page_count == UINT32_MAX) {
        errno = EOVERFLOW;
        return -1;
    }

    off_t new_size =
        ((off_t)page_count + 1) * PAGE_SIZE;

    if (ftruncate(dm->fd, new_size) == -1) {
        return -1;
    }

    *page_id = page_count;

    return 0;
}

/*
 * OSにファイルの永続化を要求する。
 */
int disk_sync(DiskManager *dm)
{
    return fsync(dm->fd);
}