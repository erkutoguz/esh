#include "esh.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int builtin_exit(char **args)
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

int builtin_cd(char **args)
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
