#include <stdio.h>
#include <strings.h>

#include "cli/parser.h"

int parser_parse(const char *input, Command *command)
{
    char token[32];
    char extra;

    command->type = CMD_UNKNOWN;

    /* コマンド名を取得 */
    if (sscanf(input, "%31s %c", token, &extra) != 1) {
        return -1;
    }

    if (strcasecmp(token, "help") == 0) {
        command->type = CMD_HELP;

    } else if (strcasecmp(token, "exit") == 0) {
        command->type = CMD_EXIT;

    } else {
        return -1;
    }

    return 0;
}