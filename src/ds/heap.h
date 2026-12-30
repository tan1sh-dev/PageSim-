/*
 * heap.h - Indexed binary heap (Syllabus Unit V: Binary Heap / Priority Queue).
 *
 * Each item has an id (page number) and a two-part key (k1, k2):
 *   - k1 is the priority (next-use time for OPT, use count for LFU/MFU),
 *   - k2 breaks ties: the smaller k2 (the page loaded earliest) wins.
 * A min-heap puts the smallest k1 on top, a max-heap the largest.
 *
 * A hash map from id to array position lets us update or delete any item
 * in O(log n), which a plain heap cannot do.
 */
#ifndef HEAP_H
#define HEAP_H

#include "hashmap.h"

typedef struct {
    int id;
    long long k1;
    long long k2;
} HeapItem;

typedef struct {
    HeapItem *a;
    int size;
    int cap;
    int is_max;
    HashMap *pos; /* id -> index in a[] */
} Heap;

Heap *heap_create(int cap, int is_max);
void heap_free(Heap *h);
int heap_push(Heap *h, int id, long long k1, long long k2);
int heap_top(const Heap *h, HeapItem *out);
int heap_pop(Heap *h, HeapItem *out);
int heap_get(const Heap *h, int id, HeapItem *out);
int heap_update(Heap *h, int id, long long k1, long long k2);
int heap_remove(Heap *h, int id);

#endif
