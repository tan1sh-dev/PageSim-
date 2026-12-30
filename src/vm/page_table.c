#include "page_table.h"

#include <stdlib.h>
#include <string.h>

#include "../ds/hashmap.h"

const PTInfo PT_INFO[PT_COUNT] = {
    [PT_SINGLE] = {"single", "Single-level", "Array"},
    [PT_MULTI] = {"multi", "Multi-level", "N-ary tree"},
    [PT_HASHED] = {"hashed", "Hashed", "Hash table (chaining)"},
    [PT_INVERTED] = {"inverted", "Inverted", "Array indexed by frame"},
};

int pt_from_key(const char *key) {
    if (!key) return -1;
    for (int i = 0; i < PT_COUNT; i++)
        if (strcmp(PT_INFO[i].key, key) == 0) return i;
    return -1;
}

#define MAX_LEVELS 3
#define PTE_SIZE 4   /* bytes per page-table entry */
#define PTR_SIZE 8   /* bytes per pointer to a lower-level table */

/* A node of the multi-level table. Inner nodes use child[], leaves use frame[]. */
typedef struct PTNode {
    struct PTNode **child;
    int *frame;
} PTNode;

struct PageTable {
    PTKind kind;
    long vpages;
    int frames;
    /* single */
    int *flat;
    /* multi */
    int levels;
    int bits[MAX_LEVELS];
    PTNode *root;
    long inner_nodes, leaf_nodes;
    /* hashed */
    HashMap *hash;
    /* inverted */
    int *inv;
};

static int ceil_log2(long v) {
    int b = 0;
    while ((1L << b) < v) b++;
    return b;
}

static PTNode *node_new(int fanout, int leaf) {
    PTNode *n = calloc(1, sizeof *n);
    if (!n) abort();
    if (leaf) {
        n->frame = malloc(sizeof(int) * (size_t)fanout);
        if (!n->frame) abort();
        for (int i = 0; i < fanout; i++) n->frame[i] = -1;
    } else {
        n->child = calloc((size_t)fanout, sizeof *n->child);
        if (!n->child) abort();
    }
    return n;
}

static void node_free(PTNode *n, const PageTable *pt, int level) {
    if (!n) return;
    if (n->child) {
        int fan = 1 << pt->bits[level];
        for (int i = 0; i < fan; i++) node_free(n->child[i], pt, level + 1);
        free(n->child);
    }
    free(n->frame);
    free(n);
}

/* Index into the table at `level` for this page number. */
static int level_index(const PageTable *pt, int page, int level) {
    int shift = 0;
    for (int l = level + 1; l < pt->levels; l++) shift += pt->bits[l];
    return (page >> shift) & ((1 << pt->bits[level]) - 1);
}

PageTable *pt_create(PTKind kind, long vpages, int frames, int levels, int buckets) {
    PageTable *pt = calloc(1, sizeof *pt);
    if (!pt) abort();
    pt->kind = kind;
    pt->vpages = vpages;
    pt->frames = frames;
    switch (kind) {
    case PT_SINGLE:
        pt->flat = malloc(sizeof(int) * (size_t)vpages);
        if (!pt->flat) abort();
        for (long i = 0; i < vpages; i++) pt->flat[i] = -1;
        pt->levels = 1;
        break;
    case PT_MULTI: {
        if (levels < 2) levels = 2;
        if (levels > MAX_LEVELS) levels = MAX_LEVELS;
        int pbits = ceil_log2(vpages);
        if (pbits < levels) pbits = levels; /* at least one bit per level */
        pt->levels = levels;
        /* Split the page-number bits evenly; the top level gets the remainder. */
        for (int l = 0; l < levels; l++) pt->bits[l] = pbits / levels;
        pt->bits[0] += pbits % levels;
        pt->root = node_new(1 << pt->bits[0], levels == 1);
        pt->inner_nodes = 1;
        break;
    }
    case PT_HASHED:
        pt->hash = hm_create(buckets > 0 ? buckets : 8, 0);
        pt->levels = 1;
        break;
    case PT_INVERTED:
        pt->inv = malloc(sizeof(int) * (size_t)frames);
        if (!pt->inv) abort();
        for (int i = 0; i < frames; i++) pt->inv[i] = -1;
        pt->levels = 1;
        break;
    default:
        free(pt);
        return NULL;
    }
    return pt;
}

void pt_free(PageTable *pt) {
    if (!pt) return;
    free(pt->flat);
    node_free(pt->root, pt, 0);
    hm_free(pt->hash);
    free(pt->inv);
    free(pt);
}

int pt_lookup(PageTable *pt, int page, int *frame, int *refs) {
    int r = 0, f = -1;
    switch (pt->kind) {
    case PT_SINGLE:
        r = 1;
        if (page >= 0 && page < pt->vpages) f = pt->flat[page];
        break;
    case PT_MULTI: {
        PTNode *n = pt->root;
        for (int l = 0; l < pt->levels && n; l++) {
            r++; /* one memory reference per level walked */
            int idx = level_index(pt, page, l);
            if (l == pt->levels - 1) f = n->frame[idx];
            else n = n->child[idx];
        }
        break;
    }
    case PT_HASHED: {
        intptr_t v;
        if (hm_get_probes(pt->hash, page, &v, &r)) f = (int)v;
        break;
    }
    case PT_INVERTED:
        r = pt->frames; /* searched every entry unless found earlier */
        for (int i = 0; i < pt->frames; i++) {
            if (pt->inv[i] == page) {
                f = i;
                r = i + 1;
                break;
            }
        }
        break;
    default:
        break;
    }
    if (refs) *refs = r;
    if (frame) *frame = f;
    return f >= 0;
}

void pt_map(PageTable *pt, int page, int frame) {
    switch (pt->kind) {
    case PT_SINGLE:
        pt->flat[page] = frame;
        break;
    case PT_MULTI: {
        PTNode *n = pt->root;
        for (int l = 0; l < pt->levels - 1; l++) {
            int idx = level_index(pt, page, l);
            if (!n->child[idx]) {
                int leaf = (l + 1 == pt->levels - 1);
                n->child[idx] = node_new(1 << pt->bits[l + 1], leaf);
                if (leaf) pt->leaf_nodes++;
                else pt->inner_nodes++;
            }
            n = n->child[idx];
        }
        n->frame[level_index(pt, page, pt->levels - 1)] = frame;
        break;
    }
    case PT_HASHED:
        hm_put(pt->hash, page, frame);
        break;
    case PT_INVERTED:
        pt->inv[frame] = page;
        break;
    default:
        break;
    }
}

void pt_unmap(PageTable *pt, int page) {
    switch (pt->kind) {
    case PT_SINGLE:
        pt->flat[page] = -1;
        break;
    case PT_MULTI: {
        PTNode *n = pt->root;
        for (int l = 0; l < pt->levels - 1 && n; l++) n = n->child[level_index(pt, page, l)];
        if (n) n->frame[level_index(pt, page, pt->levels - 1)] = -1;
        break;
    }
    case PT_HASHED:
        hm_remove(pt->hash, page);
        break;
    case PT_INVERTED:
        for (int i = 0; i < pt->frames; i++)
            if (pt->inv[i] == page) pt->inv[i] = -1;
        break;
    default:
        break;
    }
}

size_t pt_bytes(const PageTable *pt) {
    switch (pt->kind) {
    case PT_SINGLE:
        return (size_t)pt->vpages * PTE_SIZE;
    case PT_MULTI: {
        /* Inner tables hold pointers, leaf tables hold entries. With L levels
         * the root is inner (fanout bits[0]) and leaves use bits[L-1]. */
        size_t bytes = (size_t)(1L << pt->bits[0]) * PTR_SIZE; /* root */
        long inner_below_root = pt->inner_nodes - 1;
        if (pt->levels == 3) bytes += (size_t)inner_below_root * (size_t)(1L << pt->bits[1]) * PTR_SIZE;
        bytes += (size_t)pt->leaf_nodes * (size_t)(1L << pt->bits[pt->levels - 1]) * PTE_SIZE;
        return bytes;
    }
    case PT_HASHED:
        /* bucket heads + one (page, frame, next) entry per mapped page */
        return (size_t)pt->hash->nbuckets * PTR_SIZE + (size_t)pt->hash->size * 16;
    case PT_INVERTED:
        return (size_t)pt->frames * 8; /* (pid, page) per frame */
    default:
        return 0;
    }
}

int pt_levels(const PageTable *pt) { return pt->levels; }

void pt_level_bits(const PageTable *pt, int *bits, int max) {
    for (int l = 0; l < pt->levels && l < max; l++)
        bits[l] = pt->kind == PT_MULTI ? pt->bits[l] : ceil_log2(pt->vpages);
}
