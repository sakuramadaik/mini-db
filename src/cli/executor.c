#include <stdio.h>

#include "cli/executor.h"

ExecuteResult executor_execute(const Command *command)
{
    switch (command->type) {

        case CMD_HELP:
            printf("Available commands:\n");
            printf("  help : Show command list\n");
            printf("  exit : Exit database\n");
            return EXEC_OK;

        case CMD_EXIT:
            printf("Bye.\n");
            return EXEC_EXIT;

        default:
            return EXEC_ERROR;
    }
}