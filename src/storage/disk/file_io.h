#pragma once
#include "storage/page_manager.h"

// Refresh the cached checksum when writing back a mutable frame.
int file_write_frame(DiskManager *disk, Page *page);

// File operations only. The database layer orders cache flush and header sync.
int file_open_db(DiskManager *dm, const char *path, bool *created);
int file_sync_db(DiskManager *disk);
int file_close_db(DiskManager *disk);
int file_truncate_pages(DiskManager *disk, PageId count);
int disk_write_page(DiskManager *dm, PageId page_id, const void *buffer);
int disk_allocate_page(DiskManager *dm, const Page *page);
int file_recover_size(DiskManager *disk, PageId count, PageId high_water);
