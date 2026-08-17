#include "command.h"
#include "kv.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum main_line_status {
    MAIN_LINE_OK,
    MAIN_LINE_EOF,
    MAIN_LINE_INVALID,
    MAIN_LINE_NO_MEMORY,
    MAIN_LINE_IO_ERROR,
};

struct main_line {
    char *main_line_data;
    size_t main_line_length;
    size_t main_line_capacity;
};

static enum main_line_status main_line_grow(struct main_line *main_line)
{
    const size_t main_new_capacity =
        main_line->main_line_capacity == 0U
            ? 128U
            : main_line->main_line_capacity * 2U;

    if (main_new_capacity < main_line->main_line_capacity) {
        return MAIN_LINE_NO_MEMORY;
    }

    char *main_new_data = realloc(main_line->main_line_data, main_new_capacity);
    if (main_new_data == NULL) {
        return MAIN_LINE_NO_MEMORY;
    }

    main_line->main_line_data = main_new_data;
    main_line->main_line_capacity = main_new_capacity;
    return MAIN_LINE_OK;
}

static enum main_line_status main_line_read(
    FILE *main_input,
    struct main_line *main_line
)
{
    bool main_invalid = false;
    int main_character;

    main_line->main_line_length = 0U;
    while ((main_character = fgetc(main_input)) != EOF) {
        if (main_character == '\n') {
            break;
        }
        if (main_character == '\0') {
            main_invalid = true;
            continue;
        }
        if (main_invalid) {
            continue;
        }

        if (main_line->main_line_length + 1U >= main_line->main_line_capacity) {
            const enum main_line_status main_status = main_line_grow(main_line);
            if (main_status != MAIN_LINE_OK) {
                return main_status;
            }
        }

        main_line->main_line_data[main_line->main_line_length] = (char)main_character;
        ++main_line->main_line_length;
    }

    if (ferror(main_input)) {
        return MAIN_LINE_IO_ERROR;
    }
    if (main_invalid) {
        return MAIN_LINE_INVALID;
    }
    if (main_character == EOF && main_line->main_line_length == 0U) {
        return MAIN_LINE_EOF;
    }
    if (main_line->main_line_length + 1U >= main_line->main_line_capacity) {
        const enum main_line_status main_status = main_line_grow(main_line);
        if (main_status != MAIN_LINE_OK) {
            return main_status;
        }
    }

    main_line->main_line_data[main_line->main_line_length] = '\0';
    return MAIN_LINE_OK;
}

static char *main_token_copy(const char *main_token)
{
    const size_t main_length = strlen(main_token) + 1U;
    char *main_copy = malloc(main_length);

    if (main_copy != NULL) {
        memcpy(main_copy, main_token, main_length);
    }
    return main_copy;
}

static void main_print_response(const char *main_response)
{
    puts(main_response);
    fflush(stdout);
}

static void main_print_store_status(enum kv_status main_status)
{
    switch (main_status) {
    case KV_STATUS_OK:
        main_print_response("OK");
        break;
    case KV_STATUS_NOT_FOUND:
        main_print_response("NOT FOUND");
        break;
    case KV_STATUS_EXISTS:
        main_print_response("ERROR key exists");
        break;
    case KV_STATUS_FULL:
        main_print_response("ERROR store full");
        break;
    case KV_STATUS_INVALID:
        main_print_response("ERROR invalid input");
        break;
    }
}

static bool main_execute(
    struct kv_store *main_store,
    const struct command *main_command
)
{
    switch (main_command->command_kind) {
    case COMMAND_EXIT:
        main_print_response("BYE");
        return false;
    case COMMAND_GET: {
        const char *main_value = NULL;
        const enum kv_status main_status =
            kv_store_get(main_store, main_command->command_key, &main_value);
        if (main_status == KV_STATUS_OK) {
            printf("VALUE %s\n", main_value);
            fflush(stdout);
        } else {
            main_print_store_status(main_status);
        }
        return true;
    }
    case COMMAND_DELETE: {
        const enum kv_status main_status =
            kv_store_delete(main_store, main_command->command_key);
        main_print_store_status(main_status);
        return true;
    }
    case COMMAND_SET: {
        char *main_key = main_token_copy(main_command->command_key);
        char *main_value = main_token_copy(main_command->command_value);
        if (main_key == NULL || main_value == NULL) {
            free(main_key);
            free(main_value);
            main_print_response("ERROR out of memory");
            return true;
        }

        const enum kv_status main_status =
            kv_store_set(main_store, main_key, main_value);
        if (main_status != KV_STATUS_OK) {
            free(main_key);
            free(main_value);
        }
        main_print_store_status(main_status);
        return true;
    }
    }

    main_print_response("ERROR invalid command");
    return true;
}

static void main_print_parse_error(enum command_status main_status)
{
    if (main_status == COMMAND_STATUS_UNKNOWN) {
        main_print_response("ERROR unknown command");
        return;
    }
    main_print_response("ERROR wrong number of arguments");
}

int main(void)
{
    struct kv_store *main_store = kv_store_create();
    struct main_line main_line = {0};
    int main_result = EXIT_SUCCESS;
    bool main_running = true;

    if (main_store == NULL) {
        fputs("kv: out of memory\n", stderr);
        return EXIT_FAILURE;
    }

    while (main_running) {
        const enum main_line_status main_line_status = main_line_read(stdin, &main_line);
        if (main_line_status == MAIN_LINE_EOF) {
            break;
        }
        if (main_line_status == MAIN_LINE_INVALID) {
            main_print_response("ERROR invalid input");
            continue;
        }
        if (main_line_status == MAIN_LINE_NO_MEMORY) {
            fputs("kv: out of memory\n", stderr);
            main_result = EXIT_FAILURE;
            break;
        }
        if (main_line_status == MAIN_LINE_IO_ERROR) {
            fputs("kv: failed to read input\n", stderr);
            main_result = EXIT_FAILURE;
            break;
        }

        struct command main_command;
        const enum command_status main_command_status =
            command_parse(main_line.main_line_data, &main_command);
        if (main_command_status == COMMAND_STATUS_EMPTY) {
            continue;
        }
        if (main_command_status != COMMAND_STATUS_OK) {
            main_print_parse_error(main_command_status);
            continue;
        }

        main_running = main_execute(main_store, &main_command);
    }

    free(main_line.main_line_data);
    kv_store_destroy(main_store);
    return main_result;
}
