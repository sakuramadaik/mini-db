#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include "file_io.h"
#include "storage/crc32c.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

// Pages and payloads use fixed-width, little-endian fields throughout.
#if !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error "mini-db v2 requires a little-endian host"
#endif
#define DB_MAGIC 0x3142444d
typedef struct {
    uint32_t magic, version, size, count, catalog, free_head, next_table;
    uint32_t reserved0, checksum, reserved1;
    LSN metadata_lsn;
    uint8_t database_id[DATABASE_ID_SIZE];
    uint8_t reserved[PAGE_SIZE - 64];
} FileHeader;
_Static_assert(sizeof(FileHeader) == PAGE_SIZE && offsetof(FileHeader, metadata_lsn) == 40 &&
               offsetof(FileHeader, database_id) == 48, "v2 file format");
_Static_assert(offsetof(PageHeader, page_lsn) == 24 && offsetof(Page, data) == 40,
               "v2 page format");
#define CRC_OFFSET 32
_Static_assert(offsetof(FileHeader, checksum) == CRC_OFFSET &&
               offsetof(PageHeader, checksum) == CRC_OFFSET, "shared checksum offset");

static int generate_id(uint8_t *id)
{
    size_t done = 0;
    while (done < DATABASE_ID_SIZE) {
        ssize_t n = getrandom(id + done, DATABASE_ID_SIZE - done, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        done += (size_t)n;
    }
    return 0;
}

/*
 * データファイルを開く。
 * 存在しない場合は新規作成する。
 */
int file_open_db(DiskManager *dm, const char *path, bool *created)
{
    int saved_errno;
    dm->fd = open(path, O_RDWR | O_CREAT, 0644);

    if (dm->fd == -1) {
        return -1;
    }

    struct stat st;
    if (fstat(dm->fd, &st))
        goto fail;
    *created = st.st_size == 0;
    if (*created) {
        dm->catalog = dm->free_head = 0;
        dm->next_table = 1;
        dm->metadata_lsn = 0;
        if (generate_id(dm->database_id))
            goto fail;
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
            !memcmp(h.database_id, (uint8_t[DATABASE_ID_SIZE]){0}, DATABASE_ID_SIZE)) {
            errno = EINVAL;
            goto fail;
        }
        dm->page_count = h.count;
        dm->catalog = h.catalog;
        dm->free_head = h.free_head;
        dm->next_table = h.next_table;
        dm->metadata_lsn = h.metadata_lsn;
        memcpy(dm->database_id, h.database_id, DATABASE_ID_SIZE);
    }
    return 0;
fail:
    saved_errno = errno;
    close(dm->fd);
    errno = saved_errno;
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

    uint8_t *bytes = buffer;
    uint32_t first, version, stored;
    memcpy(&first, bytes, sizeof first);
    memcpy(&version, bytes + 4, sizeof version);
    if (!page_id && first == DB_MAGIC && version == 1) {
        errno = ENOTSUP;
        return -1;
    }
    memcpy(&stored, bytes + CRC_OFFSET, sizeof stored);
    memset(bytes + CRC_OFFSET, 0, sizeof stored);
    uint32_t actual = crc32c(bytes, PAGE_SIZE);
    memcpy(bytes + CRC_OFFSET, &stored, sizeof stored);
    if (stored != actual || (page_id && first != page_id)) {
        errno = EBADMSG;
        return -1;
    }
    return 0;
}

/*
 * 指定されたページを書き込む。
 */
static int write_image(DiskManager *dm, PageId page_id, uint8_t *buffer)
{
    uint32_t first;
    memcpy(&first, buffer, sizeof first);
    if (first != (page_id ? page_id : DB_MAGIC)) {
        errno = EINVAL;
        return -1;
    }
    memset(buffer + CRC_OFFSET, 0, sizeof(uint32_t));
    uint32_t checksum = crc32c(buffer, PAGE_SIZE);
    memcpy(buffer + CRC_OFFSET, &checksum, sizeof checksum);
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

int disk_write_page(DiskManager *dm, PageId page_id, const void *buffer)
{
    uint8_t image[PAGE_SIZE];
    memcpy(image, buffer, sizeof image);
    return write_image(dm, page_id, image);
}

int file_write_frame(DiskManager *dm, Page *page)
{
    return write_image(dm, page->h.id, (uint8_t *)page);
}

/*
 * ファイル末尾に新規ページを追加する。
 */
int disk_allocate_page(DiskManager *dm, const Page *page)
{
    uint32_t page_count;

    if (disk_get_page_count(dm, &page_count) == -1) {
        return -1;
    }

    if (page_count != page->h.id || page_count == UINT32_MAX) {
        errno = EOVERFLOW;
        return -1;
    }

    off_t new_size = ((off_t)page_count + 1) * PAGE_SIZE;

    if (ftruncate(dm->fd, new_size) == -1) {
        return -1;
    }

    if (disk_write_page(dm, page_count, page)) {
        ftruncate(dm->fd, new_size - PAGE_SIZE);
        return -1;
    }
    dm->page_count = page_count + 1;


    return 0;
}

/*
 * OSにファイルの永続化を要求する。
 */
int file_sync_db(DiskManager *dm)
{
    FileHeader h = {
        .magic = DB_MAGIC, .version = DB_VERSION, .size = PAGE_SIZE,
        .count = dm->page_count, .catalog = dm->catalog, .free_head = dm->free_head,
        .next_table = dm->next_table, .metadata_lsn = dm->metadata_lsn
    };
    memcpy(h.database_id, dm->database_id, DATABASE_ID_SIZE);
    if (write_image(dm, 0, (uint8_t *)&h))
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

// A torn last page prevents disk_get_page_count until recovery repairs the size.
int file_recover_size(DiskManager *disk, PageId count, PageId high_water)
{
    struct stat st;
    off_t size = (off_t)count * PAGE_SIZE;
    if (fstat(disk->fd, &st) || st.st_size > (off_t)high_water * PAGE_SIZE)
        return -1;
    if (size != st.st_size && ftruncate(disk->fd, size))
        return -1;
    disk->page_count = count;
    return 0;
}
