#include <stdio.h>
#include <string.h>

#include "cli/cli.h"
#include "cli/parser.h"
#include "cli/executor.h"

#define INPUT_SIZE 1024

void cli_run(void)
{
    char input[INPUT_SIZE];
    Command command;

    while (1) {

        printf("db> ");
        fflush(stdout);

        /* ユーザー入力 */
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }

        /* 長すぎる入力の処理 */
        if (strchr(input, '\n') == NULL && !feof(stdin)) {
            int ch;

            while ((ch = getchar()) != '\n' && ch != EOF) {
            }

            printf("Error: input too long.\n");
            continue;
        }

        /* 改行文字の除去 */
        input[strcspn(input, "\r\n")] = '\0';

        /* 空入力 */
        if (input[0] == '\0') {
            continue;
        }

        /* コマンド解析 */
        if (parser_parse(input, &command) != 0) {
            printf("Error: invalid command.\n");
            continue;
        }

        /* コマンド実行 */
        ExecuteResult result = executor_execute(&command);

        /* 終了要求 */
        if (result == EXEC_EXIT) {
            break;
        }

        if (result == EXEC_ERROR) {
            printf("Error: command execution failed.\n");
        }
    }
}