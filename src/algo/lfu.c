/*
 * LFU and MFU - indexed binary heap keyed on use count.
 * LFU uses a min-heap (fewest uses on top), MFU a max-heap.
 * Ties go to the page loaded earliest (k2 = load time).
 * The count starts at 1 when a page is loaded and is forgotten on eviction.
 */
#include <stdlib.h>

#include "../core/policy.h"
#include "../ds/heap.h"

static void on_hit(void *st, int page, int t, int write) {
    (void)t; (void)write;
    Heap *h = st;
    HeapItem it;
    if (heap_get(h, page, &it)) heap_update(h, page, it.k1 + 1, it.k2);
}

static void on_load(void *st, int page, int t, int write) {
    (void)write;
    heap_push((Heap *)st, page, 1, t);
}

static int victim(void *st, int t) {
    (void)t;
    HeapItem it;
    heap_top((Heap *)st, &it);
    return it.id;
}

static void on_evict(void *st, int page) { heap_remove((Heap *)st, page); }

static void describe(void *st, SBuf *out) {
    Heap *h = st;
    sb_puts(out, "use counts:");
    for (int i = 0; i < h->size; i++) sb_printf(out, " %d:%lld", h->a[i].id, h->a[i].k1);
    HeapItem top;
    if (heap_top(h, &top)) sb_printf(out, " | heap top: %d", top.id);
}

static void destroy(void *st) { heap_free((Heap *)st); }

Policy *pol_lfu(int frames, int most) {
    Heap *h = heap_create(frames, most);
    if (!h) abort();
    Policy *p = policy_alloc(h);
    p->on_hit = on_hit;
    p->on_load = on_load;
    p->victim = victim;
    p->on_evict = on_evict;
    p->describe = describe;
    p->destroy = destroy;
    return p;
}
