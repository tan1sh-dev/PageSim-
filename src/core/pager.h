/*
 * pager.h - Physical memory: a fixed number of frames plus the
 * page -> frame mapping (a hash map), the dirty bit of each frame, and a
 * replacement policy that picks victims.
 *
 * One call to pager_access() handles one memory reference:
 *   hit   -> tell the policy, set the dirty bit on a write
 *   fault -> use a free frame, or ask the policy for a victim, write the
 *            victim back to disk if its dirty bit is set, then load.
 */
#ifndef PAGER_H
#define PAGER_H

#include "../ds/hashmap.h"
#include "policy.h"

typedef struct {
    int hit;       /* 1 = page was resident */
    int slot;      /* frame now holding the page */
    int victim;    /* evicted page, -1 if none */
    int writeback; /* 1 = victim was dirty and had to be written to disk */
} PagerEvent;

typedef struct {
    int frames;
    int used;
    int t;
    AlgId alg;
    Policy *pol;
    HashMap *where; /* page -> frame */
    int *slot_page; /* frame -> page, -1 if free */
    unsigned char *slot_dirty;
    long faults, hits, writebacks;
} Pager;

/* Returns NULL if alg needs the future (OPT) and none is given. */
Pager *pager_create(AlgId alg, int frames, const Access *future, int n);
void pager_free(Pager *pg);
int pager_access(Pager *pg, int page, int write, PagerEvent *ev);
int pager_lookup(const Pager *pg, int page); /* frame or -1 */

#endif
