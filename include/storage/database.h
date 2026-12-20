#pragma once
#include "storage/buffer_manager.h"
#include "storage/free_space_manager.h"

// Open databases own their runtime state. Do not copy a live handle.
typedef struct Database {
    DiskManager disk;
    LogManager log;
    BufferManager buffer;
    FreeSpaceManager fsm;
    TransactionManager transaction;
    uint64_t rollback_generation;
} Database;
