/*
 * page_table.h - Four ways to store the page table, so their memory cost
 * and lookup cost can be compared.
 *
 *   single   - one flat array with an entry per virtual page.
 *              1 memory reference per lookup, but the array is as big as
 *              the whole virtual address space.
 *   multi    - multi-level (hierarchical) page table: an N-ary tree
 *              (Syllabus Unit IV). The page number is split into one index
 *              per level; inner tables are only created for regions in use.
 *              L memory references per lookup for L levels.
 *   hashed   - hash table with chaining (Unit V): bucket = page mod B.
 *              1 + (chain nodes visited) memory references.
 *   inverted - one entry per physical frame holding the page in it.
 *              Tiny, but a lookup searches the table (linear here).
 */
#ifndef PAGE_TABLE_H
#define PAGE_TABLE_H

#include <stddef.h>

typedef enum { PT_SINGLE, PT_MULTI, PT_HASHED, PT_INVERTED, PT_COUNT } PTKind;

typedef struct PageTable PageTable;

typedef struct {
    const char *key;
    const char *name;
    const char *ds;
} PTInfo;

extern const PTInfo PT_INFO[PT_COUNT];
int pt_from_key(const char *key);

/* vpages: number of virtual pages (a power of two). frames: physical frames.
 * levels: tree depth for PT_MULTI (2 or 3). buckets: for PT_HASHED. */
PageTable *pt_create(PTKind kind, long vpages, int frames, int levels, int buckets);
void pt_free(PageTable *pt);

/* Looks a page up. Returns 1 and sets *frame if mapped. *refs is set to the
 * number of memory references the lookup cost. */
int pt_lookup(PageTable *pt, int page, int *frame, int *refs);
void pt_map(PageTable *pt, int page, int frame);
void pt_unmap(PageTable *pt, int page);
size_t pt_bytes(const PageTable *pt);
int pt_levels(const PageTable *pt);
void pt_level_bits(const PageTable *pt, int *bits, int max); /* index bits per level */

#endif
