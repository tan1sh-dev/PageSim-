/*
 * analysis.h - Experiments built on top of the simulator.
 *
 * Belady's anomaly: for FIFO, giving a process MORE frames can cause MORE
 * page faults. LRU and OPT are "stack algorithms" (the pages held with f
 * frames are always a subset of those held with f + 1), so their fault
 * count never goes up when frames are added.
 *
 * Benchmark: measures the real cost per reference of each implementation
 * as the number of frames grows, showing O(f) vs O(log f) vs O(1).
 */
#ifndef ANALYSIS_H
#define ANALYSIS_H

#include "policy.h"

#define BELADY_MAX_FRAMES 32

typedef struct {
    int max_frames;
    long faults[ALG_COUNT][BELADY_MAX_FRAMES + 1]; /* faults[alg][f], f >= 1 */
    int anomalies[ALG_COUNT];                      /* how many f -> f+1 increases */
} BeladyResult;

void belady_run(const Access *refs, int n, int max_frames, BeladyResult *out);

#define BENCH_SIZES 7

typedef struct {
    int frames[BENCH_SIZES];
    double ns_per_ref[BENCH_SIZES][ALG_COUNT];
    int n;
} BenchResult;

void bench_run(int n, unsigned seed, BenchResult *out);

#endif
