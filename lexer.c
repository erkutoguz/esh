#include "esh.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BUF_SIZE 1024
#define MAX_TOK_SIZE 64

static bool is_op(unsigned char c)
{
	return (c == '>') || (c == '<') || (c == '|');
}

static bool is_quote(unsigned char c)
{
	return (c == '"') || (c == '\'');
}

static size_t name_len(const char *s)
{
	size_t n = 0;
	if (!isalpha((unsigned char)*s) && s[0] != '_')
		return 0;

	while (isalnum((unsigned char)s[n]) || s[n] == '_')
		n++;

	return n;
}

static const char *lookup(const char *name, size_t len)
{
	char *key = emalloc(len + 1);
	const char *val;

	memcpy(key, name, len);
	key[len] = '\0';
	val = getenv(key);
	free(key);
	return val;
}

static bool expand(const char *line, size_t *i, char *buf, size_t *p)
{
	const char *src = &line[*i + 1];
	const char *val;
	char status[4];
	size_t used;

	if (*src == '?') {
		snprintf(status, sizeof(status), "%d", last_status);
		val = status;
		used = 1;
	} else {
		used = name_len(src);
		if (used == 0)
			return false;

		val = lookup(src, used);
	}

	if (val) {
		size_t len = strlen(val);
		memcpy(&buf[*p], val, len);
		*p += len;
	}
	*i += used;
	return true;
}

static size_t expansion(const char *line)
{
	size_t room = 0;

	for (const char *s = strchr(line, '$'); s; s = strchr(s + 1, '$')) {
		size_t n = name_len(s + 1);

		const char *val = n ? lookup(s + 1, n) : NULL;
		if (val) {
			room += strlen(val);
		}
	}

	return room;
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

char **tokenize(const char *line)
{
	size_t len = strlen(line);
	size_t size = 2 * len + 1 + expansion(line);
	char **tokens = emalloc(MAX_TOK_SIZE * sizeof(*tokens) + size);
	char *buf = (char *)(tokens + MAX_TOK_SIZE);

	size_t p = 0;
	int n = 0;
	bool in_tok = false;
	char quote = 0;

	for (size_t i = 0; i < len; ++i) {
		unsigned char c = line[i];

		/* inside quotes: only matching quote closes, evrything is literal */
		if (quote) {
			if (c == quote) {
				quote = 0;
			} else if (quote == '"' && c == '$' &&
				   expand(line, &i, buf, &p)) {
			} else {
				buf[p++] = c;
			}
			continue;
		}

		/* whitespace or an op ends the curr word */
		if (in_tok && (isspace(c) || is_op(c))) {
			buf[p++] = '\0';
			in_tok = false;
		}

		if (isspace(c))
			continue;

		/* start a new token */
		if (!in_tok) {
			if (n == MAX_TOK_SIZE - 1) {
				fprintf(stderr, "esh: too many args\n");
				n = 0;
				break;
			}
			tokens[n++] = &buf[p];
			in_tok = true;
		}

		/* opening quote: keep the token open, don't copy the quote */
		if (is_quote(c)) {
			quote = c;
			continue;
		}

		if (c == '$' && expand(line, &i, buf, &p))
			continue;

		buf[p++] = c;

		/*op is a token by itself */
		if (is_op(c)) {
			if (c == '>' && line[i + 1] == '>')
				buf[p++] = line[++i];

			buf[p++] = '\0';
			in_tok = false;
		}
	}

	if (quote) {
		fprintf(stderr, "esh: syntax error with %c\n", quote);
		n = 0;
	} else if (in_tok) {
		buf[p] = '\0';
	}

	tokens[n] = NULL;
	return tokens;
}
