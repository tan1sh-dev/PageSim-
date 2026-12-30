#include "refgen.h"

#include <string.h>

#include "../util/rng.h"

void gen_default(GenConfig *g) {
    g->kind = GEN_LOCALITY;
    g->n = 30;
    g->pages = 10;
    g->ws = 4;
    g->phase = 10;
    g->noise = 0.1;
    g->write_p = 0.0;
    g->seed = 42;
}

int gen_kind_from_key(const char *key) {
    if (!key) return -1;
    if (strcmp(key, "random") == 0) return GEN_RANDOM;
    if (strcmp(key, "locality") == 0) return GEN_LOCALITY;
    if (strcmp(key, "loop") == 0) return GEN_LOOP;
    return -1;
}

void gen_refs(const GenConfig *g, Access *out) {
    Rng r;
    rng_seed(&r, g->seed);
    int pages = g->pages > 0 ? g->pages : 1;
    int ws = g->ws > 0 ? (g->ws < pages ? g->ws : pages) : 1;
    int phase = g->phase > 0 ? g->phase : 1;
    int base = 0;

    for (int i = 0; i < g->n; i++) {
        int page;
        switch (g->kind) {
        case GEN_RANDOM:
            page = rng_int(&r, pages);
            break;
        case GEN_LOOP:
            page = i % pages;
            break;
        case GEN_LOCALITY:
        default:
            if (i > 0 && i % phase == 0) base = rng_int(&r, pages); /* locality moves */
            if (rng_chance(&r, g->noise)) page = rng_int(&r, pages);
            else page = (base + rng_int(&r, ws)) % pages;
            break;
        }
        out[i].page = page;
        out[i].write = rng_chance(&r, g->write_p);
        out[i].addr = -1;
    }
}
