#include "storage/free_space_manager.h"
#include <stdlib.h>
#include <string.h>

#define BUCKET_WIDTH 128
#define BUCKET_COUNT (PAYLOAD / BUCKET_WIDTH + 1)

typedef struct SpaceMap {
    uint32_t owner;
    PageId heads[BUCKET_COUNT];
    struct SpaceMap *next;
} SpaceMap;

typedef struct SpaceEntry {
    SpaceMap *map;
    PageId prev, next;
    uint16_t available;
} SpaceEntry;

static SpaceMap *lookup(const FreeSpaceManager *fsm, uint32_t owner)
{
    for (SpaceMap *m = fsm->tables; m; m = m->next)
        if (m->owner == owner)
            return m;
    return NULL;
}

bool fsm_ready(const FreeSpaceManager *fsm, uint32_t owner)
{
    return lookup(fsm, owner) != NULL;
}

int fsm_init_table(FreeSpaceManager *fsm, uint32_t owner)
{
    if (lookup(fsm, owner))
        return -1;
    SpaceMap *m = calloc(1, sizeof *m);
    if (!m)
        return -1;
    m->owner = owner;
    m->next = fsm->tables;
    fsm->tables = m;
    return 0;
}

void fsm_remove(FreeSpaceManager *fsm, PageId id)
{
    if (id >= fsm->capacity)
        return;
    SpaceEntry *e = &fsm->entries[id];
    if (!e->map)
        return;
    if (e->prev)
        fsm->entries[e->prev].next = e->next;
    else
        e->map->heads[e->available / BUCKET_WIDTH] = e->next;
    if (e->next)
        fsm->entries[e->next].prev = e->prev;
    *e = (SpaceEntry){0};
}

void fsm_invalidate(FreeSpaceManager *fsm, uint32_t owner)
{
    SpaceMap **link = &fsm->tables;
    while (*link && (*link)->owner != owner)
        link = &(*link)->next;
    SpaceMap *m = *link;
    if (!m)
        return;
    for (size_t i = 0; i < BUCKET_COUNT; i++)
        while (m->heads[i])
            fsm_remove(fsm, m->heads[i]);
    *link = m->next;
    free(m);
}

void fsm_destroy(FreeSpaceManager *fsm)
{
    while (fsm->tables)
        fsm_invalidate(fsm, fsm->tables->owner);
    free(fsm->entries);
    *fsm = (FreeSpaceManager){0};
}

int fsm_update(FreeSpaceManager *fsm, const Page *page)
{
    PageId id = page->h.id;
    SpaceMap *m = lookup(fsm, page->h.owner);
    int available = page_insert_capacity(page);
    if (!m || !id || available < 0)
        return -1;
    fsm_remove(fsm, id);
    if (!available)
        return 0;
    if (id >= fsm->capacity) {
        size_t n = fsm->capacity ? fsm->capacity : 64;
        while (n <= id) {
            if (n > SIZE_MAX / sizeof(SpaceEntry) / 2)
                return -1;
            n *= 2;
        }
        SpaceEntry *entries = realloc(fsm->entries, n * sizeof *entries);
        if (!entries)
            return -1;
        memset(entries + fsm->capacity, 0, (n - fsm->capacity) * sizeof *entries);
        fsm->capacity = n;
        fsm->entries = entries;
    }
    PageId *head = &m->heads[available / BUCKET_WIDTH];
    if (*head)
        fsm->entries[*head].prev = id;
    fsm->entries[id] = (SpaceEntry){m, 0, *head, available};
    *head = id;
    return 0;
}

PageId fsm_find(const FreeSpaceManager *fsm, uint32_t owner, uint16_t required)
{
    SpaceMap *m = lookup(fsm, owner);
    if (!m || !required)
        return 0;
    // Check exact capacities within the first bucket without loading pages.
    for (size_t i = required / BUCKET_WIDTH; i < BUCKET_COUNT; i++)
        for (PageId id = m->heads[i]; id; id = fsm->entries[id].next)
            if (fsm->entries[id].available >= required)
                return id;
    return 0;
}
