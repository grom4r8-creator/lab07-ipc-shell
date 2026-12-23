#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

static volatile sig_atomic_t terminate_requested = 0;

static void handle_sigterm(int signal_number)
{
    (void)signal_number;
    terminate_requested = 1;
}

int main(int argc, char *argv[])
{
    int custom_handler = 0;

    if (argc > 1 && strcmp(argv[1], "custom") == 0) {
        custom_handler = 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        if (custom_handler) {
            struct sigaction sa = {0};
            sa.sa_handler = handle_sigterm;
            sigemptyset(&sa.sa_mask);

            if (sigaction(SIGTERM, &sa, NULL) == -1) {
                perror("child sigaction");
                _exit(EXIT_FAILURE);
            }

            const char message[] =
                "Child: custom SIGTERM handler installed.\n";
            write(STDOUT_FILENO, message, sizeof(message) - 1);
        } else {
            const char message[] =
                "Child: using default SIGTERM behavior.\n";
            write(STDOUT_FILENO, message, sizeof(message) - 1);
        }

        const char waiting[] = "Child: waiting for SIGTERM.\n";
        write(STDOUT_FILENO, waiting, sizeof(waiting) - 1);

        while (!terminate_requested) {
            pause();
        }

        const char received[] =
            "Child: SIGTERM caught. Exiting normally.\n";
        write(STDOUT_FILENO, received, sizeof(received) - 1);

        _exit(EXIT_SUCCESS);
    }

    printf("Parent PID: %ld\n", (long)getpid());
    printf("Child PID: %ld\n", (long)pid);
    printf("Parent: waiting 2 seconds before sending SIGTERM.\n");
    fflush(stdout);

    sleep(2);

    printf("Parent: sending SIGTERM to child.\n");
    fflush(stdout);

    if (kill(pid, SIGTERM) == -1) {
        perror("kill");
        waitpid(pid, NULL, 0);
        return EXIT_FAILURE;
    }

    int status;

    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {
        printf("Parent: child exited normally with status %d.\n",
               WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("Parent: child was terminated by signal %d.\n",
               WTERMSIG(status));
    }

    return EXIT_SUCCESS;
}
