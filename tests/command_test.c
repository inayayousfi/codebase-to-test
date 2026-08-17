#include "command.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COMMAND_TEST_CHECK(command_test_expression) \
    command_test_check((command_test_expression), #command_test_expression, __LINE__)

struct command_test_case {
    const char *command_test_input;
    enum command_status command_test_status;
    enum command_kind command_test_kind;
    const char *command_test_key;
    const char *command_test_value;
};

static unsigned int command_test_failures;

static void command_test_check(
    bool command_test_condition,
    const char *command_test_expression,
    int command_test_line
)
{
    if (command_test_condition) {
        return;
    }

    fprintf(stderr, "command_test.c:%d: %s\n", command_test_line, command_test_expression);
    ++command_test_failures;
}

static char *command_test_copy(const char *command_test_source)
{
    const size_t command_test_length = strlen(command_test_source) + 1U;
    char *command_test_result = malloc(command_test_length);

    if (command_test_result != NULL) {
        memcpy(command_test_result, command_test_source, command_test_length);
    }
    return command_test_result;
}

static bool command_test_optional_equal(
    const char *command_test_left,
    const char *command_test_right
)
{
    if (command_test_left == NULL || command_test_right == NULL) {
        return command_test_left == command_test_right;
    }
    return strcmp(command_test_left, command_test_right) == 0;
}

static void command_test_run_case(const struct command_test_case *command_test_case)
{
    char *command_test_input = command_test_copy(command_test_case->command_test_input);
    struct command command_test_command;

    if (command_test_input == NULL) {
        fputs("command_test.c: allocation failed\n", stderr);
        exit(EXIT_FAILURE);
    }

    const enum command_status command_test_status =
        command_parse(command_test_input, &command_test_command);
    COMMAND_TEST_CHECK(command_test_status == command_test_case->command_test_status);
    if (command_test_status == COMMAND_STATUS_OK) {
        COMMAND_TEST_CHECK(command_test_command.command_kind == command_test_case->command_test_kind);
        COMMAND_TEST_CHECK(
            command_test_optional_equal(
                command_test_command.command_key,
                command_test_case->command_test_key
            )
        );
        COMMAND_TEST_CHECK(
            command_test_optional_equal(
                command_test_command.command_value,
                command_test_case->command_test_value
            )
        );
    }

    free(command_test_input);
}

static void command_test_parse_cases(void)
{
    static const struct command_test_case command_test_cases[] = {
        {"SET alpha one", COMMAND_STATUS_OK, COMMAND_SET, "alpha", "one"},
        {"get alpha", COMMAND_STATUS_OK, COMMAND_GET, "alpha", NULL},
        {"DeLeTe alpha", COMMAND_STATUS_OK, COMMAND_DELETE, "alpha", NULL},
        {"exit", COMMAND_STATUS_OK, COMMAND_EXIT, NULL, NULL},
        {"  \t\r", COMMAND_STATUS_EMPTY, COMMAND_EXIT, NULL, NULL},
        {"UNKNOWN", COMMAND_STATUS_UNKNOWN, COMMAND_EXIT, NULL, NULL},
        {"SET alpha", COMMAND_STATUS_ARITY, COMMAND_EXIT, NULL, NULL},
        {"SET alpha one extra", COMMAND_STATUS_ARITY, COMMAND_EXIT, NULL, NULL},
        {"GET", COMMAND_STATUS_ARITY, COMMAND_EXIT, NULL, NULL},
        {"GET alpha extra", COMMAND_STATUS_ARITY, COMMAND_EXIT, NULL, NULL},
        {"DELETE", COMMAND_STATUS_ARITY, COMMAND_EXIT, NULL, NULL},
        {"EXIT now", COMMAND_STATUS_ARITY, COMMAND_EXIT, NULL, NULL},
    };

    for (
        size_t command_test_index = 0U;
        command_test_index < sizeof(command_test_cases) / sizeof(command_test_cases[0]);
        ++command_test_index
    ) {
        command_test_run_case(&command_test_cases[command_test_index]);
    }
}

int main(void)
{
    command_test_parse_cases();
    if (command_test_failures != 0U) {
        fprintf(stderr, "%u command test failure(s)\n", command_test_failures);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
