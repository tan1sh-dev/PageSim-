/*
 * multiprog.h - Multiprogramming and thrashing.
 *
 * Runs d processes (d = 1, 2, ..., max_procs) sharing a fixed number of
 * frames on one CPU and one paging disk, and measures CPU utilisation.
 *
 *   - CPU scheduling: round robin. The ready queue is a circular queue.
 *   - Each memory reference takes 1 time unit of CPU.
 *   - A page fault blocks the process; its request joins the disk queue
 *     (FIFO). The disk serves one request at a time, `disk_time` units each.
 *   - Frame allocation between processes: equal or proportional to size.
 *   - Replacement scope: local (each process replaces only its own frames)
 *     or global (any frame, so one process can steal from another).
 *
 * With few processes the CPU idles while they wait for the disk; adding
 * processes raises utilisation. Once the frames per process drop below the
 * working-set size, almost every reference faults, the disk queue grows
 * and utilisation collapses. That collapse is thrashing.
 */
#ifndef MULTIPROG_H
#define MULTIPROG_H

#include "../core/policy.h"

#define MP_MAX_PROCS 32

typedef struct {
    AlgId alg;
    int total_frames;
    int max_procs;
    int len;          /* references per process */
    int ws;           /* locality size per process */
    int phase;        /* references before a process changes locality */
    double noise;     /* chance of a reference outside the locality */
    double write_p;
    int disk_time;    /* time units to service one fault */
    int quantum;      /* round-robin time slice */
    int global;       /* 1 = global replacement, 0 = local */
    int proportional; /* 1 = proportional allocation, 0 = equal */
    unsigned seed;
} MPConfig;

typedef struct {
    int procs;
    double utilization; /* CPU busy time / total time */
    double disk_util;   /* disk busy time / total time */
    long faults;
    long accesses;
    long time;
    double fault_rate;
    int min_alloc, max_alloc; /* frames per process (local) */
    double wss_demand;        /* sum of average working-set sizes */
} MPPoint;

void mp_default(MPConfig *c);
/* Simulates exactly d processes. Returns 0 if the config is invalid. */
int mp_run(const MPConfig *c, int d, MPPoint *out);
/* Frames given to each of d processes of the given sizes. */
void mp_allocate(int frames, int d, const int *sizes, int proportional, int *alloc);
/* Virtual size (pages) of process p. */
int mp_proc_pages(const MPConfig *c, int p);

#endif
