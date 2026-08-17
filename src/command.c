#include "command.h"

#include <stdbool.h>
#include <stddef.h>

static bool command_is_space(char command_character)
{
    return
        command_character == ' ' || command_character == '\t' ||
        command_character == '\n' || command_character == '\r' ||
        command_character == '\f' || command_character == '\v';
}

static unsigned char command_fold(unsigned char command_character)
{
    if (command_character >= 'A' && command_character <= 'Z') {
        return (unsigned char)(command_character + ('a' - 'A'));
    }
    return command_character;
}

static bool command_equal(const char *command_left, const char *command_right)
{
    while (*command_left != '\0' && *command_right != '\0') {
        if (
            command_fold((unsigned char)*command_left) !=
            command_fold((unsigned char)*command_right)
        ) {
            return false;
        }
        ++command_left;
        ++command_right;
    }

    return *command_left == *command_right;
}

static char *command_next_token(char **command_cursor)
{
    char *command_token;

    while (command_is_space(**command_cursor)) {
        ++*command_cursor;
    }
    if (**command_cursor == '\0') {
        return NULL;
    }

    command_token = *command_cursor;
    while (**command_cursor != '\0' && !command_is_space(**command_cursor)) {
        ++*command_cursor;
    }
    if (**command_cursor != '\0') {
        **command_cursor = '\0';
        ++*command_cursor;
    }

    return command_token;
}

enum command_status command_parse(char *command_line, struct command *command)
{
    char *command_cursor;
    char *command_name;
    char *command_arguments[3] = {NULL, NULL, NULL};

    if (command_line == NULL || command == NULL) {
        return COMMAND_STATUS_UNKNOWN;
    }

    command->command_kind = COMMAND_EXIT;
    command->command_key = NULL;
    command->command_value = NULL;

    command_cursor = command_line;
    command_name = command_next_token(&command_cursor);
    if (command_name == NULL) {
        return COMMAND_STATUS_EMPTY;
    }

    for (size_t command_index = 0U; command_index < 3U; ++command_index) {
        command_arguments[command_index] = command_next_token(&command_cursor);
    }

    if (command_equal(command_name, "SET")) {
        if (
            command_arguments[0] == NULL || command_arguments[1] == NULL ||
            command_arguments[2] != NULL
        ) {
            return COMMAND_STATUS_ARITY;
        }
        command->command_kind = COMMAND_SET;
        command->command_key = command_arguments[0];
        command->command_value = command_arguments[1];
        return COMMAND_STATUS_OK;
    }

    if (command_equal(command_name, "GET")) {
        if (command_arguments[0] == NULL || command_arguments[1] != NULL) {
            return COMMAND_STATUS_ARITY;
        }
        command->command_kind = COMMAND_GET;
        command->command_key = command_arguments[0];
        return COMMAND_STATUS_OK;
    }

    if (command_equal(command_name, "DELETE")) {
        if (command_arguments[0] == NULL || command_arguments[1] != NULL) {
            return COMMAND_STATUS_ARITY;
        }
        command->command_kind = COMMAND_DELETE;
        command->command_key = command_arguments[0];
        return COMMAND_STATUS_OK;
    }

    if (command_equal(command_name, "EXIT")) {
        if (command_arguments[0] != NULL) {
            return COMMAND_STATUS_ARITY;
        }
        command->command_kind = COMMAND_EXIT;
        return COMMAND_STATUS_OK;
    }

    return COMMAND_STATUS_UNKNOWN;
}
