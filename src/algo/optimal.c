/*
 * Optimal (Belady's OPT) page replacement - max-heap keyed on next use.
 *
 * Preprocessing: scan the reference string right to left with a hash map
 * (page -> index of its next occurrence) to fill next_use[t] for every t.
 * O(n) time.
 *
 * Each resident page sits in a max-heap keyed on the position of its next
 * use. The top of the heap is the page needed farthest in the future (or
 * never again), which is exactly the page OPT evicts. A hit updates the
 * page's key in O(log f).
 */
#include <limits.h>
#include <stdlib.h>

#include "../core/policy.h"
#include "../ds/hashmap.h"
#include "../ds/heap.h"

#define NEVER LLONG_MAX

typedef struct {
    Heap *heap;
    long long *next_use;
    int n;
} Opt;

static long long next_at(const Opt *o, int t) {
    return t < o->n ? o->next_use[t] : NEVER;
}

static void on_hit(void *st, int page, int t, int write) {
    (void)write;
    Opt *o = st;
    HeapItem it;
    heap_get(o->heap, page, &it);
    heap_update(o->heap, page, next_at(o, t), it.k2);
}

static void on_load(void *st, int page, int t, int write) {
    (void)write;
    Opt *o = st;
    heap_push(o->heap, page, next_at(o, t), t);
}

static int victim(void *st, int t) {
    (void)t;
    HeapItem it;
    heap_top(((Opt *)st)->heap, &it);
    return it.id;
}

static void on_evict(void *st, int page) { heap_remove(((Opt *)st)->heap, page); }

static void describe(void *st, SBuf *out) {
    Opt *o = st;
    sb_puts(out, "next use:");
    for (int i = 0; i < o->heap->size; i++) {
        const HeapItem *it = &o->heap->a[i];
        if (it->k1 == NEVER) sb_printf(out, " %d@never", it->id);
        else sb_printf(out, " %d@t%lld", it->id, it->k1 + 1);
    }
    HeapItem top;
    if (heap_top(o->heap, &top)) sb_printf(out, " | heap top: %d", top.id);
}

static void destroy(void *st) {
    Opt *o = st;
    heap_free(o->heap);
    free(o->next_use);
    free(o);
}

Policy *pol_opt(int frames, const Access *future, int n) {
    Opt *o = malloc(sizeof *o);
    if (!o) abort();
    o->heap = heap_create(frames, 1);
    o->n = n;
    o->next_use = malloc(sizeof(long long) * (size_t)(n > 0 ? n : 1));
    if (!o->heap || !o->next_use) abort();

    HashMap *seen = hm_create(64, 1); /* page -> next index it appears at */
    for (int t = n - 1; t >= 0; t--) {
        intptr_t nxt;
        o->next_use[t] = hm_get(seen, future[t].page, &nxt) ? (long long)nxt : NEVER;
        hm_put(seen, future[t].page, t);
    }
    hm_free(seen);

    Policy *p = policy_alloc(o);
    p->on_hit = on_hit;
    p->on_load = on_load;
    p->victim = victim;
    p->on_evict = on_evict;
    p->describe = describe;
    p->destroy = destroy;
    return p;
}
