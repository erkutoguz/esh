#include "esh.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BUF_SIZE 1024
#define MAX_TOK_SIZE 64
#define TOK_DELIM " \n\t\r"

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
