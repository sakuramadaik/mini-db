#pragma once
#include "storage/buffer_manager.h"
#include "storage/free_space_manager.h"

// Open databases own their runtime state. Do not copy a live handle.
typedef struct {
    DiskManager disk;
    BufferManager buffer;
    FreeSpaceManager fsm;
} Database;
