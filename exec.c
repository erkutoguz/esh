#include "esh.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int child_exit_code(int status)
{
	if (WIFEXITED(status)) {
		return WEXITSTATUS(status);
	}
	if (WIFSIGNALED(status)) {
		return 128 + WTERMSIG(status);
	}

	return 1;
}

static int wait_child(pid_t pid, int *stat)
{
	while (waitpid(pid, stat, 0) < 0) {
		if (errno != EINTR) {
			perror("esh: waitpid");
			return 1;
		}
	}
	return 0;
}

static _Noreturn void run_child(struct command *cmd, int in_fd, int out_fd)
{
	signal(SIGINT, SIG_DFL);

	if (in_fd != -1) {
		dup2(in_fd, STDIN_FILENO);
		close(in_fd);
	}

	if (out_fd != -1) {
		dup2(out_fd, STDOUT_FILENO);
		close(out_fd);
	}

	if (cmd->infile) {
		int infp = open(cmd->infile, O_RDONLY);
		if (infp == -1) {
			perror(cmd->infile);
			_exit(1);
		}
		dup2(infp, STDIN_FILENO);
		close(infp);
	}
	if (cmd->outfile) {
		int fl = (O_CREAT | O_WRONLY |
			  (cmd->append ? O_APPEND : O_TRUNC));
		int outfp = open(cmd->outfile, fl, 0666);
		if (outfp == -1) {
			perror(cmd->outfile);
			_exit(1);
		}
		dup2(outfp, STDOUT_FILENO);
		close(outfp);
	}

	execvp(cmd->args[0], cmd->args);
	int err = errno;
	perror(cmd->args[0]);
	_exit(err == ENOENT ? 127 : 126);
}

int execute_command(struct command *cmd)
{
	pid_t pid;
	int status;

	if (cmd->args[0] == NULL) {
		return 0;
	}

	if (strcmp(cmd->args[0], "exit") == 0) {
		return builtin_exit(cmd->args);
	}

	if (strcmp(cmd->args[0], "cd") == 0) {
		return builtin_cd(cmd->args);
	}

	pid = fork();

	if (pid == -1) {
		perror("esh: fork");
		return 1;
	}

	if (pid == 0) {
		run_child(cmd, -1, -1);
	}

	if (wait_child(pid, &status) != 0) {
		return 1;
	}

	return child_exit_code(status);
}

int execute_pipeline(struct pipeline *pl)
{
	int status = 1, prev_read = -1, fds[2];
	int n = pl->n_cmds, started = 0;
	pid_t *pids = emalloc(n * sizeof(*pids));

	for (int i = 0; i < n; ++i) {
		bool last = (i == n - 1);
		int out = -1;
		if (!last) {
			if (pipe(fds) == -1) {
				perror("esh: pipe");
				break;
			}
			out = fds[1];
		}

		pid_t pid = fork();
		if (pid == -1) {
			perror("esh: fork");
			if (!last) {
				close(fds[0]);
				close(fds[1]);
			}
			break;
		}

		if (pid == 0) {
			if (!last) {
				close(fds[0]);
			}
			run_child(&pl->cmds[i], prev_read, out);
		}

		pids[started++] = pid;

		if (prev_read != -1) {
			close(prev_read);
		}
		prev_read = -1;

		if (!last) {
			close(fds[1]);
			prev_read = fds[0];
		}
	}

	if (prev_read != -1) {
		close(prev_read);
	}

	for (int i = 0; i < started; ++i) {
		wait_child(pids[i], &status);
	}

	free(pids);

	if (started < n) {
		return 1;
	}

	return child_exit_code(status);
}
