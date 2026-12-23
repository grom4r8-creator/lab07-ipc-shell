
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(void)
{
    int pipe_fd[2];

    if (pipe(pipe_fd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        /* Child process: closes its unused write end */
        close(pipe_fd[1]);

        printf("Child: write end closed, waiting for data...\n");
        fflush(stdout);

        char buffer[64];
        ssize_t bytes_read;

        while ((bytes_read = read(pipe_fd[0], buffer, sizeof(buffer))) > 0) {
            printf("Child: read %zd bytes.\n", bytes_read);
        }

        if (bytes_read == -1) {
            perror("child read");
            close(pipe_fd[0]);
            _exit(EXIT_FAILURE);
        }

        printf("Child: EOF received.\n");
        fflush(stdout);

        close(pipe_fd[0]);
        _exit(EXIT_SUCCESS);
    }

    /* Parent process */
    close(pipe_fd[0]);

    printf("Parent: keeping write end open without sending data.\n");
    fflush(stdout);

    sleep(2);

    printf("Parent: closing write end now.\n");
    fflush(stdout);

    close(pipe_fd[1]);

    int status;

    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {
        printf("Child exit status: %d\n", WEXITSTATUS(status));
    } else {
        printf("Child did not exit normally.\n");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
