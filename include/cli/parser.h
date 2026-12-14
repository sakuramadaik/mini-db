#ifndef PARSER_H
#define PARSER_H

#include "cli/command.h"

int parser_parse(const char *input, Command *command);

#endif