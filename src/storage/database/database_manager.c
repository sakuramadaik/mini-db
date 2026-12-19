#include "storage/database_manager.h"
#include "../disk/file_io.h"

int database_open(Database *db, const char *path)
{
    *db = (Database){.disk.fd = -1};
    if (!path || file_open_db(&db->disk, path))
        return -1;
    db->buffer.disk = &db->disk;
    return 0;
}

int database_create_table(Database *db, const char *name, const Schema *schema, Table *out)
{
    if (!db->buffer.disk || !out)
        return RECORD_ERROR;
    return catalog_create(db, name, schema, out);
}

int database_open_table(Database *db, const char *name, Table *out)
{
    if (!db->buffer.disk || !out)
        return RECORD_ERROR;
    return catalog_open(db, name, out);
}

int database_sync(Database *db)
{
    if (!db->buffer.disk || buffer_flush(&db->buffer))
        return -1;
    return file_sync_db(&db->disk);
}

int database_close(Database *db)
{
    if (!db->buffer.disk)
        return -1;
    int status = database_sync(db);
    fsm_destroy(&db->fsm);
    db->buffer.disk = NULL;
    return file_close_db(&db->disk) ? -1 : status;
}
