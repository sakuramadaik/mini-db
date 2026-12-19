#include "storage/database_manager.h"
#include "../disk/file_io.h"
#include <stdlib.h>

static int attach(DiskManager *d, const char *path, BufferManager *pool, FreeSpaceManager *fsm)
{
    *d = (DiskManager){.fd = -1};
    if (!path || !pool || !fsm || file_open_db(d, path))
        return -1;
    d->pool = pool;
    d->fsm = fsm;
    return 0;
}

int database_open(Database *db, const char *path)
{
    *db = (Database){0};
    return attach(&db->disk, path, &db->buffer, &db->fsm);
}

int database_create_table(Database *db, const char *name, const Schema *schema, Table *out)
{
    if (!db->disk.pool || !out)
        return RECORD_ERROR;
    return catalog_create(&db->disk, name, schema, out);
}

int database_open_table(Database *db, const char *name, Table *out)
{
    if (!db->disk.pool || !out)
        return RECORD_ERROR;
    return catalog_open(&db->disk, name, out);
}

int disk_sync(DiskManager *d)
{
    if (!d->pool || buffer_flush(d))
        return -1;
    return file_sync_db(d);
}

int database_sync(Database *db)
{
    return disk_sync(&db->disk);
}

int disk_close(DiskManager *d)
{
    if (!d->pool)
        return -1;
    int status = disk_sync(d);
    fsm_destroy(d->fsm);
    if (d->owns_runtime) {
        free(d->fsm);
        free(d->pool);
    }
    d->fsm = NULL;
    d->pool = NULL;
    return file_close_db(d) ? -1 : status;
}

int database_close(Database *db)
{
    return disk_close(&db->disk);
}

// Existing callers with a standalone DiskManager use the same lifecycle.
int disk_open(DiskManager *d, const char *path)
{
    BufferManager *pool = calloc(1, sizeof *pool);
    FreeSpaceManager *fsm = calloc(1, sizeof *fsm);
    if (attach(d, path, pool, fsm)) {
        free(pool);
        free(fsm);
        return -1;
    }
    d->owns_runtime = 1;
    return 0;
}
