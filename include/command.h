#ifndef COMMAND_H
#define COMMAND_H

typedef enum {
    CMD_UNKNOWN,
    CMD_HELP,
    CMD_EXIT,
    CMD_SELECT,
    CMD_INSERT,
    CMD_UPDATE,
    CMD_DELETE,
    CMD_COMMIT,
    CMD_ROLLBACK,
    CMD_DBW,
    CMD_CHECKPOINT,
    CMD_SHOW
} CommandType;

typedef struct {
    CommandType type;
} Command;

#endif