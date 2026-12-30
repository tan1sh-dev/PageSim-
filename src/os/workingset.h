/*
 * workingset.h - Denning's working-set model.
 *
 * WS(t, delta) = the set of distinct pages referenced in the last `delta`
 * references. A sliding window (deque, Unit III) holds those references and
 * a hash map (Unit V) counts how often each page occurs inside the window,
 * so the window moves in O(1) per reference.
 *
 * If the sum of working-set sizes of all processes is larger than the
 * number of frames, the system will thrash.
 */
#ifndef WORKINGSET_H
#define WORKINGSET_H

#include "../core/access.h"

typedef struct {
    int n;
    int delta;
    int *size;      /* |WS| after each reference */
    int **set;      /* sorted pages in WS after each reference (if requested) */
    int *set_len;
    double avg;
    int max;
} WSResult;

/* Returns 1 on success. If with_sets is 1 the members are recorded too. */
int ws_compute(const Access *refs, int n, int delta, int with_sets, WSResult *out);
void ws_free(WSResult *r);

#endif
