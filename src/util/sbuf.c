#include "sbuf.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sb_init(SBuf *b) {
    b->cap = 256;
    b->len = 0;
    b->s = malloc(b->cap);
    if (!b->s) abort();
    b->s[0] = '\0';
}

void sb_free(SBuf *b) {
    free(b->s);
    b->s = NULL;
    b->len = b->cap = 0;
}

void sb_reset(SBuf *b) {
    b->len = 0;
    b->s[0] = '\0';
}

static void reserve(SBuf *b, size_t extra) {
    if (b->len + extra + 1 <= b->cap) return;
    size_t ncap = b->cap * 2;
    while (ncap < b->len + extra + 1) ncap *= 2;
    char *ns = realloc(b->s, ncap);
    if (!ns) abort();
    b->s = ns;
    b->cap = ncap;
}

void sb_puts(SBuf *b, const char *str) {
    size_t n = strlen(str);
    reserve(b, n);
    memcpy(b->s + b->len, str, n + 1);
    b->len += n;
}

void sb_putc(SBuf *b, char c) {
    reserve(b, 1);
    b->s[b->len++] = c;
    b->s[b->len] = '\0';
}

void sb_printf(SBuf *b, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0) {
        va_end(ap2);
        return;
    }
    reserve(b, (size_t)n);
    vsnprintf(b->s + b->len, (size_t)n + 1, fmt, ap2);
    va_end(ap2);
    b->len += (size_t)n;
}

void sb_json_str(SBuf *b, const char *str) {
    sb_putc(b, '"');
    for (const unsigned char *p = (const unsigned char *)str; *p; p++) {
        switch (*p) {
        case '"': sb_puts(b, "\\\""); break;
        case '\\': sb_puts(b, "\\\\"); break;
        case '\n': sb_puts(b, "\\n"); break;
        case '\r': sb_puts(b, "\\r"); break;
        case '\t': sb_puts(b, "\\t"); break;
        default:
            if (*p < 0x20) sb_printf(b, "\\u%04x", *p);
            else sb_putc(b, (char)*p);
        }
    }
    sb_putc(b, '"');
}

void sb_json_num(SBuf *b, double v) {
    if (isnan(v) || isinf(v)) sb_puts(b, "null");
    else sb_printf(b, "%.6g", v);
}

char *sb_strdup(const SBuf *b) {
    char *s = malloc(b->len + 1);
    if (!s) abort();
    memcpy(s, b->s, b->len + 1);
    return s;
}
