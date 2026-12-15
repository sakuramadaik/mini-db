#ifndef PAGE_MANAGER_H
#define PAGE_MANAGER_H

#include <stdint.h>

#include "storage/disk_manager.h"

#define PAGE_HEADER_SIZE 8
#define SLOT_SIZE 9

#define MAX_SLOTS \
    ((PAGE_SIZE - PAGE_HEADER_SIZE) / SLOT_SIZE)

typedef struct {
    uint32_t id;
    uint32_t code;
} Record;

typedef struct {
    uint8_t data[PAGE_SIZE];
} Page;

typedef uint16_t SlotId;

void page_init(Page *page, PageId page_id);

PageId page_get_id(const Page *page);

uint32_t page_get_record_count(const Page *page);

int page_insert(
    Page *page,
    const Record *record,
    SlotId *slot_id
);

int page_read(
    const Page *page,
    SlotId slot_id,
    Record *record
);

int page_update(
    Page *page,
    SlotId slot_id,
    const Record *record
);

int page_delete(
    Page *page,
    SlotId slot_id
);

#endif