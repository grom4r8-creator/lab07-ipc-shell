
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

    pid_t ls_pid = fork();

    if (ls_pid == -1) {
        perror("fork ls");
        close(pipe_fd[0]);
        close(pipe_fd[1]);
        return EXIT_FAILURE;
    }

    if (ls_pid == 0) {
        /* First child: ls -l */

        close(pipe_fd[0]);

        if (dup2(pipe_fd[1], STDOUT_FILENO) == -1) {
            perror("dup2 ls");
            close(pipe_fd[1]);
            _exit(EXIT_FAILURE);
        }

        close(pipe_fd[1]);

        char *args[] = {"ls", "-l", NULL};
        execvp(args[0], args);

        perror("execvp ls");
        _exit(127);
    }

    pid_t wc_pid = fork();

    if (wc_pid == -1) {
        perror("fork wc");

        close(pipe_fd[0]);
        close(pipe_fd[1]);

        waitpid(ls_pid, NULL, 0);
        return EXIT_FAILURE;
    }

    if (wc_pid == 0) {
        /* Second child: wc -l */

        close(pipe_fd[1]);

        if (dup2(pipe_fd[0], STDIN_FILENO) == -1) {
            perror("dup2 wc");
            close(pipe_fd[0]);
            _exit(EXIT_FAILURE);
        }

        close(pipe_fd[0]);

        char *args[] = {"wc", "-l", NULL};
        execvp(args[0], args);

        perror("execvp wc");
        _exit(127);
    }

    /* Parent process */

    close(pipe_fd[0]);
    close(pipe_fd[1]);

    int ls_status;
    int wc_status;

    if (waitpid(ls_pid, &ls_status, 0) == -1) {
        perror("waitpid ls");
        waitpid(wc_pid, NULL, 0);
        return EXIT_FAILURE;
    }

    if (waitpid(wc_pid, &wc_status, 0) == -1) {
        perror("waitpid wc");
        return EXIT_FAILURE;
    }

    if (!WIFEXITED(ls_status) || WEXITSTATUS(ls_status) != 0) {
        fprintf(stderr, "ls process failed.\n");
        return EXIT_FAILURE;
    }

    if (!WIFEXITED(wc_status) || WEXITSTATUS(wc_status) != 0) {
        fprintf(stderr, "wc process failed.\n");
        return EXIT_FAILURE;
    }

    printf("Pipeline completed successfully.\n");

    return EXIT_SUCCESS;
}
