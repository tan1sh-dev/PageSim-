/*
 * LRU, stack implementation (the version in OS textbooks).
 * On every reference the page is removed from wherever it is in the stack
 * and pushed on top. The bottom is the least recently used page.
 * Finding and removing the page is O(f) for f frames.
 */
#include <stdlib.h>

#include "../core/policy.h"
#include "../ds/stack.h"

static void on_hit(void *st, int page, int t, int write) {
    (void)t; (void)write;
    Stack *s = st;
    st_remove_at(s, st_find(s, page));
    st_push(s, page);
}

static void on_load(void *st, int page, int t, int write) {
    (void)t; (void)write;
    st_push((Stack *)st, page);
}

static int victim(void *st, int t) {
    (void)t;
    return st_at((Stack *)st, 0);
}

static void on_evict(void *st, int page) {
    Stack *s = st;
    st_remove_at(s, st_find(s, page));
}

static void describe(void *st, SBuf *out) {
    Stack *s = st;
    sb_puts(out, "stack (top -> bottom):");
    for (int i = s->size - 1; i >= 0; i--) sb_printf(out, " %d", st_at(s, i));
}

static void destroy(void *st) {
    st_free((Stack *)st);
    free(st);
}

Policy *pol_lru_stack(int frames) {
    Stack *s = malloc(sizeof *s);
    if (!s || !st_init(s, frames)) abort();
    Policy *p = policy_alloc(s);
    p->on_hit = on_hit;
    p->on_load = on_load;
    p->victim = victim;
    p->on_evict = on_evict;
    p->describe = describe;
    p->destroy = destroy;
    return p;
}
