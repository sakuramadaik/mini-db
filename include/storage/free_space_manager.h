#pragma once
#include <stddef.h>
#include "storage/page_manager.h"

// Per database, page IDs are unique across tables.
typedef struct FreeSpaceManager {
    struct SpaceEntry *entries;
    size_t capacity;
    struct SpaceMap *tables;
} FreeSpaceManager;

void fsm_destroy(FreeSpaceManager *fsm);
bool fsm_ready(const FreeSpaceManager *fsm, uint32_t owner);
void fsm_invalidate(FreeSpaceManager *fsm, uint32_t owner);
int fsm_init_table(FreeSpaceManager *fsm, uint32_t owner);
PageId fsm_find(const FreeSpaceManager *fsm, uint32_t owner, uint16_t required);
int fsm_update(FreeSpaceManager *fsm, const Page *page);
void fsm_remove(FreeSpaceManager *fsm, PageId id);
