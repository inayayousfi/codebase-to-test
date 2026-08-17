#ifndef COMMAND_H
#define COMMAND_H

enum command_kind {
    COMMAND_SET,
    COMMAND_GET,
    COMMAND_DELETE,
    COMMAND_EXIT,
};

enum command_status {
    COMMAND_STATUS_OK,
    COMMAND_STATUS_EMPTY,
    COMMAND_STATUS_UNKNOWN,
    COMMAND_STATUS_ARITY,
};

struct command {
    enum command_kind command_kind;
    char *command_key;
    char *command_value;
};

/* The parsed key and value borrow storage from the mutable input line. */
enum command_status command_parse(char *command_line, struct command *command);

#endif
