#include "analysis.h"

#include <stdlib.h>
#include <string.h>

#include "../os/refgen.h"
#include "sim.h"

void belady_run(const Access *refs, int n, int max_frames, BeladyResult *out) {
    memset(out, 0, sizeof *out);
    if (max_frames > BELADY_MAX_FRAMES) max_frames = BELADY_MAX_FRAMES;
    out->max_frames = max_frames;
    for (int a = 0; a < ALG_COUNT; a++) {
        for (int f = 1; f <= max_frames; f++) {
            SimResult r;
            sim_run((AlgId)a, f, refs, n, NULL, 0, &r);
            out->faults[a][f] = r.faults;
            sim_result_free(&r);
            if (f > 1 && out->faults[a][f] > out->faults[a][f - 1]) out->anomalies[a]++;
        }
    }
}

void bench_run(int n, unsigned seed, BenchResult *out) {
    static const int sizes[BENCH_SIZES] = {8, 16, 32, 64, 128, 256, 512};
    memset(out, 0, sizeof *out);
    out->n = n;
    Access *refs = malloc(sizeof(Access) * (size_t)n);
    if (!refs) abort();
    for (int s = 0; s < BENCH_SIZES; s++) {
        int f = sizes[s];
        out->frames[s] = f;
        GenConfig g;
        gen_default(&g);
        g.kind = GEN_LOCALITY; /* mostly hits, so the per-hit cost dominates */
        g.n = n;
        g.pages = f * 2;
        g.ws = f;
        g.phase = n / 4 > 0 ? n / 4 : 1;
        g.noise = 0.05;
        g.seed = seed + (unsigned)s;
        gen_refs(&g, refs);
        for (int a = 0; a < ALG_COUNT; a++) {
            SimResult r;
            sim_run((AlgId)a, f, refs, n, NULL, 0, &r);
            out->ns_per_ref[s][a] = r.runtime_ns / n;
            sim_result_free(&r);
        }
    }
    free(refs);
}
