#pragma once
#include "storage/page_manager.h"

int page_allocate(DiskManager *disk, uint16_t type, PageId owner, Page *out);
int page_release(DiskManager *disk, PageId id);
