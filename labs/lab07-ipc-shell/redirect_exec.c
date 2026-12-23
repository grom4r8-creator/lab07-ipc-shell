
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(void)
{
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        /* Child process */

        int fd = open("ls-output.txt",
                      O_WRONLY | O_CREAT | O_TRUNC,
                      0644);

        if (fd == -1) {
            perror("open");
            _exit(EXIT_FAILURE);
        }

        if (dup2(fd, STDOUT_FILENO) == -1) {
            perror("dup2");
            close(fd);
            _exit(EXIT_FAILURE);
        }

        close(fd);

        char *args[] = {"ls", "-l", NULL};

        execvp(args[0], args);

        perror("execvp");
        _exit(127);
    }

    /* Parent process */

    int status;

    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return EXIT_FAILURE;
    }

    if (WIFEXITED(status)) {
        printf("Child exited with status %d.\n", WEXITSTATUS(status));
        return WEXITSTATUS(status) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    printf("Child did not exit normally.\n");
    return EXIT_FAILURE;
}
