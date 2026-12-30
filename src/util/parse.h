/*
 * parse.h - Input parsing: reference strings and URL query strings.
 * Every parser rejects malformed input with a readable message instead of
 * guessing, so the API can answer 400 Bad Request.
 */
#ifndef PARSE_H
#define PARSE_H

#include <stddef.h>

#include "../core/access.h"

/*
 * Parses "7, 0, 1w 2 0x1F" style input. Separators: comma, space, tab,
 * semicolon, newline. A trailing 'w' marks a write, a trailing 'r' a read.
 * Values may be decimal or 0x-prefixed hex.
 *   addr_mode = 0: values are page numbers in [0, MAX_PAGE]
 *   addr_mode = 1: values are logical addresses in [0, 2^32 - 1]
 * Returns 1 on success. On failure returns 0 and writes a message to err.
 */
int parse_refs(const char *s, int addr_mode, Access *out, int max, int *n,
               char *err, size_t errlen);

/* Copies the URL-decoded value of `key` from a query string into out.
 * Returns 1 if the key is present (even with an empty value), else 0.
 * Returns -1 if the value does not fit in outlen. */
int qs_get(const char *query, const char *key, char *out, size_t outlen);

/* Strict number parsing: the whole string must be a number. */
int parse_long(const char *s, long long *out);
int parse_double(const char *s, double *out);

#endif
