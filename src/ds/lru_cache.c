#include "lru_cache.h"

#include <stdlib.h>

LRUCache *lru_create(int cap) {
    LRUCache *c = malloc(sizeof *c);
    if (!c) return NULL;
    c->map = hm_create(cap * 2 + 1, 1);
    if (!c->map) {
        free(c);
        return NULL;
    }
    dl_init(&c->list);
    c->cap = cap;
    return c;
}

void lru_free(LRUCache *c) {
    if (!c) return;
    hm_free(c->map);
    dl_free(&c->list);
    free(c);
}

int lru_get(LRUCache *c, int key, intptr_t *val) {
    intptr_t p;
    if (!hm_get(c->map, key, &p)) return 0;
    DNode *n = (DNode *)p;
    dl_move_front(&c->list, n);
    if (val) *val = n->val;
    return 1;
}

int lru_touch(LRUCache *c, int key) { return lru_get(c, key, NULL); }

int lru_put(LRUCache *c, int key, intptr_t val, int *evicted) {
    intptr_t p;
    if (hm_get(c->map, key, &p)) {
        DNode *n = (DNode *)p;
        n->val = val;
        dl_move_front(&c->list, n);
        return 0;
    }
    int did_evict = 0;
    if (c->cap > 0 && c->list.size >= c->cap) {
        DNode *old = c->list.tail;
        if (evicted) *evicted = old->key;
        hm_remove(c->map, old->key);
        dl_unlink(&c->list, old);
        free(old);
        did_evict = 1;
    }
    DNode *n = dl_push_front(&c->list, key, val);
    hm_put(c->map, key, (intptr_t)n);
    return did_evict;
}

int lru_remove(LRUCache *c, int key) {
    intptr_t p;
    if (!hm_get(c->map, key, &p)) return 0;
    DNode *n = (DNode *)p;
    hm_remove(c->map, key);
    dl_unlink(&c->list, n);
    free(n);
    return 1;
}

int lru_oldest(const LRUCache *c) { return c->list.tail ? c->list.tail->key : -1; }

int lru_size(const LRUCache *c) { return c->list.size; }
