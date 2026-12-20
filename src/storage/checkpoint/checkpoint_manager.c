#include "storage/checkpoint_manager.h"
#include "storage/database_manager.h"

int checkpoint_execute(Database *db)
{
    if (!db || !db->buffer.disk || db->transaction.state != TX_IDLE ||
        buffer_has_pins(&db->buffer))
        return -1;

    // database_sync orders WAL, dirty frames, header and DB fsync.
    if (database_sync(db))
        return -1;
    LSN marker;
    if (log_append(&db->log, LOG_CHECKPOINT, 0, NULL, 0, &marker))
        return -1;
    return log_flush_until(&db->log, marker);
}
