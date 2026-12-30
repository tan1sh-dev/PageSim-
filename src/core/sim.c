#include "sim.h"

#include <stdlib.h>
#include <string.h>

#include "../util/timer.h"

int sim_run(AlgId alg, int frames, const Access *refs, int n, const MmuConfig *mcfg, int record,
            SimResult *out) {
    memset(out, 0, sizeof *out);
    out->alg = alg;
    out->frames = frames;
    out->n = n;

    Pager *pg = pager_create(alg, frames, refs, n);
    if (!pg) return 0;
    Mmu *mmu = mcfg ? mmu_create(mcfg, frames) : NULL;

    if (record) {
        out->steps = calloc((size_t)n, sizeof(Step));
        out->frame_buf = malloc(sizeof(int) * (size_t)n * (size_t)frames);
        out->dirty_buf = malloc((size_t)n * (size_t)frames);
        if (!out->steps || !out->frame_buf || !out->dirty_buf) abort();
    }

    SBuf state;
    if (record) sb_init(&state);

    double start = now_ns();
    for (int i = 0; i < n; i++) {
        PagerEvent ev;
        MmuTrace tr = {0, 0, 0};
        if (mmu) mmu_access(mmu, pg, refs[i].page, refs[i].write, &ev, &tr);
        else pager_access(pg, refs[i].page, refs[i].write, &ev);

        if (!record) continue;
        Step *s = &out->steps[i];
        s->page = refs[i].page;
        s->write = refs[i].write;
        s->hit = ev.hit;
        s->slot = ev.slot;
        s->victim = ev.victim;
        s->writeback = ev.writeback;
        s->tlb_hit = tr.tlb_hit;
        s->walk_refs = tr.walk_refs;
        s->ns = tr.ns;
        if (refs[i].addr >= 0 && mcfg) {
            s->addr = refs[i].addr;
            s->offset = refs[i].addr % mcfg->page_size;
            s->phys = (long long)ev.slot * mcfg->page_size + s->offset;
        } else {
            s->addr = s->offset = s->phys = -1;
        }
        s->frames = out->frame_buf + (size_t)i * (size_t)frames;
        s->dirty = out->dirty_buf + (size_t)i * (size_t)frames;
        memcpy(s->frames, pg->slot_page, sizeof(int) * (size_t)frames);
        memcpy(s->dirty, pg->slot_dirty, (size_t)frames);
        sb_reset(&state);
        pg->pol->describe(pg->pol->st, &state);
        s->state = sb_strdup(&state);
    }
    out->runtime_ns = now_ns() - start;

    out->faults = pg->faults;
    out->hits = pg->hits;
    out->writebacks = pg->writebacks;
    if (mmu) {
        out->mmu_on = 1;
        out->tlb_hits = mmu->tlb_hits;
        out->tlb_misses = mmu->tlb_misses;
        out->walks = mmu->walks;
        out->walk_refs = mmu->walk_refs;
        out->mem_ns_total = mmu->mem_ns_total;
        out->fault_ns_total = mmu->fault_ns_total;
        out->pt_bytes = pt_bytes(mmu->pt);
        out->vpages = mmu->vpages;
        out->pt_levels = pt_levels(mmu->pt);
        pt_level_bits(mmu->pt, out->pt_level_bits, 3);
    }

    if (record) sb_free(&state);
    mmu_free(mmu);
    pager_free(pg);
    return 1;
}

void sim_result_free(SimResult *r) {
    if (r->steps) {
        for (int i = 0; i < r->n; i++) free(r->steps[i].state);
    }
    free(r->steps);
    free(r->frame_buf);
    free(r->dirty_buf);
    memset(r, 0, sizeof *r);
}
