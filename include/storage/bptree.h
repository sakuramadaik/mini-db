#pragma once
#include "storage/catalog_manager.h"

typedef int (*RangeVisit)(uint32_t, RecordId, void *);
int index_find(DiskManager *, const TableInfo *, uint32_t, RecordId *);
int index_insert(DiskManager *, TableInfo *, uint32_t, RecordId);
int index_remove(DiskManager *, TableInfo *, uint32_t);
int index_relocate(DiskManager *, TableInfo *, uint32_t, RecordId);
int index_range(DiskManager *, const TableInfo *, uint32_t, uint32_t, RangeVisit, void *);
