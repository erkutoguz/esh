#include "esh.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int last_status = 0;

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
