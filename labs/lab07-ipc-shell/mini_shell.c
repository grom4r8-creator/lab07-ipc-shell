#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_ARGS 64

static void restore_sigint_default(void)
{
    struct sigaction sa = {0};
    sa.sa_handler = SIG_DFL;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        _exit(EXIT_FAILURE);
    }
}

static int parse_command(char *text, char **argv, char **output_file)
{
    *output_file = NULL;

    char *redirect = strchr(text, '>');

    if (redirect != NULL) {
        *redirect = '\0';

        if (strchr(redirect + 1, '>') != NULL) {
            fprintf(stderr, "Error: multiple redirections are not supported.\n");
            return -1;
        }

        char *filename = strtok(redirect + 1, " \t\r\n");

        if (filename == NULL || strtok(NULL, " \t\r\n") != NULL) {
            fprintf(stderr, "Error: specify exactly one output filename.\n");
            return -1;
        }

        *output_file = filename;
    }

    int argc = 0;
    char *token = strtok(text, " \t\r\n");

    while (token != NULL) {
        if (argc >= MAX_ARGS - 1) {
            fprintf(stderr, "Error: too many arguments.\n");
            return -1;
        }

        argv[argc++] = token;
        token = strtok(NULL, " \t\r\n");
    }

    argv[argc] = NULL;
    return argc;
}

static int redirect_output(const char *filename)
{
    if (filename == NULL) {
        return 0;
    }

    int fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC, 0644);

    if (fd == -1) {
        perror("open");
        return -1;
    }

    if (dup2(fd, STDOUT_FILENO) == -1) {
        perror("dup2");
        close(fd);
        return -1;
    }

    close(fd);
    return 0;
}

static void wait_for_child(pid_t pid)
{
    int status;

    while (waitpid(pid, &status, 0) == -1) {
        if (errno == EINTR) {
            continue;
        }

        perror("waitpid");
        return;
    }
}

static void execute_single(char **argv, const char *output_file)
{
    fflush(NULL);

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        restore_sigint_default();

        if (redirect_output(output_file) == -1) {
            _exit(EXIT_FAILURE);
        }

        execvp(argv[0], argv);
        perror("execvp");
        _exit(127);
    }

    wait_for_child(pid);
}

static void execute_pipeline(char *left_text, char *right_text)
{
    char *left_argv[MAX_ARGS];
    char *right_argv[MAX_ARGS];
    char *left_output = NULL;
    char *right_output = NULL;

    int left_argc = parse_command(left_text, left_argv, &left_output);
    int right_argc = parse_command(right_text, right_argv, &right_output);

    if (left_argc <= 0 || right_argc <= 0) {
        fprintf(stderr, "Error: invalid pipeline command.\n");
        return;
    }

    int pipefd[2];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return;
    }

    fflush(NULL);

    pid_t first_pid = fork();

    if (first_pid == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return;
    }

    if (first_pid == 0) {
        restore_sigint_default();

        close(pipefd[0]);

        if (dup2(pipefd[1], STDOUT_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }

        close(pipefd[1]);

        if (redirect_output(left_output) == -1) {
            _exit(EXIT_FAILURE);
        }

        execvp(left_argv[0], left_argv);
        perror("execvp");
        _exit(127);
    }

    pid_t second_pid = fork();

    if (second_pid == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        wait_for_child(first_pid);
        return;
    }

    if (second_pid == 0) {
        restore_sigint_default();

        close(pipefd[1]);

        if (dup2(pipefd[0], STDIN_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }

        close(pipefd[0]);

        if (redirect_output(right_output) == -1) {
            _exit(EXIT_FAILURE);
        }

        execvp(right_argv[0], right_argv);
        perror("execvp");
        _exit(127);
    }

    close(pipefd[0]);
    close(pipefd[1]);

    wait_for_child(first_pid);
    wait_for_child(second_pid);
}

static int handle_builtin(char **argv)
{
    if (strcmp(argv[0], "cd") == 0) {
        const char *path = argv[1];

        if (path == NULL) {
            path = getenv("HOME");
        } else if (argv[2] != NULL) {
            fprintf(stderr, "cd: too many arguments.\n");
            return 1;
        }

        if (path == NULL) {
            fprintf(stderr, "cd: HOME is not set.\n");
        } else if (chdir(path) == -1) {
            perror("cd");
        }

        return 1;
    }

    if (strcmp(argv[0], "exit") == 0) {
        exit(EXIT_SUCCESS);
    }

    return 0;
}

int main(void)
{
    struct sigaction sa = {0};
    sa.sa_handler = SIG_IGN;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    char *line = NULL;
    size_t capacity = 0;

    while (1) {
        printf("myshell> ");
        fflush(stdout);

        ssize_t length = getline(&line, &capacity, stdin);

        if (length == -1) {
            if (feof(stdin)) {
                printf("\n");
                break;
            }

            if (errno == EINTR) {
                clearerr(stdin);
                printf("\n");
                continue;
            }

            perror("getline");
            break;
        }

        if (length == 0) {
            continue;
        }

        char *pipe_symbol = strchr(line, '|');

        if (pipe_symbol != NULL) {
            *pipe_symbol = '\0';

            if (strchr(pipe_symbol + 1, '|') != NULL) {
                fprintf(stderr, "Error: only one pipe is supported.\n");
                continue;
            }

            execute_pipeline(line, pipe_symbol + 1);
            continue;
        }

        char *argv[MAX_ARGS];
        char *output_file = NULL;

        int argc = parse_command(line, argv, &output_file);

        if (argc < 0) {
            continue;
        }

        if (argc == 0) {
            continue;
        }

        if (output_file == NULL && handle_builtin(argv)) {
            continue;
        }

        execute_single(argv, output_file);
    }

    free(line);
    return EXIT_SUCCESS;
}
