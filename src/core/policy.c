#include "policy.h"

#include <stdlib.h>
#include <string.h>

const AlgInfo ALG_INFO[ALG_COUNT] = {
    [ALG_FIFO] = {"fifo", "FIFO", "Circular queue", "Unit III", "O(1)",
                  "Evicts the page that was loaded first, however often it is used.", 0},
    [ALG_OPT] = {"opt", "Optimal (OPT)", "Max-heap keyed on next use + hash map", "Unit V",
                 "O(log f)",
                 "Evicts the page whose next use is farthest in the future. Needs the future, so it "
                 "is the yardstick the others are measured against.",
                 1},
    [ALG_LRU_STACK] = {"lru_stack", "LRU (stack)", "Stack", "Unit II", "O(f)",
                       "Most recent page on top; a referenced page is pulled out and pushed back on "
                       "top. The bottom of the stack is evicted.",
                       0},
    [ALG_LRU] = {"lru", "LRU (hash map + list)", "Hash map + doubly linked list", "Units I & V",
                 "O(1)",
                 "Same decisions as the stack version, but the hash map finds the page's list node "
                 "in O(1) and unlinks it in O(1).",
                 0},
    [ALG_CLOCK] = {"clock", "Clock (second chance)", "Circular linked list", "Unit I", "O(1) amortised",
                   "A hand sweeps the circle of frames; a page with its reference bit set gets a "
                   "second chance (bit cleared) instead of being evicted.",
                   0},
    [ALG_ECLOCK] = {"eclock", "Enhanced second chance", "Circular linked list", "Unit I",
                    "O(f) worst case",
                    "Uses the (reference, modify) bit pair and prefers to evict clean pages, which "
                    "avoids a disk write.",
                    0},
    [ALG_LFU] = {"lfu", "LFU", "Min-heap keyed on use count + hash map", "Unit V", "O(log f)",
                 "Evicts the page used the fewest times since it was loaded (ties: oldest).", 0},
    [ALG_MFU] = {"mfu", "MFU", "Max-heap keyed on use count + hash map", "Unit V", "O(log f)",
                 "Evicts the page used the most times, on the theory that a page with a small count "
                 "was only just brought in.",
                 0},
    [ALG_AGING] = {"aging", "Aging (NFU)", "Array of 8-bit shift registers", "Unit I", "O(f)",
                   "Each page keeps an 8-bit history; on every tick it shifts right and the "
                   "reference bit enters on the left. Lowest value is evicted. A cheap LRU "
                   "approximation.",
                   0},
};

int alg_from_key(const char *key) {
    if (!key) return -1;
    for (int i = 0; i < ALG_COUNT; i++)
        if (strcmp(ALG_INFO[i].key, key) == 0) return i;
    return -1;
}

static void noop_page(void *st, int page, int t, int write) {
    (void)st; (void)page; (void)t; (void)write;
}
static void noop_evict(void *st, int page) { (void)st; (void)page; }
static void noop_describe(void *st, SBuf *out) { (void)st; (void)out; }
static void noop_destroy(void *st) { (void)st; }

Policy *policy_alloc(void *st) {
    Policy *p = malloc(sizeof *p);
    if (!p) abort();
    p->st = st;
    p->on_hit = noop_page;
    p->on_load = noop_page;
    p->victim = NULL;
    p->on_evict = noop_evict;
    p->describe = noop_describe;
    p->destroy = noop_destroy;
    return p;
}

Policy *policy_create(AlgId alg, int frames, const Access *future, int n) {
    switch (alg) {
    case ALG_FIFO: return pol_fifo(frames);
    case ALG_OPT: return future ? pol_opt(frames, future, n) : NULL;
    case ALG_LRU_STACK: return pol_lru_stack(frames);
    case ALG_LRU: return pol_lru(frames);
    case ALG_CLOCK: return pol_clock(frames);
    case ALG_ECLOCK: return pol_eclock(frames);
    case ALG_LFU: return pol_lfu(frames, 0);
    case ALG_MFU: return pol_lfu(frames, 1);
    case ALG_AGING: return pol_aging(frames);
    default: return NULL;
    }
}

void policy_free(Policy *p) {
    if (!p) return;
    p->destroy(p->st);
    free(p);
}
