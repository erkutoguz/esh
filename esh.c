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

int execute_command(char **args)
{
	pid_t pid;
	int status;

	if (args[0] == NULL) {
		return 0;
	}

	if (strcmp(args[0], "exit") == 0) {
		return builtin_exit(args);
	}

	if (strcmp(args[0], "cd") == 0) {
		return builtin_cd(args);
	}

	pid = fork();

	if (pid == -1) {
		perror("esh: fork");
		return 1;
	}

	if (pid == 0) {
		signal(SIGINT, SIG_DFL);
		execvp(args[0], args);
		int err = errno;
		perror(args[0]);
		_exit(err == ENOENT ? 127 : 126);
	}

	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR) {
			perror("esh: waitpid");
			return 1;
		}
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
		if (tokens[0])
			last_status = execute_command(tokens);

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
