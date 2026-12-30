/*
 * hashmap.h - Hash table with separate chaining (Syllabus Unit V: Hashing).
 *
 * Keys are non-negative ints (page numbers), values are intptr_t so the
 * same table can hold either an integer (frame number) or a pointer
 * (a list node). hash(k) = k mod B, collisions go into a linked chain.
 */
#ifndef HASHMAP_H
#define HASHMAP_H

#include <stddef.h>
#include <stdint.h>

typedef struct HMNode {
    int key;
    intptr_t val;
    struct HMNode *next;
} HMNode;

typedef struct {
    HMNode **buckets;
    int nbuckets;
    int size;
    int growable; /* 1: rehash when load factor > 0.75, 0: fixed bucket count */
} HashMap;

HashMap *hm_create(int nbuckets, int growable);
void hm_free(HashMap *m);
void hm_clear(HashMap *m);

int hm_get(const HashMap *m, int key, intptr_t *out);
/* Same as hm_get, but also reports how many chain nodes were visited
 * (at least 1: reading the bucket head is one memory reference). */
int hm_get_probes(const HashMap *m, int key, intptr_t *out, int *probes);
int hm_contains(const HashMap *m, int key);
void hm_put(HashMap *m, int key, intptr_t val);
int hm_remove(HashMap *m, int key);

/* Approximate memory used by the table, for the page-table comparison. */
size_t hm_bytes(const HashMap *m);

#endif
