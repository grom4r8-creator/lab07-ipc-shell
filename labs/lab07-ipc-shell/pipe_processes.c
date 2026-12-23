
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(void)
{
    int pipe_fd[2];
    pid_t pid;
    const char message[] = "Message from parent process!\n";
    char buffer[128];

    if (pipe(pipe_fd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    printf("Pipe created: read end = %d, write end = %d\n",
           pipe_fd[0], pipe_fd[1]);

    pid = fork();

    if (pid == -1) {
        perror("fork");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        /* Child process */
        close(pipe_fd[1]);

        printf("Child process (PID %ld): waiting for data...\n",
               (long)getpid());

        ssize_t bytes_read = read(pipe_fd[0], buffer, sizeof(buffer) - 1);

        if (bytes_read == -1) {
            perror("child read");
            close(pipe_fd[0]);
            _exit(EXIT_FAILURE);
        }

        buffer[bytes_read] = '\0';

        printf("Child received %zd bytes: %s", bytes_read, buffer);

        close(pipe_fd[0]);
        _exit(EXIT_SUCCESS);
    } else {
        /* Parent process */
        close(pipe_fd[0]);

        printf("Parent process (PID %ld): sending message to child %ld.\n",
               (long)getpid(), (long)pid);

        ssize_t bytes_written = write(pipe_fd[1], message, strlen(message));

        if (bytes_written == -1) {
            perror("parent write");
            close(pipe_fd[1]);
            waitpid(pid, NULL, 0);
            return EXIT_FAILURE;
        }

        printf("Parent wrote %zd bytes.\n", bytes_written);

        close(pipe_fd[1]);

        int status;

        if (waitpid(pid, &status, 0) == -1) {
            perror("waitpid");
            return EXIT_FAILURE;
        }

        if (WIFEXITED(status)) {
            printf("Child exited with status %d.\n", WEXITSTATUS(status));
        } else {
            printf("Child did not exit normally.\n");
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}
