#ifndef ESH_H
#define ESH_H

#include <stdbool.h>
#include <stddef.h>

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

/* main.c */
extern int last_status;
void esh_loop(void);

/* lexer.c */
char *read_line(void);
char **tokenize(const char *line);

/* parser.c */
int parse_command(char **tokens, struct command *cmd);
int parse_pipeline(char **tokens, struct pipeline *pl);
void free_pipeline(struct pipeline *pl);

/* exec.c */
int execute_command(struct command *cmd);
int execute_pipeline(struct pipeline *pl);

/* builtins.c */
int builtin_exit(char **args);
int builtin_cd(char **args);

/* util.c */
void *emalloc(size_t sz);

#endif
