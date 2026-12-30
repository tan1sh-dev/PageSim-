#include "hashmap.h"

#include <stdlib.h>

static unsigned bucket_of(int key, int nbuckets) {
    return (unsigned)key % (unsigned)nbuckets;
}

HashMap *hm_create(int nbuckets, int growable) {
    HashMap *m = malloc(sizeof *m);
    if (!m) return NULL;
    if (nbuckets < 1) nbuckets = 1;
    m->buckets = calloc((size_t)nbuckets, sizeof *m->buckets);
    if (!m->buckets) {
        free(m);
        return NULL;
    }
    m->nbuckets = nbuckets;
    m->size = 0;
    m->growable = growable;
    return m;
}

void hm_clear(HashMap *m) {
    for (int i = 0; i < m->nbuckets; i++) {
        HMNode *n = m->buckets[i];
        while (n) {
            HMNode *next = n->next;
            free(n);
            n = next;
        }
        m->buckets[i] = NULL;
    }
    m->size = 0;
}

void hm_free(HashMap *m) {
    if (!m) return;
    hm_clear(m);
    free(m->buckets);
    free(m);
}

int hm_get_probes(const HashMap *m, int key, intptr_t *out, int *probes) {
    int visited = 1; /* reading the bucket head */
    for (HMNode *n = m->buckets[bucket_of(key, m->nbuckets)]; n; n = n->next) {
        if (n->key == key) {
            if (out) *out = n->val;
            if (probes) *probes = visited;
            return 1;
        }
        if (n->next) visited++;
    }
    if (probes) *probes = visited;
    return 0;
}

int hm_get(const HashMap *m, int key, intptr_t *out) {
    return hm_get_probes(m, key, out, NULL);
}

int hm_contains(const HashMap *m, int key) {
    return hm_get_probes(m, key, NULL, NULL);
}

/* Rehash every node into a table of (2B + 1) buckets. Odd sizes spread
 * the "k mod B" hash better than powers of two. */
static void grow(HashMap *m) {
    int nb = m->nbuckets * 2 + 1;
    HMNode **nbk = calloc((size_t)nb, sizeof *nbk);
    if (!nbk) return; /* keep working with the old table */
    for (int i = 0; i < m->nbuckets; i++) {
        HMNode *n = m->buckets[i];
        while (n) {
            HMNode *next = n->next;
            unsigned b = bucket_of(n->key, nb);
            n->next = nbk[b];
            nbk[b] = n;
            n = next;
        }
    }
    free(m->buckets);
    m->buckets = nbk;
    m->nbuckets = nb;
}

void hm_put(HashMap *m, int key, intptr_t val) {
    unsigned b = bucket_of(key, m->nbuckets);
    for (HMNode *n = m->buckets[b]; n; n = n->next) {
        if (n->key == key) {
            n->val = val;
            return;
        }
    }
    HMNode *n = malloc(sizeof *n);
    if (!n) abort(); /* out of memory: nothing sensible to recover */
    n->key = key;
    n->val = val;
    n->next = m->buckets[b];
    m->buckets[b] = n;
    m->size++;
    if (m->growable && m->size * 4 > m->nbuckets * 3) grow(m);
}

int hm_remove(HashMap *m, int key) {
    HMNode **pp = &m->buckets[bucket_of(key, m->nbuckets)];
    while (*pp) {
        if ((*pp)->key == key) {
            HMNode *dead = *pp;
            *pp = dead->next;
            free(dead);
            m->size--;
            return 1;
        }
        pp = &(*pp)->next;
    }
    return 0;
}

size_t hm_bytes(const HashMap *m) {
    return (size_t)m->nbuckets * sizeof(HMNode *) + (size_t)m->size * sizeof(HMNode);
}
