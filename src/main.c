#include "kv.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_CAPACITY 4096U
#define WORD_CAPACITY 3U

enum line_status {
    LINE_OK,
    LINE_EOF,
    LINE_INVALID,
    LINE_TOO_LONG,
    LINE_IO_ERROR,
};

struct metrics {
    size_t entries;
    size_t capacity;
    size_t lookups;
};

static struct metrics global_metrics;

static void record_insert(void *context)
{
    struct metrics *metrics = context;
    ++metrics->entries;
}

static void record_lookup(void *context)
{
    struct metrics *metrics = context;
    ++metrics->lookups;
}

static void record_delete(void *context)
{
    struct metrics *metrics = context;
    --metrics->entries;
}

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

static void print_response(const char *response)
{
    puts(response);
    fflush(stdout);
}

static void print_store_status(enum kv_status status)
{
    switch (status) {
    case KV_STATUS_OK:
        print_response("OK");
        break;
    case KV_STATUS_NOT_FOUND:
        print_response("NOT FOUND");
        break;
    case KV_STATUS_EXISTS:
        print_response("ERROR key exists");
        break;
    case KV_STATUS_FULL:
        print_response("ERROR store full");
        break;
    case KV_STATUS_INVALID:
        print_response("ERROR invalid input");
        break;
    case KV_STATUS_NO_MEMORY:
        print_response("ERROR out of memory");
        break;
    }
}

static bool execute(struct kv_store *store, size_t count, char *words[WORD_CAPACITY])
{
    if (count == 0U) {
        return true;
    }

    if (same_word(words[0], "EXIT")) {
        if (count != 1U) {
            print_response("ERROR wrong number of arguments");
            return true;
        }
        print_response("BYE");
        return false;
    }

    if (same_word(words[0], "GET")) {
        if (count != 2U) {
            print_response("ERROR wrong number of arguments");
            return true;
        }

        const char *value = NULL;
        enum kv_status status = kv_store_get(store, words[1], &value);
        if (status == KV_STATUS_OK) {
            printf("VALUE %s\n", value);
            fflush(stdout);
        } else {
            print_store_status(status);
        }
        return true;
    }

    if (same_word(words[0], "DELETE")) {
        if (count != 2U) {
            print_response("ERROR wrong number of arguments");
            return true;
        }
        print_store_status(kv_store_delete(store, words[1]));
        return true;
    }

    if (same_word(words[0], "SET")) {
        if (count != 3U) {
            print_response("ERROR wrong number of arguments");
            return true;
        }
        print_store_status(kv_store_set(store, words[1], words[2]));
        return true;
    }

    if (same_word(words[0], "STATS")) {
        if (count != 1U) {
            print_response("ERROR wrong number of arguments");
            return true;
        }
        printf(
            "STATS entries=%zu capacity=%zu lookups=%zu\n",
            global_metrics.entries,
            global_metrics.capacity,
            global_metrics.lookups
        );
        fflush(stdout);
        return true;
    }

    print_response("ERROR unknown command");
    return true;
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

    global_metrics = (struct metrics){0U, KV_CAPACITY, 0U};
    kv_store_set_observer(
        store,
        (struct kv_observer){record_insert, record_lookup, record_delete, &global_metrics}
    );

    while (true) {
        enum line_status status = read_line(line);
        if (status == LINE_EOF) {
            break;
        }
        if (status == LINE_INVALID) {
            print_response("ERROR invalid input");
            continue;
        }
        if (status == LINE_TOO_LONG) {
            print_response("ERROR input too long");
            continue;
        }
        if (status == LINE_IO_ERROR) {
            fputs("kv: failed to read input\n", stderr);
            result = EXIT_FAILURE;
            break;
        }

        char *words[WORD_CAPACITY];
        size_t count = split(line, words);
        if (!execute(store, count, words)) {
            break;
        }
    }

    kv_store_destroy(store);
    return result;
}
