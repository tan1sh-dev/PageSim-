/*
 * test_all.c - Unit tests for every data structure and algorithm, checked
 * against standard textbook answers. Pure in-memory: no files, no network.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/core/analysis.h"
#include "../src/core/sim.h"
#include "../src/ds/clist.h"
#include "../src/ds/deque.h"
#include "../src/ds/heap.h"
#include "../src/ds/lru_cache.h"
#include "../src/ds/queue.h"
#include "../src/ds/stack.h"
#include "../src/net/api.h"
#include "../src/net/http.h"
#include "../src/os/multiprog.h"
#include "../src/os/refgen.h"
#include "../src/os/workingset.h"
#include "../src/util/parse.h"
#include "../src/vm/page_table.h"

static int passed, failed;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (cond) passed++;                                             \
        else {                                                          \
            failed++;                                                   \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                               \
    } while (0)

#define CHECK_EQ(a, b)                                                                  \
    do {                                                                                \
        long long _a = (long long)(a), _b = (long long)(b);                             \
        if (_a == _b) passed++;                                                         \
        else {                                                                          \
            failed++;                                                                   \
            printf("  FAIL %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, _a, _b); \
        }                                                                               \
    } while (0)

static const char *TEXTBOOK = "7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1";
static const char *BELADY = "1,2,3,4,1,2,5,1,2,3,4,5";

static int refs_of(const char *s, Access *out) {
    int n = 0;
    char err[128];
    if (!parse_refs(s, 0, out, MAX_REFS, &n, err, sizeof err)) {
        printf("  bad test input: %s\n", err);
        exit(1);
    }
    return n;
}

static long faults(AlgId alg, int frames, const char *s) {
    Access refs[256];
    int n = refs_of(s, refs);
    SimResult r;
    sim_run(alg, frames, refs, n, NULL, 0, &r);
    long f = r.faults;
    sim_result_free(&r);
    return f;
}

/* ---------------- data structures ---------------- */

static void test_queue(void) {
    Queue q;
    q_init(&q, 3);
    CHECK(q_push(&q, 1) && q_push(&q, 2) && q_push(&q, 3));
    CHECK(!q_push(&q, 4)); /* full */
    int v;
    q_pop(&q, &v);
    CHECK_EQ(v, 1);
    CHECK(q_push(&q, 4)); /* wraps around */
    CHECK_EQ(q_at(&q, 0), 2);
    CHECK_EQ(q_at(&q, 2), 4);
    q_free(&q);
}

static void test_deque(void) {
    Deque d;
    dq_init(&d, 3);
    dq_push_back(&d, 1);
    dq_push_back(&d, 2);
    dq_push_front(&d, 0);
    CHECK_EQ(dq_at(&d, 0), 0);
    int v;
    dq_pop_back(&d, &v);
    CHECK_EQ(v, 2);
    dq_pop_front(&d, &v);
    CHECK_EQ(v, 0);
    CHECK_EQ(d.size, 1);
    dq_free(&d);
}

static void test_stack(void) {
    Stack s;
    st_init(&s, 4);
    st_push(&s, 7);
    st_push(&s, 0);
    st_push(&s, 1);
    CHECK_EQ(st_find(&s, 0), 1);
    st_remove_at(&s, 1);
    CHECK_EQ(s.size, 2);
    CHECK_EQ(st_at(&s, 1), 1);
    int v;
    st_pop(&s, &v);
    CHECK_EQ(v, 1);
    CHECK_EQ(st_find(&s, 42), -1);
    st_free(&s);
}

static void test_hashmap(void) {
    HashMap *m = hm_create(3, 1);
    for (int i = 0; i < 100; i++) hm_put(m, i * 7, i);
    CHECK_EQ(m->size, 100);
    CHECK(m->nbuckets > 3); /* grew */
    intptr_t v;
    CHECK(hm_get(m, 70, &v) && v == 10);
    CHECK(hm_remove(m, 70));
    CHECK(!hm_contains(m, 70));
    CHECK(!hm_remove(m, 70));
    hm_put(m, 7, 99);
    CHECK(hm_get(m, 7, &v) && v == 99);
    CHECK_EQ(m->size, 99);
    hm_free(m);

    HashMap *fixed = hm_create(4, 0); /* chaining: 1, 5, 9 share bucket 1 */
    hm_put(fixed, 1, 0);
    hm_put(fixed, 5, 0);
    hm_put(fixed, 9, 0);
    int probes;
    hm_get_probes(fixed, 1, NULL, &probes); /* inserted first = end of chain */
    CHECK_EQ(probes, 3);
    CHECK_EQ(fixed->nbuckets, 4);
    hm_free(fixed);
}

static void test_heap(void) {
    Heap *h = heap_create(10, 0);
    heap_push(h, 1, 5, 0);
    heap_push(h, 2, 3, 1);
    heap_push(h, 3, 3, 0); /* same key as 2, older */
    heap_push(h, 4, 9, 2);
    HeapItem it;
    heap_top(h, &it);
    CHECK_EQ(it.id, 3);
    heap_update(h, 3, 10, 0);
    heap_top(h, &it);
    CHECK_EQ(it.id, 2);
    heap_remove(h, 2);
    heap_pop(h, &it);
    CHECK_EQ(it.id, 1);
    heap_pop(h, &it);
    CHECK_EQ(it.id, 4);
    heap_pop(h, &it);
    CHECK_EQ(it.id, 3);
    CHECK(!heap_pop(h, &it));
    heap_free(h);

    /* random stress against a sorted order */
    Heap *mx = heap_create(200, 1);
    for (int i = 0; i < 200; i++) heap_push(mx, i, (i * 37) % 101, i);
    for (int i = 0; i < 50; i++) heap_remove(mx, i * 3);
    long long prev = 1 << 30;
    int ok = 1;
    while (heap_pop(mx, &it)) {
        if (it.k1 > prev) ok = 0;
        prev = it.k1;
    }
    CHECK(ok);
    heap_free(mx);
}

static void test_lru_cache(void) {
    LRUCache *c = lru_create(2);
    int ev = -1;
    lru_put(c, 1, 10, &ev);
    lru_put(c, 2, 20, &ev);
    lru_touch(c, 1);
    CHECK(lru_put(c, 3, 30, &ev));
    CHECK_EQ(ev, 2); /* 2 was least recently used */
    intptr_t v;
    CHECK(lru_get(c, 1, &v) && v == 10);
    CHECK(!lru_get(c, 2, &v));
    CHECK_EQ(lru_oldest(c), 3);
    lru_free(c);
}

static void test_clist(void) {
    CList l;
    cl_init(&l);
    cl_insert_behind_hand(&l, 1);
    cl_insert_behind_hand(&l, 2);
    cl_insert_behind_hand(&l, 3);
    CHECK_EQ(l.hand->page, 1);
    cl_advance(&l);
    cl_advance(&l);
    cl_advance(&l);
    CHECK_EQ(l.hand->page, 1); /* full circle */
    CHECK_EQ(l.size, 3);
    cl_free(&l);
}

/* ---------------- algorithms: textbook answers ---------------- */

static void test_textbook(void) {
    /* Silberschatz, Operating System Concepts, 3 frames */
    CHECK_EQ(faults(ALG_FIFO, 3, TEXTBOOK), 15);
    CHECK_EQ(faults(ALG_OPT, 3, TEXTBOOK), 9);
    CHECK_EQ(faults(ALG_LRU, 3, TEXTBOOK), 12);
    CHECK_EQ(faults(ALG_LRU_STACK, 3, TEXTBOOK), 12);
    /* 4 frames */
    CHECK_EQ(faults(ALG_FIFO, 4, TEXTBOOK), 10);
    CHECK_EQ(faults(ALG_OPT, 4, TEXTBOOK), 8);
    CHECK_EQ(faults(ALG_LRU, 4, TEXTBOOK), 8);
}

static void test_belady(void) {
    CHECK_EQ(faults(ALG_FIFO, 3, BELADY), 9);
    CHECK_EQ(faults(ALG_FIFO, 4, BELADY), 10); /* more frames, more faults */
    Access refs[64];
    int n = refs_of(BELADY, refs);
    BeladyResult b;
    belady_run(refs, n, 7, &b);
    CHECK(b.anomalies[ALG_FIFO] >= 1);
    CHECK_EQ(b.anomalies[ALG_LRU], 0);
    CHECK_EQ(b.anomalies[ALG_OPT], 0);
    CHECK_EQ(b.anomalies[ALG_LRU_STACK], 0);
}

static void test_lru_implementations_agree(void) {
    Access refs[2000];
    GenConfig g;
    gen_default(&g);
    g.n = 2000;
    g.pages = 40;
    g.ws = 10;
    g.phase = 100;
    gen_refs(&g, refs);
    for (int f = 1; f <= 20; f++) {
        SimResult a, b;
        sim_run(ALG_LRU, f, refs, g.n, NULL, 1, &a);
        sim_run(ALG_LRU_STACK, f, refs, g.n, NULL, 1, &b);
        int same = a.faults == b.faults;
        for (int i = 0; i < g.n && same; i++) same = a.steps[i].victim == b.steps[i].victim;
        CHECK(same);
        sim_result_free(&a);
        sim_result_free(&b);
    }
}

static int victim_at(AlgId alg, int frames, const char *s, int step) {
    Access refs[64];
    int n = refs_of(s, refs);
    SimResult r;
    sim_run(alg, frames, refs, n, NULL, 1, &r);
    int v = r.steps[step].victim;
    sim_result_free(&r);
    return v;
}

static void test_second_chance(void) {
    /* 1,2,3 fill; 4 evicts 1 (all ref bits set: full sweep, back to 1).
     * 2 is hit again, so at 5 the hand skips 2 (second chance) and evicts 3.
     * FIFO would evict 2. */
    CHECK_EQ(victim_at(ALG_CLOCK, 3, "1,2,3,4,2,5", 5), 3);
    CHECK_EQ(victim_at(ALG_FIFO, 3, "1,2,3,4,2,5", 5), 2);
    /* Enhanced: page 1 is dirty, so the first clean page (2) is evicted. */
    CHECK_EQ(victim_at(ALG_ECLOCK, 3, "1w,2,3,4", 3), 2);
    CHECK_EQ(victim_at(ALG_CLOCK, 3, "1w,2,3,4", 3), 1);
}

static void test_counting(void) {
    CHECK_EQ(victim_at(ALG_LFU, 3, "1,1,2,3,4", 4), 2); /* count 1, loaded before 3 */
    CHECK_EQ(victim_at(ALG_MFU, 3, "1,1,2,3,4", 4), 1);
    /* Aging: 1 used at t=0 only, 2 and 3 later -> 1 has the smallest counter */
    CHECK_EQ(victim_at(ALG_AGING, 3, "1,2,3,2,3,4", 5), 1);
}

static void test_dirty_writeback(void) {
    Access refs[16];
    int n = refs_of("1w,2,3,4", refs);
    SimResult r;
    sim_run(ALG_FIFO, 3, refs, n, NULL, 0, &r);
    CHECK_EQ(r.writebacks, 1);
    sim_result_free(&r);
    n = refs_of("1,2,3,1w,4", refs); /* dirtied by a later write */
    sim_run(ALG_FIFO, 3, refs, n, NULL, 0, &r);
    CHECK_EQ(r.writebacks, 1);
    sim_result_free(&r);
}

static void test_opt_is_lower_bound(void) {
    Access refs[500];
    GenConfig g;
    gen_default(&g);
    g.kind = GEN_RANDOM;
    g.n = 500;
    g.pages = 15;
    for (unsigned seed = 1; seed <= 5; seed++) {
        g.seed = seed;
        gen_refs(&g, refs);
        for (int f = 1; f <= 8; f++) {
            SimResult opt;
            sim_run(ALG_OPT, f, refs, g.n, NULL, 0, &opt);
            int ok = 1;
            for (int a = 0; a < ALG_COUNT; a++) {
                SimResult r;
                sim_run((AlgId)a, f, refs, g.n, NULL, 0, &r);
                if (r.faults < opt.faults) ok = 0;
                if (r.faults + r.hits != g.n) ok = 0;
                sim_result_free(&r);
            }
            CHECK(ok);
            sim_result_free(&opt);
        }
    }
}

/* ---------------- parsing ---------------- */

static void test_parse(void) {
    Access a[16];
    int n;
    char err[128];
    CHECK(parse_refs(" 7, 0 ,1w;2\n3R", 0, a, 16, &n, err, sizeof err));
    CHECK_EQ(n, 5);
    CHECK_EQ(a[2].page, 1);
    CHECK_EQ(a[2].write, 1);
    CHECK_EQ(a[4].write, 0);
    CHECK(!parse_refs("7,a", 0, a, 16, &n, err, sizeof err));
    CHECK(!parse_refs("", 0, a, 16, &n, err, sizeof err));
    CHECK(!parse_refs("-1", 0, a, 16, &n, err, sizeof err));
    CHECK(!parse_refs("70000", 0, a, 16, &n, err, sizeof err));
    CHECK(!parse_refs("1,2,3", 0, a, 2, &n, err, sizeof err)); /* too many */
    CHECK(parse_refs("0x1F, 4096w", 1, a, 16, &n, err, sizeof err));
    CHECK_EQ(a[0].addr, 31);
    CHECK_EQ(a[1].addr, 4096);
    CHECK_EQ(a[1].write, 1);
    CHECK(!parse_refs("0x", 1, a, 16, &n, err, sizeof err));

    char buf[32];
    CHECK_EQ(qs_get("a=1&refs=7%2C0+1&b=", "refs", buf, sizeof buf), 1);
    CHECK(strcmp(buf, "7,0 1") == 0);
    CHECK_EQ(qs_get("a=1&b=", "b", buf, sizeof buf), 1);
    CHECK_EQ(buf[0], '\0');
    CHECK_EQ(qs_get("a=1", "ab", buf, sizeof buf), 0);
    CHECK_EQ(qs_get("a=123456", "a", buf, 4), -1);
}

/* ---------------- virtual memory ---------------- */

static void test_page_tables(void) {
    /* 2^16 pages split as 8 + 8 bits over two levels */
    PageTable *pt = pt_create(PT_MULTI, 1 << 16, 4, 2, 0);
    int f, refs;
    CHECK(!pt_lookup(pt, 0x1234, &f, &refs));
    CHECK_EQ(refs, 1); /* stopped at the empty top level */
    pt_map(pt, 0x1234, 2);
    CHECK(pt_lookup(pt, 0x1234, &f, &refs));
    CHECK_EQ(f, 2);
    CHECK_EQ(refs, 2);
    size_t one = pt_bytes(pt);
    pt_map(pt, 0x1235, 3); /* same leaf table */
    CHECK_EQ(pt_bytes(pt), one);
    pt_map(pt, 0x9999, 1); /* new leaf table */
    CHECK(pt_bytes(pt) > one);
    CHECK(pt_bytes(pt) < (size_t)(1 << 16) * 4); /* smaller than a flat table */
    pt_unmap(pt, 0x1234);
    CHECK(!pt_lookup(pt, 0x1234, &f, &refs));
    pt_free(pt);

    PageTable *inv = pt_create(PT_INVERTED, 1 << 16, 4, 0, 0);
    pt_map(inv, 50, 3);
    CHECK(pt_lookup(inv, 50, &f, &refs));
    CHECK_EQ(f, 3);
    CHECK_EQ(refs, 4); /* linear search reached the last entry */
    pt_free(inv);
}

static void test_mmu_consistency(void) {
    Access refs[3000];
    GenConfig g;
    gen_default(&g);
    g.n = 3000;
    g.pages = 64;
    g.ws = 8;
    g.phase = 200;
    g.write_p = 0.3;
    gen_refs(&g, refs);
    for (int k = 0; k < PT_COUNT; k++) {
        MmuConfig c;
        mmu_default_config(&c);
        c.pt = (PTKind)k;
        c.page_size = 256;
        c.va_bits = 16;
        Mmu *m = mmu_create(&c, 6);
        Pager *pg = pager_create(ALG_CLOCK, 6, NULL, 0);
        int ok = 1;
        for (int i = 0; i < g.n; i++) {
            PagerEvent ev;
            MmuTrace tr;
            mmu_access(m, pg, refs[i].page, refs[i].write, &ev, &tr);
            if (tr.tlb_hit && !ev.hit) ok = 0; /* stale TLB entry */
            if (i % 97 == 0) {                 /* page table must mirror memory */
                for (int p = 0; p < g.pages; p++) {
                    int f;
                    int mapped = pt_lookup(m->pt, p, &f, NULL);
                    int slot = pager_lookup(pg, p);
                    if (mapped != (slot >= 0) || (mapped && f != slot)) ok = 0;
                }
            }
        }
        CHECK(ok);
        CHECK_EQ(m->tlb_hits + m->tlb_misses, g.n);
        pager_free(pg);
        mmu_free(m);
    }
}

static void test_translation(void) {
    Access refs[8];
    int n;
    char err[128];
    parse_refs("2049,2050,5000", 1, refs, 8, &n, err, sizeof err);
    for (int i = 0; i < n; i++) refs[i].page = (int)(refs[i].addr / 1024);
    MmuConfig c;
    mmu_default_config(&c);
    c.page_size = 1024;
    c.va_bits = 16;
    c.tlb_size = 2;
    SimResult r;
    sim_run(ALG_FIFO, 2, refs, n, &c, 1, &r);
    CHECK_EQ(r.steps[0].page, 2);
    CHECK_EQ(r.steps[0].offset, 1);
    CHECK_EQ(r.steps[0].phys, 0 * 1024 + 1); /* page 2 -> frame 0 */
    CHECK_EQ(r.steps[1].tlb_hit, 1);         /* same page again */
    CHECK_EQ(r.steps[2].page, 4);
    CHECK_EQ(r.steps[2].phys, 1 * 1024 + 904);
    CHECK_EQ(r.tlb_hits, 1);
    sim_result_free(&r);
}

/* ---------------- OS models ---------------- */

static void test_workingset(void) {
    Access refs[8];
    int n = refs_of("1,2,1,3,3,3", refs);
    WSResult ws;
    ws_compute(refs, n, 2, 1, &ws);
    int expect[] = {1, 2, 2, 2, 1, 1}; /* window of 2: ..., {1,3}, {3}, {3} */
    int ok = 1;
    for (int t = 0; t < n; t++) ok &= ws.size[t] == expect[t];
    CHECK(ok);
    CHECK_EQ(ws.set_len[3], 2);
    CHECK_EQ(ws.set[3][0], 1);
    CHECK_EQ(ws.set[3][1], 3);
    CHECK_EQ(ws.max, 2);
    ws_free(&ws);
}

static void test_allocation(void) {
    int sizes[3] = {10, 40, 50}, alloc[3];
    mp_allocate(20, 3, sizes, 0, alloc);
    CHECK_EQ(alloc[0] + alloc[1] + alloc[2], 20);
    CHECK_EQ(alloc[0], 7);
    mp_allocate(20, 3, sizes, 1, alloc);
    CHECK_EQ(alloc[0] + alloc[1] + alloc[2], 20);
    CHECK_EQ(alloc[0], 2);
    CHECK_EQ(alloc[1], 8);
    CHECK_EQ(alloc[2], 10);
}

static void test_thrashing_curve(void) {
    MPConfig c;
    mp_default(&c);
    double peak = 0, last = 0;
    int peak_at = 0;
    for (int d = 1; d <= c.max_procs; d++) {
        MPPoint p;
        CHECK(mp_run(&c, d, &p));
        if (p.utilization > peak) {
            peak = p.utilization;
            peak_at = d;
        }
        last = p.utilization;
    }
    CHECK(peak_at > 1);         /* multiprogramming helps at first */
    CHECK(last < peak * 0.6);   /* then thrashing sets in */
    c.alg = ALG_OPT;
    MPPoint p;
    CHECK(!mp_run(&c, 2, &p)); /* OPT is refused */
}

/* ---------------- API ---------------- */

static int api(const char *path, const char *q, SBuf *out) {
    sb_reset(out);
    return api_dispatch(path, q, out);
}

static void test_api(void) {
    SBuf o;
    sb_init(&o);
    CHECK_EQ(api("/api/simulate", "alg=fifo&frames=3&refs=7%2C0%2C1%2C2%2C0%2C3%2C0%2C4%2C2%2C3%2C0%2C3%2C2%2C1%2C2%2C0%2C1%2C7%2C0%2C1", &o), 200);
    CHECK(strstr(o.s, "\"faults\":15") != NULL);
    CHECK_EQ(api("/api/simulate", "alg=fifo&frames=abc&refs=1", &o), 400);
    CHECK(strstr(o.s, "frames must be") != NULL);
    CHECK_EQ(api("/api/simulate", "alg=nope&refs=1", &o), 400);
    CHECK_EQ(api("/api/simulate", "alg=lru", &o), 400); /* refs missing */
    CHECK_EQ(api("/api/simulate", "refs=1,x", &o), 400);
    CHECK_EQ(api("/api/simulate", "refs=1&page_size=1000", &o), 400); /* not a power of two */
    CHECK_EQ(api("/api/simulate", "mode=addr&refs=70000&va_bits=16", &o), 400); /* address too big */
    CHECK_EQ(api("/api/simulate", "mode=addr&refs=4097,8200&page_size=4096&va_bits=16", &o), 200);
    CHECK(strstr(o.s, "\"phys\":") != NULL);
    CHECK_EQ(api("/api/compare", "frames=3&gen=random&n=50&pages=8", &o), 200);
    CHECK_EQ(api("/api/belady", "refs=1,2,3,4,1,2,5,1,2,3,4,5", &o), 200);
    CHECK(strstr(o.s, "\"from\":3,\"to\":4") != NULL);
    CHECK_EQ(api("/api/workingset", "delta=3&refs=1,2,3,1", &o), 200);
    CHECK_EQ(api("/api/thrashing", "alg=opt", &o), 400);
    CHECK_EQ(api("/api/thrashing", "max_procs=3&len=500", &o), 200);
    CHECK_EQ(api("/api/generate", "gen=loop&n=5&pages=3", &o), 200);
    CHECK(strstr(o.s, "\"0,1,2,0,1\"") != NULL);
    CHECK_EQ(api("/api/generate", "", &o), 400);
    CHECK_EQ(api("/api/nothing", "", &o), 404);
    CHECK_EQ(api("/api/algorithms", "", &o), 200);
    sb_free(&o);
}

static void test_http_paths(void) {
    CHECK(http_path_is_safe("/index.html"));
    CHECK(http_path_is_safe("/js/app.js"));
    CHECK(!http_path_is_safe("/../secret"));
    CHECK(!http_path_is_safe("/a/..\\b"));
    CHECK(!http_path_is_safe("/C:/Windows"));
    CHECK(!http_path_is_safe("index.html"));
}

int main(void) {
    struct {
        const char *name;
        void (*fn)(void);
    } tests[] = {
        {"circular queue", test_queue},
        {"deque", test_deque},
        {"stack", test_stack},
        {"hash map", test_hashmap},
        {"indexed heap", test_heap},
        {"LRU cache", test_lru_cache},
        {"circular list", test_clist},
        {"textbook answers", test_textbook},
        {"Belady's anomaly", test_belady},
        {"LRU stack == LRU hash", test_lru_implementations_agree},
        {"second chance", test_second_chance},
        {"LFU / MFU / aging", test_counting},
        {"dirty write-back", test_dirty_writeback},
        {"OPT is a lower bound", test_opt_is_lower_bound},
        {"parsing", test_parse},
        {"page tables", test_page_tables},
        {"MMU consistency", test_mmu_consistency},
        {"address translation", test_translation},
        {"working set", test_workingset},
        {"frame allocation", test_allocation},
        {"thrashing curve", test_thrashing_curve},
        {"API", test_api},
        {"HTTP path safety", test_http_paths},
    };
    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++) {
        int before = failed;
        tests[i].fn();
        printf("%s %s\n", failed == before ? "[ ok ]" : "[FAIL]", tests[i].name);
    }
    printf("\n%d checks passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
