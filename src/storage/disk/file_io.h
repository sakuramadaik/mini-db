#pragma once
#include "storage/disk_manager.h"

// File operations only. The database layer orders cache flush and header sync.
int file_open_db(DiskManager *disk, const char *path);
int file_sync_db(DiskManager *disk);
int file_close_db(DiskManager *disk);
int file_truncate_pages(DiskManager *disk, PageId count);
