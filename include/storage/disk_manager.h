#ifndef DISK_MANAGER_H
#define DISK_MANAGER_H

#include <stdint.h>

#define PAGE_SIZE 4096
#define DB_VERSION 2
#define DATABASE_ID_SIZE 16

typedef uint64_t LSN;

typedef uint32_t PageId;

typedef struct {
    int fd;
    uint8_t database_id[DATABASE_ID_SIZE];
    LSN metadata_lsn;
    PageId catalog, free_head, page_count, next_table;
} DiskManager;

int disk_read_page(DiskManager *dm, PageId page_id, void *buffer);

int disk_write_page(DiskManager *dm, PageId page_id, const void *buffer);

int disk_get_page_count(DiskManager *dm, uint32_t *page_count);

int disk_allocate_page(DiskManager *dm, PageId *page_id);

#endif
