#include "kv.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_CAPACITY 4096U
#define WORD_CAPACITY 64U

enum line_status {
    LINE_OK,
    LINE_EOF,
    LINE_INVALID,
    LINE_TOO_LONG,
    LINE_IO_ERROR,
};

static bool is_space(char character)
{
    return
        character == ' ' || character == '\t' || character == '\n' ||
        character == '\r' || character == '\f' || character == '\v';
}

static unsigned char fold(unsigned char character)
{
    if (character >= 'A' && character <= 'Z') {
        return (unsigned char)(character + ('a' - 'A'));
    }
    return character;
}

static bool same_word(const char *left, const char *right)
{
    while (*left != '\0' && *right != '\0') {
        if (fold((unsigned char)*left++) != fold((unsigned char)*right++)) {
            return false;
        }
    }
    return *left == *right;
}

static size_t split(char *line, char *words[WORD_CAPACITY])
{
    size_t count = 0U;
    char *cursor = line;

    while (*cursor != '\0') {
        while (is_space(*cursor)) {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }

        if (count < WORD_CAPACITY) {
            words[count] = cursor;
        }
        ++count;

        while (*cursor != '\0' && !is_space(*cursor)) {
            ++cursor;
        }
        if (*cursor != '\0') {
            *cursor++ = '\0';
        }
    }

    return count;
}

static enum line_status read_line(char line[LINE_CAPACITY])
{
    size_t length = 0U;
    bool invalid = false;
    bool too_long = false;
    int character;

    while ((character = fgetc(stdin)) != '\n' && character != EOF) {
        if (character == '\0') {
            invalid = true;
        } else if (length + 1U < LINE_CAPACITY) {
            line[length++] = (char)character;
        } else {
            too_long = true;
        }
    }
    line[length] = '\0';

    if (ferror(stdin)) {
        return LINE_IO_ERROR;
    }
    if (character == EOF && length == 0U && !invalid && !too_long) {
        return LINE_EOF;
    }
    if (invalid) {
        return LINE_INVALID;
    }
    if (too_long) {
        return LINE_TOO_LONG;
    }
    return LINE_OK;
}

static void print_response(FILE *output, const char *response)
{
    fprintf(output, "%s\n", response);
    fflush(output);
}

static void print_store_status(FILE *output, enum kv_status status)
{
    switch (status) {
    case KV_STATUS_OK:
        print_response(output, "OK");
        break;
    case KV_STATUS_NOT_FOUND:
        print_response(output, "NOT FOUND");
        break;
    case KV_STATUS_EXISTS:
        print_response(output, "ERROR key exists");
        break;
    case KV_STATUS_FULL:
        print_response(output, "ERROR store full");
        break;
    case KV_STATUS_INVALID:
        print_response(output, "ERROR invalid input");
        break;
    case KV_STATUS_NO_MEMORY:
        print_response(output, "ERROR out of memory");
        break;
    }
}

struct command_context {
    struct kv_store *store;
    FILE *output;
};

typedef bool (*command_handler)(
    struct command_context *context,
    size_t count,
    char **arguments
);

struct command_descriptor {
    const char *name;
    size_t minimum_arguments;
    size_t maximum_arguments;
    command_handler handler;
};

static bool handle_exit(struct command_context *context, size_t count, char **arguments)
{
    (void)count;
    (void)arguments;
    print_response(context->output, "BYE");
    return false;
}

static bool handle_get(struct command_context *context, size_t count, char **arguments)
{
    (void)count;
    const char *value = NULL;
    enum kv_status status = kv_store_get(context->store, arguments[0], &value);
    if (status == KV_STATUS_OK) {
        fprintf(context->output, "VALUE %s\n", value);
        fflush(context->output);
    } else {
        print_store_status(context->output, status);
    }
    return true;
}

static bool handle_delete(struct command_context *context, size_t count, char **arguments)
{
    (void)count;
    print_store_status(context->output, kv_store_delete(context->store, arguments[0]));
    return true;
}

static bool handle_set(struct command_context *context, size_t count, char **arguments)
{
    (void)count;
    print_store_status(
        context->output,
        kv_store_set(context->store, arguments[0], arguments[1])
    );
    return true;
}

static bool handle_mget(struct command_context *context, size_t count, char **arguments)
{
    for (size_t index = 0U; index < count; ++index) {
        const char *value = NULL;
        enum kv_status status = kv_store_get(context->store, arguments[index], &value);
        if (status == KV_STATUS_OK) {
            fprintf(context->output, "VALUE %s\n", value);
        } else {
            fprintf(context->output, "NOT FOUND\n");
        }
    }
    fprintf(context->output, "END\n");
    fflush(context->output);
    return true;
}

static const struct command_descriptor command_registry[] = {
    {"EXIT", 0U, 0U, handle_exit},
    {"GET", 1U, 1U, handle_get},
    {"DELETE", 1U, 1U, handle_delete},
    {"SET", 2U, 2U, handle_set},
    {"MGET", 1U, WORD_CAPACITY - 1U, handle_mget},
};

static const struct command_descriptor *find_command(const char *name)
{
    for (size_t index = 0U; index < sizeof(command_registry) / sizeof(command_registry[0]); ++index) {
        if (same_word(name, command_registry[index].name)) {
            return &command_registry[index];
        }
    }
    return NULL;
}

static bool execute(struct command_context *context, size_t count, char *words[WORD_CAPACITY])
{
    if (count == 0U) {
        return true;
    }

    const struct command_descriptor *descriptor = find_command(words[0]);
    if (descriptor == NULL) {
        print_response(context->output, "ERROR unknown command");
        return true;
    }

    size_t argument_count = count - 1U;
    if (
        argument_count < descriptor->minimum_arguments ||
        argument_count > descriptor->maximum_arguments
    ) {
        print_response(context->output, "ERROR wrong number of arguments");
        return true;
    }
    return descriptor->handler(context, argument_count, &words[1]);
}

int main(void)
{
    struct kv_store *store = kv_store_create();
    char line[LINE_CAPACITY];
    int result = EXIT_SUCCESS;

    if (store == NULL) {
        fputs("kv: out of memory\n", stderr);
        return EXIT_FAILURE;
    }

    while (true) {
        enum line_status status = read_line(line);
        if (status == LINE_EOF) {
            break;
        }
        if (status == LINE_INVALID) {
            print_response(stdout, "ERROR invalid input");
            continue;
        }
        if (status == LINE_TOO_LONG) {
            print_response(stdout, "ERROR input too long");
            continue;
        }
        if (status == LINE_IO_ERROR) {
            fputs("kv: failed to read input\n", stderr);
            result = EXIT_FAILURE;
            break;
        }

        char *words[WORD_CAPACITY];
        size_t count = split(line, words);
        struct command_context context = {store, stdout};
        if (!execute(&context, count, words)) {
            break;
        }
    }

    kv_store_destroy(store);
    return result;
}
