#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "cli/command.h"

typedef enum {
    EXEC_ERROR = -1,
    EXEC_OK = 0,
    EXEC_EXIT = 1
} ExecuteResult;

ExecuteResult executor_execute(const Command *command);

#endif