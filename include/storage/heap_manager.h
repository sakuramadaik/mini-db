#pragma once
#include "storage/catalog_manager.h"

int heap_insert(DiskManager *, TableInfo *, const Tuple *, RecordId *);
int heap_read(DiskManager *, const TableInfo *, RecordId, Tuple *);
int heap_replace(DiskManager *, const TableInfo *, RecordId, const Tuple *);
int heap_delete(DiskManager *, TableInfo *, RecordId);
