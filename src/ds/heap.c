#include "heap.h"

#include <stdlib.h>

/* Returns 1 if item a should sit above item b. */
static int above(const Heap *h, const HeapItem *a, const HeapItem *b) {
    if (a->k1 != b->k1) return h->is_max ? a->k1 > b->k1 : a->k1 < b->k1;
    if (a->k2 != b->k2) return a->k2 < b->k2;
    return a->id < b->id;
}

static void place(Heap *h, int i, HeapItem it) {
    h->a[i] = it;
    hm_put(h->pos, it.id, i);
}

static void sift_up(Heap *h, int i) {
    HeapItem it = h->a[i];
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (!above(h, &it, &h->a[parent])) break;
        place(h, i, h->a[parent]);
        i = parent;
    }
    place(h, i, it);
}

static void sift_down(Heap *h, int i) {
    HeapItem it = h->a[i];
    for (;;) {
        int l = 2 * i + 1, r = l + 1, best = i;
        const HeapItem *bestp = &it;
        if (l < h->size && above(h, &h->a[l], bestp)) {
            best = l;
            bestp = &h->a[l];
        }
        if (r < h->size && above(h, &h->a[r], bestp)) best = r;
        if (best == i) break;
        place(h, i, h->a[best]);
        i = best;
    }
    place(h, i, it);
}

Heap *heap_create(int cap, int is_max) {
    Heap *h = malloc(sizeof *h);
    if (!h) return NULL;
    h->cap = cap > 0 ? cap : 1;
    h->a = malloc(sizeof(HeapItem) * (size_t)h->cap);
    h->pos = hm_create(h->cap * 2 + 1, 1);
    if (!h->a || !h->pos) {
        free(h->a);
        hm_free(h->pos);
        free(h);
        return NULL;
    }
    h->size = 0;
    h->is_max = is_max;
    return h;
}

void heap_free(Heap *h) {
    if (!h) return;
    free(h->a);
    hm_free(h->pos);
    free(h);
}

int heap_push(Heap *h, int id, long long k1, long long k2) {
    if (h->size == h->cap || hm_contains(h->pos, id)) return 0;
    HeapItem it = {id, k1, k2};
    h->a[h->size] = it;
    hm_put(h->pos, id, h->size);
    h->size++;
    sift_up(h, h->size - 1);
    return 1;
}

int heap_top(const Heap *h, HeapItem *out) {
    if (h->size == 0) return 0;
    if (out) *out = h->a[0];
    return 1;
}

static void remove_at(Heap *h, int i) {
    hm_remove(h->pos, h->a[i].id);
    h->size--;
    if (i == h->size) return;
    /* Move the last item into the hole, then restore heap order. It can
     * need to go either up or down, so try up first and then sift down
     * from wherever it ended up. */
    int moved = h->a[h->size].id;
    place(h, i, h->a[h->size]);
    sift_up(h, i);
    intptr_t at;
    hm_get(h->pos, moved, &at);
    sift_down(h, (int)at);
}

int heap_pop(Heap *h, HeapItem *out) {
    if (h->size == 0) return 0;
    if (out) *out = h->a[0];
    remove_at(h, 0);
    return 1;
}

int heap_get(const Heap *h, int id, HeapItem *out) {
    intptr_t i;
    if (!hm_get(h->pos, id, &i)) return 0;
    if (out) *out = h->a[i];
    return 1;
}

int heap_update(Heap *h, int id, long long k1, long long k2) {
    intptr_t i;
    if (!hm_get(h->pos, id, &i)) return 0;
    h->a[i].k1 = k1;
    h->a[i].k2 = k2;
    sift_up(h, (int)i);
    hm_get(h->pos, id, &i); /* sift_up may have moved it */
    sift_down(h, (int)i);
    return 1;
}

int heap_remove(Heap *h, int id) {
    intptr_t i;
    if (!hm_get(h->pos, id, &i)) return 0;
    remove_at(h, (int)i);
    return 1;
}
