/*
 * Clock (second chance) and Enhanced second chance - circular linked list.
 *
 * Frames form a circle with a hand pointing at the oldest page. Every
 * access sets the page's reference bit (as the MMU hardware would).
 *
 * Clock: while the hand points at a page with ref = 1, clear the bit and
 * move on (the page gets a second chance). Evict the first page with ref = 0.
 *
 * Enhanced: classify pages by (ref, mod):
 *   (0,0) not used, clean  - best victim
 *   (0,1) not used, dirty  - needs a write-back first
 *   (1,0) used, clean
 *   (1,1) used, dirty      - worst victim
 * Pass 1 looks for (0,0) without touching bits. Pass 2 looks for (0,1)
 * and clears ref bits as it goes. If both fail, repeat (now every ref = 0).
 *
 * The new page takes the victim's place in the circle and the hand moves
 * one step past it.
 */
#include <stdlib.h>

#include "../core/policy.h"
#include "../ds/clist.h"
#include "../ds/hashmap.h"

typedef struct {
    CList ring;
    HashMap *where;   /* page -> CNode* */
    CNode *pending;   /* frame freed by the last eviction */
    int enhanced;
} Clock;

static void on_hit(void *st, int page, int t, int write) {
    (void)t;
    Clock *c = st;
    intptr_t p;
    if (!hm_get(c->where, page, &p)) return;
    CNode *n = (CNode *)p;
    n->ref = 1;
    if (write) n->mod = 1;
}

static void on_load(void *st, int page, int t, int write) {
    (void)t;
    Clock *c = st;
    CNode *n;
    if (c->pending) {
        n = c->pending;
        c->pending = NULL;
        n->page = page;
        cl_advance(&c->ring); /* hand moves past the frame just filled */
    } else {
        n = cl_insert_behind_hand(&c->ring, page);
    }
    n->ref = 1;
    n->mod = (unsigned char)(write ? 1 : 0);
    hm_put(c->where, page, (intptr_t)n);
}

static int victim_clock(void *st, int t) {
    (void)t;
    Clock *c = st;
    while (c->ring.hand->ref) {
        c->ring.hand->ref = 0; /* second chance */
        cl_advance(&c->ring);
    }
    c->pending = c->ring.hand;
    return c->ring.hand->page;
}

static int victim_enhanced(void *st, int t) {
    (void)t;
    Clock *c = st;
    for (;;) {
        for (int i = 0; i < c->ring.size; i++) { /* pass 1: (0,0) */
            CNode *h = c->ring.hand;
            if (!h->ref && !h->mod) {
                c->pending = h;
                return h->page;
            }
            cl_advance(&c->ring);
        }
        for (int i = 0; i < c->ring.size; i++) { /* pass 2: (0,1), clearing ref */
            CNode *h = c->ring.hand;
            if (!h->ref && h->mod) {
                c->pending = h;
                return h->page;
            }
            h->ref = 0;
            cl_advance(&c->ring);
        }
    }
}

static void on_evict(void *st, int page) { hm_remove(((Clock *)st)->where, page); }

static void describe(void *st, SBuf *out) {
    Clock *c = st;
    if (!c->ring.hand) {
        sb_puts(out, "circle: empty");
        return;
    }
    sb_puts(out, "circle from hand:");
    CNode *n = c->ring.hand;
    do {
        if (c->enhanced) sb_printf(out, " %d(%d,%d)", n->page, n->ref, n->mod);
        else sb_printf(out, " %d(r=%d)", n->page, n->ref);
        n = n->next;
    } while (n != c->ring.hand);
}

static void destroy(void *st) {
    Clock *c = st;
    cl_free(&c->ring);
    hm_free(c->where);
    free(c);
}

static Policy *make(int frames, int enhanced) {
    Clock *c = malloc(sizeof *c);
    if (!c) abort();
    cl_init(&c->ring);
    c->where = hm_create(frames * 2 + 1, 1);
    c->pending = NULL;
    c->enhanced = enhanced;
    Policy *p = policy_alloc(c);
    p->on_hit = on_hit;
    p->on_load = on_load;
    p->victim = enhanced ? victim_enhanced : victim_clock;
    p->on_evict = on_evict;
    p->describe = describe;
    p->destroy = destroy;
    return p;
}

Policy *pol_clock(int frames) { return make(frames, 0); }
Policy *pol_eclock(int frames) { return make(frames, 1); }
