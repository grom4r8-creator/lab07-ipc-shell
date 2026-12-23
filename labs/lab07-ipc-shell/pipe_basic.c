
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    int pipe_fd[2];
    char buffer[128];

    const char message[] = "Hello through pipe!\n";

    if (pipe(pipe_fd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    printf("Pipe created successfully.\n");
    printf("Read end: %d\n", pipe_fd[0]);
    printf("Write end: %d\n", pipe_fd[1]);

    ssize_t bytes_written = write(pipe_fd[1], message, strlen(message));

    if (bytes_written == -1) {
        perror("write");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return EXIT_FAILURE;
    }

    printf("Bytes written: %zd\n", bytes_written);

    ssize_t bytes_read = read(pipe_fd[0], buffer, sizeof(buffer) - 1);

    if (bytes_read == -1) {
        perror("read");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return EXIT_FAILURE;
    }

    buffer[bytes_read] = '\0';

    printf("Bytes read: %zd\n", bytes_read);
    printf("Message received: %s", buffer);

    if (close(pipe_fd[0]) == -1) {
        perror("close read end");
        close(pipe_fd[1]);
        return EXIT_FAILURE;
    }

    if (close(pipe_fd[1]) == -1) {
        perror("close write end");
        return EXIT_FAILURE;
    }

    printf("Both pipe descriptors closed.\n");

    return EXIT_SUCCESS;
}
