#define _POSIX_C_SOURCE 200809L

#include "esh.h"

#include <signal.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <errno.h>
#include <fcntl.h>

static int last_status = 0;

static void *emalloc(size_t sz)
{
	void *p = malloc(sz);

	if (!p) {
		perror("esh");
		exit(EXIT_FAILURE);
	}
	return p;
}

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

static int builtin_exit(char **args)
{
	char *end;
	long n;

	if (args[1] == NULL) {
		exit(last_status);
	}

	errno = 0;
	n = strtol(args[1], &end, 10);

	if (end == args[1] || *end != '\0' || errno == ERANGE) {
		fprintf(stderr, "esh: exit: numeric arg required\n");
		exit(2);
	}

	if (args[2] != NULL) {
		fprintf(stderr, "esh: exit: too many args\n");
		return 1;
	}

	exit((unsigned char)n);
}

static int builtin_cd(char **args)
{
	const char *path = args[1];

	if (path && args[2]) {
		fprintf(stderr, "esh: too many args\n");
		return 1;
	}

	if (!path) {
		path = getenv("HOME");
		if (!path) {
			fprintf(stderr, "esh: HOME not set\n");
			return 1;
		}
	}

	if (chdir(path) == -1) {
		fprintf(stderr, "esh: cd: %s: %s\n", path, strerror(errno));
		return 1;
	}

	return 0;
}

static bool is_redirect(const char *tok)
{
	return strcmp(tok, ">") == 0 || strcmp(tok, ">>") == 0 ||
	       strcmp(tok, "<") == 0;
}

static bool is_pipe(const char *tok)
{
	return strcmp(tok, "|") == 0;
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

char *read_line(void)
{
	int c, pos = 0;
	char *line;

	line = emalloc(MAX_BUF_SIZE);

	while ((c = getchar()) != EOF && c != '\n') {
		if (pos == MAX_BUF_SIZE - 1) {
			while ((c = getchar()) != EOF && c != '\n')
				;

			fprintf(stderr, "esh: too many chars\n");
			pos = 0;
			break;
		}
		line[pos++] = (char)c;
	}

	if (c == EOF && ferror(stdin) && errno == EINTR) {
		clearerr(stdin);
		line[0] = '\0';
		return line;
	}

	if (c == EOF && pos == 0) {
		free(line);
		return NULL;
	}

	line[pos] = '\0';
	return line;
}

char **tokenize(char *line)
{
	char **tokens = emalloc(MAX_TOK_SIZE * sizeof(*tokens));
	char *tok;
	int pos = 0;

	tok = strtok(line, TOK_DELIM);

	while (tok) {
		if (pos == MAX_TOK_SIZE - 1) {
			fprintf(stderr, "esh: too many arg\n");
			pos = 0;
			break;
		}
		tokens[pos++] = tok;
		tok = strtok(NULL, TOK_DELIM);
	}

	tokens[pos] = NULL;

	return tokens;
}

int parse_command(char **tokens, struct command *cmd)
{
	int r = 0, w = 0;

	cmd->args = tokens;
	cmd->append = false;
	cmd->infile = NULL;
	cmd->outfile = NULL;

	while (tokens[r]) {
		if (!is_redirect(tokens[r])) {
			tokens[w++] = tokens[r++];
			continue;
		}
		char *op = tokens[r];
		char *file = tokens[r + 1];

		if (file == NULL || is_redirect(file)) {
			fprintf(stderr, "esh: syntax error\n");
			return 1;
		}

		if (strcmp(op, "<") == 0) {
			cmd->infile = file;
		} else {
			cmd->outfile = file;
			cmd->append = (strcmp(op, ">>") == 0);
		}
		r += 2;
	}
	tokens[w] = NULL;

	return 0;
}

int parse_pipeline(char **tokens, struct pipeline *pl)
{
	int n_cmds = 1;
	int start = 0, i = 0;

	for (int p = 0; tokens[p]; ++p) {
		if (!is_pipe(tokens[p])) {
			continue;
		}

		if (p == 0 || tokens[p + 1] == NULL || is_pipe(tokens[p + 1])) {
			fprintf(stderr, "esh: syntax error (pipe)\n");
			return 1;
		}
		n_cmds++;
	}

	pl->n_cmds = n_cmds;
	pl->cmds = emalloc(sizeof(*pl->cmds) * n_cmds);

	for (int p = 0; i < n_cmds; ++p) {
		if (tokens[p] != NULL && !is_pipe(tokens[p])) {
			continue;
		}

		tokens[p] = NULL;
		if (parse_command(&tokens[start], &pl->cmds[i]) != 0) {
			free(pl->cmds);
			return 1;
		}
		i++;
		start = p + 1;
	}

	return 0;
}

void free_pipeline(struct pipeline *pl)
{
	free(pl->cmds);
	pl->cmds = NULL;
	pl->n_cmds = 0;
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

void esh_loop(void)
{
	const char prompt[] = "esh$> ";
	char *line;
	char **tokens;

	while (1) {
		printf("%s", prompt);
		fflush(stdout);

		line = read_line();
		if (!line) {
			printf("\n");
			break;
		}

		tokens = tokenize(line);
		if (tokens[0]) {
			struct pipeline pl;
			if (parse_pipeline(tokens, &pl) != 0) {
				last_status = 2;
			} else {
				if (pl.n_cmds == 1) {
					last_status =
						execute_command(&pl.cmds[0]);
				} else {
					last_status = execute_pipeline(&pl);
				}
				free_pipeline(&pl);
			}
		}
		free(tokens);
		free(line);
	}
}

static void sigint_handler(int sig)
{
	(void)sig;
	write(STDOUT_FILENO, "\n", 1);
}

int main(void)
{
	struct sigaction sa;

	sa.sa_handler = sigint_handler;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;
	sigaction(SIGINT, &sa, NULL);

	esh_loop();
	return last_status;
}
