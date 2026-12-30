/*
 * policy.h - The interface every page-replacement algorithm implements.
 *
 * The pager (pager.c) owns the physical frames and the page -> frame map.
 * A policy only answers one question: "memory is full, which page goes?"
 * To answer it, the policy is told about every hit, load and eviction and
 * keeps whatever bookkeeping structure suits it (queue, stack, heap...).
 *
 * `t` is the index of the current reference (0, 1, 2, ...).
 */
#ifndef POLICY_H
#define POLICY_H

#include "../util/sbuf.h"
#include "access.h"

typedef enum {
    ALG_FIFO,
    ALG_OPT,
    ALG_LRU_STACK,
    ALG_LRU,
    ALG_CLOCK,
    ALG_ECLOCK,
    ALG_LFU,
    ALG_MFU,
    ALG_AGING,
    ALG_COUNT
} AlgId;

typedef struct Policy {
    void *st;
    void (*on_hit)(void *st, int page, int t, int write);
    void (*on_load)(void *st, int page, int t, int write);
    int (*victim)(void *st, int t);
    void (*on_evict)(void *st, int page);
    void (*describe)(void *st, SBuf *out); /* the structure's state, for display */
    void (*destroy)(void *st);
} Policy;

typedef struct {
    const char *key;        /* used in the API and CLI, e.g. "lru" */
    const char *name;       /* human label */
    const char *ds;         /* data structure behind it */
    const char *unit;       /* syllabus unit */
    const char *complexity; /* cost per reference */
    const char *summary;    /* one-line idea */
    int needs_future;       /* OPT needs the whole reference string */
} AlgInfo;

extern const AlgInfo ALG_INFO[ALG_COUNT];
int alg_from_key(const char *key); /* -1 if unknown */

/* Creates the policy for `frames` frames. `future` / `n` are only read by
 * OPT, which must see the whole reference string in advance. */
Policy *policy_create(AlgId alg, int frames, const Access *future, int n);
void policy_free(Policy *p);

/* Constructors, one per file in src/algo/ */
Policy *pol_fifo(int frames);
Policy *pol_opt(int frames, const Access *future, int n);
Policy *pol_lru_stack(int frames);
Policy *pol_lru(int frames);
Policy *pol_clock(int frames);
Policy *pol_eclock(int frames);
Policy *pol_lfu(int frames, int most);
Policy *pol_aging(int frames);

/* Allocates a Policy with all callbacks set to no-ops. */
Policy *policy_alloc(void *st);

#endif
