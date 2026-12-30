/*
 * lru_cache.h - O(1) LRU cache: hash map (key -> list node) + doubly
 * linked list ordered by recency (Syllabus Units I and V).
 *
 * Used twice: as the LRU page-replacement policy and as the TLB.
 */
#ifndef LRU_CACHE_H
#define LRU_CACHE_H

#include <stdint.h>

#include "dlist.h"
#include "hashmap.h"

typedef struct {
    HashMap *map;
    DList list;
    int cap;
} LRUCache;

LRUCache *lru_create(int cap);
void lru_free(LRUCache *c);
int lru_get(LRUCache *c, int key, intptr_t *val); /* hit marks key as most recent */
int lru_touch(LRUCache *c, int key);
/* Inserts or updates key. If the cache was full, evicts the least recently
 * used key, stores it in *evicted and returns 1. */
int lru_put(LRUCache *c, int key, intptr_t val, int *evicted);
int lru_remove(LRUCache *c, int key);
int lru_oldest(const LRUCache *c); /* least recently used key, -1 if empty */
int lru_size(const LRUCache *c);

#endif
