#include "storage/database_manager.h"
#include "../disk/file_io.h"

int database_open(Database *db, const char *path)
{
    *db = (Database){.disk.fd = -1};
    if (!path || file_open_db(&db->disk, path))
        return -1;
    db->buffer.disk = &db->disk;
    db->buffer.transaction = &db->transaction;
    return 0;
}

int database_create_table(Database *db, const char *name, const Schema *schema, Table *out)
{
    if (!db->buffer.disk || db->transaction.state == TX_FAILED || !out)
        return RECORD_ERROR;
    int rc = catalog_create(db, name, schema, out);
    return transaction_write_result(&db->transaction, rc);
}

int database_open_table(Database *db, const char *name, Table *out)
{
    if (!db->buffer.disk || db->transaction.state == TX_FAILED || !out)
        return RECORD_ERROR;
    return catalog_open(db, name, out);
}

int database_sync(Database *db)
{
    if (!db->buffer.disk || db->transaction.state == TX_FAILED)
        return -1;
    int rc = buffer_flush(&db->buffer) ? -1 : file_sync_db(&db->disk);
    return transaction_write_result(&db->transaction, rc);
}

int database_close(Database *db)
{
    if (!db->buffer.disk)
        return -1;
    int status = 0;
    if (db->transaction.state != TX_IDLE) {
        if (transaction_rollback(db))
            return -1;
    } else {
        status = database_sync(db);
    }
    fsm_destroy(&db->fsm);
    db->buffer.disk = NULL;
    db->buffer.transaction = NULL;
    return file_close_db(&db->disk) ? -1 : status;
}
