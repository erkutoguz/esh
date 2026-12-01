#ifndef ESH_H
#define ESH_H

#define MAX_BUF_SIZE 1024
#define MAX_TOK_SIZE 64
#define TOK_DELIM " \n\t\r"

#include <stdbool.h>

struct command {
	char **args;
	char *infile;
	char *outfile;
	bool append;
};

struct pipeline {
	struct command *cmds;
	int n_cmds;
};

int execute_pipeline(struct pipeline *);
int parse_pipeline(char **, struct pipeline *);
void free_pipeline(struct pipeline *);
int execute_command(struct command *);
int parse_command(char **, struct command *);
char **tokenize(char *);
char *read_line(void);
void esh_loop(void);

#endif
