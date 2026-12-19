#pragma once
#include "storage/database.h"
#include "storage/page_manager.h"

int page_allocate(Database *db, uint16_t type, PageId owner, Page *out);
int page_release(Database *db, PageId id);
