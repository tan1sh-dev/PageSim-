/*
 * FIFO page replacement - circular queue.
 * A page joins the rear when loaded; the victim is always the front.
 * Hits do not change the order, which is why FIFO suffers Belady's anomaly.
 */
#include <stdlib.h>

#include "../core/policy.h"
#include "../ds/queue.h"

static void on_load(void *st, int page, int t, int write) {
    (void)t; (void)write;
    q_push((Queue *)st, page);
}

static int victim(void *st, int t) {
    (void)t;
    return q_front((Queue *)st);
}

static void on_evict(void *st, int page) {
    (void)page; /* the victim is always the front */
    q_pop((Queue *)st, NULL);
}

static void describe(void *st, SBuf *out) {
    Queue *q = st;
    sb_puts(out, "queue (front -> rear):");
    for (int i = 0; i < q->size; i++) sb_printf(out, " %d", q_at(q, i));
}

static void destroy(void *st) {
    q_free((Queue *)st);
    free(st);
}

Policy *pol_fifo(int frames) {
    Queue *q = malloc(sizeof *q);
    if (!q || !q_init(q, frames)) abort();
    Policy *p = policy_alloc(q);
    p->on_load = on_load;
    p->victim = victim;
    p->on_evict = on_evict;
    p->describe = describe;
    p->destroy = destroy;
    return p;
}
