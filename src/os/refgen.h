/*
 * refgen.h - Reference string generators that model how real programs
 * touch memory.
 *
 *   random   - every page equally likely (no locality: worst case for all)
 *   locality - the program works on a small set of pages ("locality") for
 *              a while, then moves to another one. Real programs behave
 *              like this, and it is why LRU works.
 *   loop     - 0, 1, ..., L-1 repeated. Classic LRU/FIFO worst case when
 *              L is one more than the number of frames.
 */
#ifndef REFGEN_H
#define REFGEN_H

#include "../core/access.h"

typedef enum { GEN_RANDOM, GEN_LOCALITY, GEN_LOOP } GenKind;

typedef struct {
    GenKind kind;
    int n;            /* length */
    int pages;        /* distinct pages the program can touch */
    int ws;           /* locality size (pages) */
    int phase;        /* references before the locality moves */
    double noise;     /* chance of a reference outside the locality */
    double write_p;   /* chance a reference is a write */
    unsigned seed;
} GenConfig;

void gen_default(GenConfig *g);
int gen_kind_from_key(const char *key); /* -1 if unknown */
void gen_refs(const GenConfig *g, Access *out); /* writes g->n entries */

#endif
