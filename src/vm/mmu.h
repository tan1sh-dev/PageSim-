/*
 * mmu.h - Memory Management Unit: logical -> physical address translation.
 *
 * For every reference:
 *   1. look the page up in the TLB (a small LRU cache: hash map + list)
 *   2. on a TLB miss, walk the page table (costs memory references)
 *   3. if the page is not resident -> page fault: the pager picks a victim,
 *      the victim's page-table entry and TLB entry are invalidated, the new
 *      page is mapped, and the disk service time is charged
 *   4. the TLB is refilled and the actual memory access is made
 *
 * Time is accumulated so that the Effective Access Time (EAT) can be
 * reported from the simulation itself, next to the textbook formula.
 */
#ifndef MMU_H
#define MMU_H

#include "../core/pager.h"
#include "../ds/lru_cache.h"
#include "page_table.h"

typedef struct {
    PTKind pt;
    int levels;      /* multi-level depth */
    int buckets;     /* hashed table size */
    int tlb_size;    /* 0 = no TLB */
    long page_size;  /* bytes, power of two */
    int va_bits;     /* logical address width */
    double tlb_ns;   /* TLB lookup time */
    double mem_ns;   /* one memory reference */
    double fault_ns; /* disk service time for a page fault (and for a write-back) */
} MmuConfig;

typedef struct {
    MmuConfig cfg;
    long vpages;
    PageTable *pt;
    LRUCache *tlb;
    long tlb_hits, tlb_misses, walks, walk_refs;
    double mem_ns_total;   /* TLB + page-table walk + memory access */
    double fault_ns_total; /* disk time for faults and write-backs */
} Mmu;

typedef struct {
    int tlb_hit;
    int walk_refs;
    double ns;
} MmuTrace;

void mmu_default_config(MmuConfig *c);
Mmu *mmu_create(const MmuConfig *c, int frames);
void mmu_free(Mmu *m);
/* Translates one reference and lets the pager resolve faults. */
int mmu_access(Mmu *m, Pager *pg, int page, int write, PagerEvent *ev, MmuTrace *tr);

#endif
