#pragma once
#include "storage/catalog_manager.h"

typedef int (*RangeVisit)(uint32_t, RecordId, void *);
int index_find(Database *, const TableInfo *, uint32_t, RecordId *);
int index_insert(Database *, TableInfo *, uint32_t, RecordId);
int index_remove(Database *, TableInfo *, uint32_t);
int index_relocate(Database *, TableInfo *, uint32_t, RecordId);
int index_range(Database *, const TableInfo *, uint32_t, uint32_t, RangeVisit, void *);
