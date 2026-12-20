#pragma once
#include "storage/buffer_manager.h"

// Internal edits must preserve the page ID and must not call back into storage.
typedef int (*PageEdit)(Page *page, const void *arg);
int buffer_update(BufferManager *buffer, PageId id, PageEdit edit, const void *arg);

// Rollback only. Discards dirty frames without writing them back.
int buffer_discard_all(BufferManager *buffer);
