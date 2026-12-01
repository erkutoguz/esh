#include "esh.h"

#include <stdio.h>
#include <stdlib.h>

void *emalloc(size_t sz)
{
	void *p = malloc(sz);

	if (!p) {
		perror("esh");
		exit(EXIT_FAILURE);
	}
	return p;
}
