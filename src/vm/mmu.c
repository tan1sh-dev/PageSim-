#include "mmu.h"

#include <stdlib.h>

void mmu_default_config(MmuConfig *c) {
    c->pt = PT_MULTI;
    c->levels = 2;
    c->buckets = 8;
    c->tlb_size = 4;
    c->page_size = 4096;
    c->va_bits = 20;
    c->tlb_ns = 10;
    c->mem_ns = 100;
    c->fault_ns = 8e6; /* 8 ms */
}

Mmu *mmu_create(const MmuConfig *c, int frames) {
    Mmu *m = calloc(1, sizeof *m);
    if (!m) abort();
    m->cfg = *c;
    m->vpages = (long)((1LL << c->va_bits) / c->page_size);
    m->pt = pt_create(c->pt, m->vpages, frames, c->levels, c->buckets);
    m->tlb = c->tlb_size > 0 ? lru_create(c->tlb_size) : NULL;
    if (!m->pt || (c->tlb_size > 0 && !m->tlb)) abort();
    return m;
}

void mmu_free(Mmu *m) {
    if (!m) return;
    pt_free(m->pt);
    lru_free(m->tlb);
    free(m);
}

int mmu_access(Mmu *m, Pager *pg, int page, int write, PagerEvent *ev, MmuTrace *tr) {
    MmuTrace t = {0, 0, 0};
    intptr_t cached;

    if (m->tlb) {
        t.ns += m->cfg.tlb_ns;
        t.tlb_hit = lru_get(m->tlb, page, &cached);
        if (t.tlb_hit) m->tlb_hits++;
        else m->tlb_misses++;
    }
    if (!t.tlb_hit) {
        pt_lookup(m->pt, page, NULL, &t.walk_refs);
        m->walks++;
        m->walk_refs += t.walk_refs;
        t.ns += t.walk_refs * m->cfg.mem_ns;
    }

    PagerEvent e;
    pager_access(pg, page, write, &e);

    double disk = 0;
    if (!e.hit) {
        disk += m->cfg.fault_ns;
        if (e.writeback) disk += m->cfg.fault_ns; /* dirty victim written out first */
        if (e.victim >= 0) {
            pt_unmap(m->pt, e.victim);
            if (m->tlb) lru_remove(m->tlb, e.victim); /* TLB shootdown */
        }
        pt_map(m->pt, page, e.slot);
    }
    if (m->tlb && !t.tlb_hit) lru_put(m->tlb, page, e.slot, NULL);

    t.ns += m->cfg.mem_ns; /* the access itself */
    m->mem_ns_total += t.ns;
    m->fault_ns_total += disk;
    t.ns += disk;

    if (ev) *ev = e;
    if (tr) *tr = t;
    return e.hit;
}
