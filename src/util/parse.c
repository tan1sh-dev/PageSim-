#include "parse.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_sep(char c) {
    return c == ',' || c == ' ' || c == '\t' || c == ';' || c == '\n' || c == '\r';
}

int parse_long(const char *s, long long *out) {
    if (!s || !*s) return 0;
    errno = 0;
    char *end;
    long long v = strtoll(s, &end, 10);
    if (errno || *end != '\0') return 0;
    *out = v;
    return 1;
}

int parse_double(const char *s, double *out) {
    if (!s || !*s) return 0;
    errno = 0;
    char *end;
    double v = strtod(s, &end);
    if (errno || *end != '\0' || v != v) return 0;
    *out = v;
    return 1;
}

int parse_refs(const char *s, int addr_mode, Access *out, int max, int *n,
               char *err, size_t errlen) {
    int count = 0;
    const char *p = s ? s : "";
    long long limit = addr_mode ? 4294967295LL : MAX_PAGE;

    while (*p) {
        while (*p && is_sep(*p)) p++;
        if (!*p) break;

        const char *start = p;
        while (*p && !is_sep(*p)) p++;
        size_t len = (size_t)(p - start);
        char tok[32];
        if (len >= sizeof tok) {
            snprintf(err, errlen, "reference #%d is too long", count + 1);
            return 0;
        }
        memcpy(tok, start, len);
        tok[len] = '\0';

        int write = 0;
        char last = (char)tolower((unsigned char)tok[len - 1]);
        if (len > 1 && (last == 'w' || last == 'r')) {
            /* w and r are not hex digits, so a trailing w/r is always a flag */
            write = last == 'w';
            tok[--len] = '\0';
        }

        int base = 10;
        const char *digits = tok;
        if (len > 2 && tok[0] == '0' && (tok[1] == 'x' || tok[1] == 'X')) {
            base = 16;
            digits = tok + 2;
        }
        if (!*digits) {
            snprintf(err, errlen, "reference #%d (\"%s\") is not a number", count + 1, tok);
            return 0;
        }
        for (const char *d = digits; *d; d++) {
            if (base == 10 ? !isdigit((unsigned char)*d) : !isxdigit((unsigned char)*d)) {
                snprintf(err, errlen, "reference #%d (\"%s\") is not a valid %s", count + 1, tok,
                         addr_mode ? "address" : "page number");
                return 0;
            }
        }
        errno = 0;
        long long v = strtoll(digits, NULL, base);
        if (errno || v < 0 || v > limit) {
            snprintf(err, errlen, "reference #%d (%s) is out of range: %s must be 0 to %lld",
                     count + 1, tok, addr_mode ? "addresses" : "page numbers", limit);
            return 0;
        }
        if (count >= max) {
            snprintf(err, errlen, "too many references: the limit is %d", max);
            return 0;
        }
        out[count].write = write;
        if (addr_mode) {
            out[count].addr = v;
            out[count].page = -1; /* filled in once the page size is known */
        } else {
            out[count].addr = -1;
            out[count].page = (int)v;
        }
        count++;
    }
    if (count == 0) {
        snprintf(err, errlen, "the reference string is empty");
        return 0;
    }
    *n = count;
    return 1;
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int qs_get(const char *query, const char *key, char *out, size_t outlen) {
    if (!query) return 0;
    size_t klen = strlen(key);
    const char *p = query;
    while (*p) {
        const char *amp = strchr(p, '&');
        const char *end = amp ? amp : p + strlen(p);
        const char *eq = memchr(p, '=', (size_t)(end - p));
        const char *kend = eq ? eq : end;
        if ((size_t)(kend - p) == klen && strncmp(p, key, klen) == 0) {
            size_t o = 0;
            const char *v = eq ? eq + 1 : end;
            while (v < end) {
                char c = *v;
                if (c == '+') {
                    c = ' ';
                    v++;
                } else if (c == '%' && v + 2 < end && hexval(v[1]) >= 0 && hexval(v[2]) >= 0) {
                    c = (char)(hexval(v[1]) * 16 + hexval(v[2]));
                    v += 3;
                } else {
                    v++;
                }
                if (o + 1 >= outlen) return -1;
                out[o++] = c;
            }
            out[o] = '\0';
            return 1;
        }
        if (!amp) break;
        p = amp + 1;
    }
    return 0;
}
