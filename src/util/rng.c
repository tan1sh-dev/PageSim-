#include "rng.h"

void rng_seed(Rng *r, unsigned seed) { r->state = seed ? seed : 0x9e3779b9u; }

unsigned rng_next(Rng *r) {
    unsigned x = r->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->state = x;
    return x;
}

int rng_int(Rng *r, int n) {
    if (n <= 1) return 0;
    return (int)(rng_next(r) % (unsigned)n);
}

int rng_chance(Rng *r, double p) {
    return (rng_next(r) & 0xffffff) < (unsigned)(p * 16777216.0);
}
