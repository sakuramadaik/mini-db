#ifndef RECORD_MANAGER_H
#define RECORD_MANAGER_H

#include "storage/disk_manager.h"
#include "storage/page_manager.h"

#define RECORD_OK          0
#define RECORD_ERROR      -1
#define RECORD_NOT_FOUND   1
#define RECORD_DUPLICATE   2

typedef struct {
    PageId page_id;
    SlotId slot_id;
} RecordId;

typedef struct {
    DiskManager *disk;
} RecordManager;

void record_manager_init(
    RecordManager *rm,
    DiskManager *disk
);

int record_insert(
    RecordManager *rm,
    const Record *record,
    RecordId *rid
);

int record_find(
    RecordManager *rm,
    uint32_t id,
    RecordId *rid
);

int record_read(
    RecordManager *rm,
    RecordId rid,
    Record *record
);

int record_update(
    RecordManager *rm,
    uint32_t id,
    uint32_t new_code
);

int record_delete(
    RecordManager *rm,
    uint32_t id
);

#endif