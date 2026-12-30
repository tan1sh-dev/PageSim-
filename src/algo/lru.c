/*
 * LRU, O(1) implementation: hash map (page -> list node) + doubly linked
 * list ordered from most to least recently used. The tail is the victim.
 */
#include <stdlib.h>

#include "../core/policy.h"
#include "../ds/lru_cache.h"

static void on_hit(void *st, int page, int t, int write) {
    (void)t; (void)write;
    lru_touch((LRUCache *)st, page);
}

static void on_load(void *st, int page, int t, int write) {
    (void)t; (void)write;
    lru_put((LRUCache *)st, page, 0, NULL);
}

static int victim(void *st, int t) {
    (void)t;
    return lru_oldest((LRUCache *)st);
}

static void on_evict(void *st, int page) { lru_remove((LRUCache *)st, page); }

static void describe(void *st, SBuf *out) {
    LRUCache *c = st;
    sb_puts(out, "list (MRU -> LRU):");
    for (DNode *n = c->list.head; n; n = n->next) sb_printf(out, " %d", n->key);
}

static void destroy(void *st) { lru_free((LRUCache *)st); }

Policy *pol_lru(int frames) {
    /* Capacity 0 = unbounded: the pager evicts before it loads, so the
     * cache never has to evict on its own. */
    (void)frames;
    LRUCache *c = lru_create(0);
    if (!c) abort();
    Policy *p = policy_alloc(c);
    p->on_hit = on_hit;
    p->on_load = on_load;
    p->victim = victim;
    p->on_evict = on_evict;
    p->describe = describe;
    p->destroy = destroy;
    return p;
}
