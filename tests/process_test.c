#define _POSIX_C_SOURCE 200809L

#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define PROCESS_TEST_CHECK(process_test_expression) \
    process_test_check((process_test_expression), #process_test_expression, __LINE__)

struct process_test_child {
    pid_t process_test_pid;
    FILE *process_test_input;
    FILE *process_test_output;
};

static unsigned int process_test_failures;
static const char *process_test_executable;

static void process_test_check(
    bool process_test_condition,
    const char *process_test_expression,
    int process_test_line
)
{
    if (process_test_condition) {
        return;
    }

    fprintf(stderr, "process_test.c:%d: %s\n", process_test_line, process_test_expression);
    ++process_test_failures;
}

static struct process_test_child process_test_start(void)
{
    int process_test_input_pipe[2];
    int process_test_output_pipe[2];
    struct process_test_child process_test_child = {-1, NULL, NULL};

    if (pipe(process_test_input_pipe) != 0) {
        return process_test_child;
    }
    if (pipe(process_test_output_pipe) != 0) {
        close(process_test_input_pipe[0]);
        close(process_test_input_pipe[1]);
        return process_test_child;
    }

    process_test_child.process_test_pid = fork();
    if (process_test_child.process_test_pid == 0) {
        close(process_test_input_pipe[1]);
        close(process_test_output_pipe[0]);
        if (
            dup2(process_test_input_pipe[0], STDIN_FILENO) < 0 ||
            dup2(process_test_output_pipe[1], STDOUT_FILENO) < 0
        ) {
            _exit(126);
        }
        close(process_test_input_pipe[0]);
        close(process_test_output_pipe[1]);
        execl(process_test_executable, process_test_executable, (char *)NULL);
        _exit(127);
    }

    close(process_test_input_pipe[0]);
    close(process_test_output_pipe[1]);
    if (process_test_child.process_test_pid < 0) {
        close(process_test_input_pipe[1]);
        close(process_test_output_pipe[0]);
        return process_test_child;
    }

    process_test_child.process_test_input = fdopen(process_test_input_pipe[1], "w");
    process_test_child.process_test_output = fdopen(process_test_output_pipe[0], "r");
    if (
        process_test_child.process_test_input == NULL ||
        process_test_child.process_test_output == NULL
    ) {
        if (process_test_child.process_test_input != NULL) {
            fclose(process_test_child.process_test_input);
        } else {
            close(process_test_input_pipe[1]);
        }
        if (process_test_child.process_test_output != NULL) {
            fclose(process_test_child.process_test_output);
        } else {
            close(process_test_output_pipe[0]);
        }
        process_test_child.process_test_input = NULL;
        process_test_child.process_test_output = NULL;
        (void)kill(process_test_child.process_test_pid, SIGTERM);
        (void)waitpid(process_test_child.process_test_pid, NULL, 0);
        process_test_child.process_test_pid = -1;
    }

    return process_test_child;
}

static bool process_test_ready(const struct process_test_child *process_test_child)
{
    const bool process_test_is_ready =
        process_test_child->process_test_pid > 0 &&
        process_test_child->process_test_input != NULL &&
        process_test_child->process_test_output != NULL;

    PROCESS_TEST_CHECK(process_test_is_ready);
    return process_test_is_ready;
}

static bool process_test_send(
    struct process_test_child *process_test_child,
    const char *process_test_command
)
{
    return
        fputs(process_test_command, process_test_child->process_test_input) >= 0 &&
        fputc('\n', process_test_child->process_test_input) != EOF &&
        fflush(process_test_child->process_test_input) == 0;
}

static bool process_test_read(
    struct process_test_child *process_test_child,
    char *process_test_response,
    size_t process_test_size
)
{
    if (
        fgets(
            process_test_response,
            (int)process_test_size,
            process_test_child->process_test_output
        ) == NULL
    ) {
        return false;
    }

    const size_t process_test_length = strlen(process_test_response);
    if (
        process_test_length == 0U ||
        process_test_response[process_test_length - 1U] != '\n'
    ) {
        return false;
    }
    process_test_response[process_test_length - 1U] = '\0';
    return true;
}

static bool process_test_exchange(
    struct process_test_child *process_test_child,
    const char *process_test_command,
    const char *process_test_expected
)
{
    char process_test_response[256];

    return
        process_test_send(process_test_child, process_test_command) &&
        process_test_read(
            process_test_child,
            process_test_response,
            sizeof(process_test_response)
        ) &&
        strcmp(process_test_response, process_test_expected) == 0;
}

static int process_test_stop(struct process_test_child *process_test_child)
{
    int process_test_status;

    if (process_test_child->process_test_input != NULL) {
        fclose(process_test_child->process_test_input);
        process_test_child->process_test_input = NULL;
    }
    if (process_test_child->process_test_output != NULL) {
        fclose(process_test_child->process_test_output);
        process_test_child->process_test_output = NULL;
    }
    if (waitpid(process_test_child->process_test_pid, &process_test_status, 0) < 0) {
        return -1;
    }
    if (!WIFEXITED(process_test_status)) {
        return -1;
    }
    return WEXITSTATUS(process_test_status);
}

static void process_test_set_get_delete(void)
{
    struct process_test_child process_test_child = process_test_start();
    if (!process_test_ready(&process_test_child)) {
        return;
    }
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "SET alpha one", "OK"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "GET alpha", "VALUE one"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "DELETE alpha", "OK"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "GET alpha", "NOT FOUND"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "EXIT", "BYE"));
    PROCESS_TEST_CHECK(process_test_stop(&process_test_child) == 0);
}

static void process_test_duplicate_and_missing(void)
{
    struct process_test_child process_test_child = process_test_start();
    if (!process_test_ready(&process_test_child)) {
        return;
    }
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "SET alpha one", "OK"));
    PROCESS_TEST_CHECK(
        process_test_exchange(&process_test_child, "SET alpha two", "ERROR key exists")
    );
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "GET alpha", "VALUE one"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "DELETE beta", "NOT FOUND"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "EXIT", "BYE"));
    PROCESS_TEST_CHECK(process_test_stop(&process_test_child) == 0);
}

static void process_test_case_and_errors(void)
{
    struct process_test_child process_test_child = process_test_start();
    if (!process_test_ready(&process_test_child)) {
        return;
    }
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "set alpha one", "OK"));
    PROCESS_TEST_CHECK(
        process_test_exchange(&process_test_child, "GET", "ERROR wrong number of arguments")
    );
    PROCESS_TEST_CHECK(
        process_test_exchange(&process_test_child, "UNKNOWN", "ERROR unknown command")
    );
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "gEt alpha", "VALUE one"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "eXiT", "BYE"));
    PROCESS_TEST_CHECK(process_test_stop(&process_test_child) == 0);
}

static void process_test_dynamic_line(void)
{
    struct process_test_child process_test_child = process_test_start();
    const size_t process_test_key_length = 8192U;
    char *process_test_key = malloc(process_test_key_length + 1U);
    char *process_test_set = malloc(process_test_key_length + sizeof("SET  value"));
    char *process_test_get = malloc(process_test_key_length + sizeof("GET "));

    if (!process_test_ready(&process_test_child)) {
        free(process_test_key);
        free(process_test_set);
        free(process_test_get);
        return;
    }
    PROCESS_TEST_CHECK(
        process_test_key != NULL && process_test_set != NULL && process_test_get != NULL
    );
    if (process_test_key == NULL || process_test_set == NULL || process_test_get == NULL) {
        exit(EXIT_FAILURE);
    }

    memset(process_test_key, 'a', process_test_key_length);
    process_test_key[process_test_key_length] = '\0';
    snprintf(
        process_test_set,
        process_test_key_length + sizeof("SET  value"),
        "SET %s value",
        process_test_key
    );
    snprintf(
        process_test_get,
        process_test_key_length + sizeof("GET "),
        "GET %s",
        process_test_key
    );

    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, process_test_set, "OK"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, process_test_get, "VALUE value"));
    PROCESS_TEST_CHECK(process_test_exchange(&process_test_child, "EXIT", "BYE"));
    PROCESS_TEST_CHECK(process_test_stop(&process_test_child) == 0);

    free(process_test_key);
    free(process_test_set);
    free(process_test_get);
}

static void process_test_eof(void)
{
    struct process_test_child process_test_child = process_test_start();
    if (!process_test_ready(&process_test_child)) {
        return;
    }
    fclose(process_test_child.process_test_input);
    process_test_child.process_test_input = NULL;
    PROCESS_TEST_CHECK(fgetc(process_test_child.process_test_output) == EOF);
    PROCESS_TEST_CHECK(process_test_stop(&process_test_child) == 0);
}

int main(int process_test_argument_count, char **process_test_arguments)
{
    if (process_test_argument_count != 2) {
        fputs("usage: process_test EXECUTABLE\n", stderr);
        return EXIT_FAILURE;
    }
    process_test_executable = process_test_arguments[1];

    process_test_set_get_delete();
    process_test_duplicate_and_missing();
    process_test_case_and_errors();
    process_test_dynamic_line();
    process_test_eof();

    if (process_test_failures != 0U) {
        fprintf(stderr, "%u process test failure(s)\n", process_test_failures);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
