#pragma once
#include "storage/disk_manager.h"
#include <stdbool.h>

typedef uint16_t SlotId;
typedef struct {
    PageId page_id;
    SlotId slot_id;
} RecordId;
typedef struct {
    uint32_t id, code;
} Record;
enum PageType { FREE_PAGE = 1, CATALOG_PAGE, HEAP_PAGE, LEAF_PAGE, BRANCH_PAGE };
typedef struct {
    PageId id, owner, prev, next;
    uint16_t type, count, lower, upper;
} PageHeader;
#define PAGE_HEADER_SIZE sizeof(PageHeader)
#define PAYLOAD (PAGE_SIZE - PAGE_HEADER_SIZE)
typedef struct {
    PageHeader h;
    uint8_t data[PAYLOAD];
} Page;
_Static_assert(sizeof(Page) == PAGE_SIZE && PAGE_HEADER_SIZE == 24, "page format");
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
int page_insert(Page *, const Record *, SlotId *);
int page_read(const Page *, SlotId, Record *);
int page_update(Page *, SlotId, const Record *);
