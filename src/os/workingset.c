#include "workingset.h"

#include <stdlib.h>
#include <string.h>

#include "../ds/deque.h"
#include "../ds/hashmap.h"

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

int ws_compute(const Access *refs, int n, int delta, int with_sets, WSResult *out) {
    memset(out, 0, sizeof *out);
    if (n < 1 || delta < 1) return 0;
    out->n = n;
    out->delta = delta;
    out->size = malloc(sizeof(int) * (size_t)n);
    if (!out->size) abort();
    if (with_sets) {
        out->set = calloc((size_t)n, sizeof(int *));
        out->set_len = calloc((size_t)n, sizeof(int));
        if (!out->set || !out->set_len) abort();
    }

    Deque window;
    if (!dq_init(&window, delta)) abort();
    HashMap *count = hm_create(delta * 2 + 1, 1); /* page -> occurrences in window */
    long total = 0;

    for (int t = 0; t < n; t++) {
        if (window.size == delta) { /* oldest reference leaves the window */
            int old;
            dq_pop_front(&window, &old);
            intptr_t c;
            hm_get(count, old, &c);
            if (c == 1) hm_remove(count, old);
            else hm_put(count, old, c - 1);
        }
        int page = refs[t].page;
        dq_push_back(&window, page);
        intptr_t c = 0;
        hm_get(count, page, &c);
        hm_put(count, page, c + 1);

        out->size[t] = count->size;
        total += count->size;
        if (count->size > out->max) out->max = count->size;

        if (with_sets) {
            int *members = malloc(sizeof(int) * (size_t)(count->size ? count->size : 1));
            if (!members) abort();
            int k = 0;
            for (int b = 0; b < count->nbuckets; b++)
                for (HMNode *nd = count->buckets[b]; nd; nd = nd->next) members[k++] = nd->key;
            qsort(members, (size_t)k, sizeof(int), cmp_int);
            out->set[t] = members;
            out->set_len[t] = k;
        }
    }
    out->avg = (double)total / n;

    dq_free(&window);
    hm_free(count);
    return 1;
}

void ws_free(WSResult *r) {
    if (r->set) {
        for (int t = 0; t < r->n; t++) free(r->set[t]);
    }
    free(r->set);
    free(r->set_len);
    free(r->size);
    memset(r, 0, sizeof *r);
}
