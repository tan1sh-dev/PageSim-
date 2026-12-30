/*
 * sbuf.h - Growable string buffer, used to build JSON responses and the
 * human-readable "state" line of each algorithm.
 */
#ifndef SBUF_H
#define SBUF_H

#include <stddef.h>

typedef struct {
    char *s;
    size_t len;
    size_t cap;
} SBuf;

void sb_init(SBuf *b);
void sb_free(SBuf *b);
void sb_reset(SBuf *b);
void sb_puts(SBuf *b, const char *str);
void sb_putc(SBuf *b, char c);
void sb_printf(SBuf *b, const char *fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
void sb_json_str(SBuf *b, const char *str); /* quoted and escaped */
void sb_json_num(SBuf *b, double v);        /* null for NaN/inf */
char *sb_strdup(const SBuf *b);

#endif
