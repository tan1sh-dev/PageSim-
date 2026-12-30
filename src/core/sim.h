/*
 * sim.h - Runs one algorithm over a whole reference string, optionally
 * recording every step (frame contents, hit/fault, victim, the policy's
 * internal state) for the step-by-step view.
 */
#ifndef SIM_H
#define SIM_H

#include "../vm/mmu.h"
#include "pager.h"

typedef struct {
    int page, write, hit, slot, victim, writeback;
    int tlb_hit, walk_refs;
    double ns;
    long long addr, offset, phys; /* -1 when not in address mode */
    int *frames;                  /* frame -> page after this step */
    unsigned char *dirty;
    char *state;                  /* policy state after this step */
} Step;

typedef struct {
    AlgId alg;
    int frames, n;
    long faults, hits, writebacks;
    double runtime_ns; /* wall-clock time spent inside the algorithm */
    Step *steps;       /* NULL unless record was requested */
    int *frame_buf;
    unsigned char *dirty_buf;
    /* MMU statistics, valid when an MMU config was given */
    int mmu_on;
    long tlb_hits, tlb_misses, walks, walk_refs;
    double mem_ns_total, fault_ns_total;
    size_t pt_bytes;
    long vpages;
    int pt_level_bits[3];
    int pt_levels;
} SimResult;

/* mmu may be NULL. Returns 1 on success, 0 if the algorithm cannot run
 * (e.g. frames < 1). */
int sim_run(AlgId alg, int frames, const Access *refs, int n, const MmuConfig *mmu, int record,
            SimResult *out);
void sim_result_free(SimResult *r);

#endif
