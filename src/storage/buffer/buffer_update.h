#pragma once
#include "storage/buffer_manager.h"

// Internal edits must preserve the page ID and must not call back into storage.
typedef int (*PageEdit)(Page *page, const void *arg);
int buffer_update(BufferManager *buffer, PageId id, PageEdit edit, const void *arg);

// Rollback only. Keep earlier committed dirty frames.
int buffer_discard_transaction(BufferManager *buffer);
