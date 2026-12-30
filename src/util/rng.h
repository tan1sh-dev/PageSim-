/*
 * rng.h - Small deterministic random number generator (xorshift32), so the
 * same seed always produces the same reference string on every machine.
 */
#ifndef RNG_H
#define RNG_H

typedef struct {
    unsigned state;
} Rng;

void rng_seed(Rng *r, unsigned seed);
unsigned rng_next(Rng *r);
int rng_int(Rng *r, int n);      /* uniform in [0, n) */
int rng_chance(Rng *r, double p); /* 1 with probability p */

#endif
