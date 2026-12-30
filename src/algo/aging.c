/*
 * Aging (NFU with aging) - array of 8-bit shift registers.
 *
 * Every resident page has an 8-bit counter and a reference bit. On every
 * clock tick (here: every memory reference) each counter shifts right by
 * one and the page's reference bit enters as the new leftmost bit:
 *     counter = (counter >> 1) | (R << 7);  R = 0
 * A page used recently has high bits set, so the page with the smallest
 * counter is the best LRU guess. Ties go to the page loaded first.
 * Only 8 ticks of history are kept, so it only approximates LRU.
 */
#include <stdlib.h>

#include "../core/policy.h"

typedef struct {
    int frames, used;
    int *page;
    unsigned char *counter;
    unsigned char *ref;
    int *loaded_at;
} Aging;

static int index_of(const Aging *a, int page) {
    for (int i = 0; i < a->used; i++)
        if (a->page[i] == page) return i;
    return -1;
}

static void tick(Aging *a) {
    for (int i = 0; i < a->used; i++) {
        a->counter[i] = (unsigned char)((a->counter[i] >> 1) | (a->ref[i] << 7));
        a->ref[i] = 0;
    }
}

static void on_hit(void *st, int page, int t, int write) {
    (void)t; (void)write;
    Aging *a = st;
    int i = index_of(a, page);
    if (i >= 0) a->ref[i] = 1;
    tick(a);
}

static void on_load(void *st, int page, int t, int write) {
    (void)write;
    Aging *a = st;
    int i = a->used++;
    a->page[i] = page;
    a->counter[i] = 0;
    a->ref[i] = 1;
    a->loaded_at[i] = t;
    tick(a);
}

static int victim(void *st, int t) {
    (void)t;
    Aging *a = st;
    int best = 0;
    for (int i = 1; i < a->used; i++) {
        if (a->counter[i] < a->counter[best] ||
            (a->counter[i] == a->counter[best] && a->loaded_at[i] < a->loaded_at[best]))
            best = i;
    }
    return a->page[best];
}

static void on_evict(void *st, int page) {
    Aging *a = st;
    int i = index_of(a, page);
    if (i < 0) return;
    int last = --a->used; /* move the last entry into the hole */
    a->page[i] = a->page[last];
    a->counter[i] = a->counter[last];
    a->ref[i] = a->ref[last];
    a->loaded_at[i] = a->loaded_at[last];
}

static void describe(void *st, SBuf *out) {
    Aging *a = st;
    sb_puts(out, "counters:");
    for (int i = 0; i < a->used; i++) {
        sb_printf(out, " %d:", a->page[i]);
        for (int b = 7; b >= 0; b--) sb_putc(out, (char)('0' + ((a->counter[i] >> b) & 1)));
    }
}

static void destroy(void *st) {
    Aging *a = st;
    free(a->page);
    free(a->counter);
    free(a->ref);
    free(a->loaded_at);
    free(a);
}

Policy *pol_aging(int frames) {
    Aging *a = malloc(sizeof *a);
    if (!a) abort();
    a->frames = frames;
    a->used = 0;
    a->page = malloc(sizeof(int) * (size_t)frames);
    a->counter = calloc((size_t)frames, 1);
    a->ref = calloc((size_t)frames, 1);
    a->loaded_at = malloc(sizeof(int) * (size_t)frames);
    if (!a->page || !a->counter || !a->ref || !a->loaded_at) abort();
    Policy *p = policy_alloc(a);
    p->on_hit = on_hit;
    p->on_load = on_load;
    p->victim = victim;
    p->on_evict = on_evict;
    p->describe = describe;
    p->destroy = destroy;
    return p;
}
