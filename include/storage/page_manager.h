#pragma once
#include "storage/disk_manager.h"
#include <stdbool.h>

typedef uint16_t SlotId;
typedef struct {
    PageId page_id;
    SlotId slot_id;
} RecordId;
enum PageType { FREE_PAGE = 1, CATALOG_PAGE, HEAP_PAGE, LEAF_PAGE, BRANCH_PAGE };
typedef struct {
    PageId id, owner, prev, next;
    uint16_t type, count, lower, upper;
    LSN page_lsn;
    uint32_t checksum, reserved;
} PageHeader;
#define PAGE_HEADER_SIZE sizeof(PageHeader)
#define PAYLOAD (PAGE_SIZE - PAGE_HEADER_SIZE)
#define SLOT_BYTES 4
#define MAX_TUPLE_SIZE (PAYLOAD - SLOT_BYTES)
typedef struct {
    PageHeader h;
    uint8_t data[PAYLOAD];
} Page;
_Static_assert(sizeof(Page) == PAGE_SIZE && PAGE_HEADER_SIZE == 40, "page format");
typedef struct {
    uint16_t size;
    uint8_t bytes[PAYLOAD];
} Tuple;
void page_init(Page *, PageId);
PageId page_get_id(const Page *);
uint32_t page_get_record_count(const Page *);
int page_add(Page *, const Tuple *, SlotId *);
int page_get(const Page *, SlotId, Tuple *);
int page_replace(Page *, SlotId, const Tuple *);
int page_delete(Page *, SlotId);

// Bytes available to one additional tuple, including the cost of a new slot.
int page_insert_capacity(const Page *page);
// Advance cursor past the next live slot. 0 = row, 1 = end, -1 = invalid.
int page_next(const Page *page, SlotId *cursor, Tuple *row);
