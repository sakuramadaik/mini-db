#include "storage/database_manager.h"
#include "../disk/file_io.h"
#include "storage/checkpoint_manager.h"
#include "../recovery/recovery_manager.h"

int database_open(Database *db, const char *path)
{
    *db = (Database){.disk.fd = -1};
    bool created;
    if (!path || file_open_db(&db->disk, path, &created))
        return -1;
    int rc = (created ? log_create : log_open)(&db->log, path, db->disk.database_id);
    db->buffer.disk = &db->disk;
    db->buffer.log = &db->log;
    db->buffer.transaction = &db->transaction;
    if (rc || (!created && recovery_run(db))) {
        if (!rc)
            log_abandon(&db->log);
        file_close_db(&db->disk);
        db->buffer = (BufferManager){0};
        return -1;
    }
    db->transaction.transaction_id = db->log.history.last_tx_id;
    return 0;
}

int database_create_table(Database *db, const char *name, const Schema *schema, Table *out)
{
    return catalog_create(db, name, schema, out);
}

int database_open_table(Database *db, const char *name, Table *out)
{
    if (!db->buffer.disk || !transaction_readable(&db->transaction) || !out)
        return RECORD_ERROR;
    return catalog_open(db, name, out);
}

int database_sync(Database *db)
{
    if (!db->buffer.disk || !transaction_readable(&db->transaction))
        return -1;
    int rc = log_flush(&db->log) || buffer_flush(&db->buffer) || file_sync_db(&db->disk) ? -1 : 0;
    return transaction_write_result(&db->transaction, rc);
}

int database_close(Database *db)
{
    if (!db->buffer.disk || buffer_has_pins(&db->buffer))
        return -1;
    int status = 0;
    if (db->transaction.state == TX_COMMITTING) {
        status = -1;
    } else if (db->transaction.state != TX_IDLE) {
        if (transaction_rollback(db))
            return -1;
    }
    if (!status)
        status = checkpoint_execute(db);
    if (!status && log_close(&db->log))
        status = -1;
    if (db->log.buffer)
        log_abandon(&db->log);
    fsm_destroy(&db->fsm);
    db->buffer.disk = NULL;
    db->buffer.log = NULL;
    db->buffer.transaction = NULL;
    return file_close_db(&db->disk) ? -1 : status;
}
