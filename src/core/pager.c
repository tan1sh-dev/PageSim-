#include "pager.h"

#include <stdlib.h>
#include <string.h>

Pager *pager_create(AlgId alg, int frames, const Access *future, int n) {
    if (frames < 1) return NULL;
    Policy *pol = policy_create(alg, frames, future, n);
    if (!pol) return NULL;
    Pager *pg = calloc(1, sizeof *pg);
    if (!pg) abort();
    pg->frames = frames;
    pg->alg = alg;
    pg->pol = pol;
    pg->where = hm_create(frames * 2 + 1, 1);
    pg->slot_page = malloc(sizeof(int) * (size_t)frames);
    pg->slot_dirty = calloc((size_t)frames, 1);
    if (!pg->where || !pg->slot_page || !pg->slot_dirty) abort();
    for (int i = 0; i < frames; i++) pg->slot_page[i] = -1;
    return pg;
}

void pager_free(Pager *pg) {
    if (!pg) return;
    policy_free(pg->pol);
    hm_free(pg->where);
    free(pg->slot_page);
    free(pg->slot_dirty);
    free(pg);
}

int pager_lookup(const Pager *pg, int page) {
    intptr_t slot;
    return hm_get(pg->where, page, &slot) ? (int)slot : -1;
}

int pager_access(Pager *pg, int page, int write, PagerEvent *ev) {
    PagerEvent e = {0, -1, -1, 0};
    int t = pg->t++;
    intptr_t slot;

    if (hm_get(pg->where, page, &slot)) {
        e.hit = 1;
        e.slot = (int)slot;
        if (write) pg->slot_dirty[slot] = 1;
        pg->pol->on_hit(pg->pol->st, page, t, write);
        pg->hits++;
    } else {
        pg->faults++;
        if (pg->used < pg->frames) {
            slot = pg->used++; /* free frame available */
        } else {
            int v = pg->pol->victim(pg->pol->st, t);
            hm_get(pg->where, v, &slot);
            e.victim = v;
            e.writeback = pg->slot_dirty[slot];
            if (e.writeback) pg->writebacks++;
            pg->pol->on_evict(pg->pol->st, v);
            hm_remove(pg->where, v);
        }
        e.slot = (int)slot;
        pg->slot_page[slot] = page;
        pg->slot_dirty[slot] = (unsigned char)(write ? 1 : 0);
        hm_put(pg->where, page, slot);
        pg->pol->on_load(pg->pol->st, page, t, write);
    }
    if (ev) *ev = e;
    return e.hit;
}
