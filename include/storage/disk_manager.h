#ifndef DISK_MANAGER_H
#define DISK_MANAGER_H

#include <stdint.h>

#define PAGE_SIZE 4096

typedef uint32_t PageId;

typedef struct {
    int fd;
    struct BufferManager *pool;
    struct FreeSpaceManager *fsm;
    int owns_runtime;
    PageId catalog, free_head, page_count, next_table;
} DiskManager;

int disk_open(DiskManager *dm, const char *path);

int disk_close(DiskManager *dm);

int disk_read_page(DiskManager *dm, PageId page_id, void *buffer);

int disk_write_page(DiskManager *dm, PageId page_id, const void *buffer);

int disk_get_page_count(DiskManager *dm, uint32_t *page_count);

int disk_allocate_page(DiskManager *dm, PageId *page_id);

int disk_sync(DiskManager *dm);

#endif
