#include "esh.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool is_redirect(const char *tok)
{
	return strcmp(tok, ">") == 0 || strcmp(tok, ">>") == 0 ||
	       strcmp(tok, "<") == 0;
}

static bool is_pipe(const char *tok)
{
	return strcmp(tok, "|") == 0;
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
