#include "api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../core/analysis.h"
#include "../core/sim.h"
#include "../os/multiprog.h"
#include "../os/refgen.h"
#include "../os/workingset.h"
#include "../util/parse.h"

#define REFS_PARAM_MAX 65536
#define SIM_MAX_FRAMES 32    /* step view is a grid: keep it readable */
#define CMP_MAX_FRAMES 128
#define MAX_VPAGES (1L << 20)
#define WS_SETS_MAX_N 1000

typedef struct {
    const char *q;
    char err[256];
} Req;

/* ---------- parameter helpers: every failure becomes a 400 ---------- */

static int p_int(Req *r, const char *key, long long def, long long lo, long long hi, long long *out) {
    char buf[64];
    int got = qs_get(r->q, key, buf, sizeof buf);
    if (got == 0 || (got == 1 && buf[0] == '\0')) {
        *out = def;
        return 1;
    }
    long long v;
    if (got < 0 || !parse_long(buf, &v) || v < lo || v > hi) {
        snprintf(r->err, sizeof r->err, "%s must be a whole number from %lld to %lld", key, lo, hi);
        return 0;
    }
    *out = v;
    return 1;
}

static int p_num(Req *r, const char *key, double def, double lo, double hi, double *out) {
    char buf[64];
    int got = qs_get(r->q, key, buf, sizeof buf);
    if (got == 0 || (got == 1 && buf[0] == '\0')) {
        *out = def;
        return 1;
    }
    double v;
    if (got < 0 || !parse_double(buf, &v) || v < lo || v > hi) {
        snprintf(r->err, sizeof r->err, "%s must be a number from %g to %g", key, lo, hi);
        return 0;
    }
    *out = v;
    return 1;
}

/* Copies a short text parameter; returns def when absent. */
static const char *p_str(Req *r, const char *key, const char *def, char *buf, size_t len) {
    int got = qs_get(r->q, key, buf, len);
    if (got == 0 || (got == 1 && buf[0] == '\0')) return def;
    if (got < 0) {
        snprintf(r->err, sizeof r->err, "%s is too long", key);
        return NULL;
    }
    return buf;
}

static int p_alg(Req *r, const char *def, AlgId *out) {
    char buf[32];
    const char *k = p_str(r, "alg", def, buf, sizeof buf);
    if (!k) return 0;
    int a = alg_from_key(k);
    if (a < 0) {
        snprintf(r->err, sizeof r->err,
                 "unknown alg \"%.40s\": use fifo, opt, lru_stack, lru, clock, eclock, lfu, mfu or aging", k);
        return 0;
    }
    *out = (AlgId)a;
    return 1;
}

/* Reads the reference string from refs=..., or generates one from gen=... */
static int p_refs(Req *r, int addr_mode, Access *out, int *n) {
    char kind[16];
    int has_gen = qs_get(r->q, "gen", kind, sizeof kind);
    if (has_gen == 1 && kind[0]) {
        if (addr_mode) {
            snprintf(r->err, sizeof r->err, "gen cannot be combined with mode=addr");
            return 0;
        }
        int k = gen_kind_from_key(kind);
        if (k < 0) {
            snprintf(r->err, sizeof r->err, "gen must be random, locality or loop");
            return 0;
        }
        GenConfig g;
        gen_default(&g);
        long long v;
        double d;
        g.kind = (GenKind)k;
        if (!p_int(r, "n", 30, 1, MAX_REFS, &v)) return 0;
        g.n = (int)v;
        if (!p_int(r, "pages", 10, 1, 1000, &v)) return 0;
        g.pages = (int)v;
        if (!p_int(r, "ws", 4, 1, 1000, &v)) return 0;
        g.ws = (int)v;
        if (!p_int(r, "phase", 10, 1, MAX_REFS, &v)) return 0;
        g.phase = (int)v;
        if (!p_num(r, "noise", 0.1, 0, 1, &d)) return 0;
        g.noise = d;
        if (!p_num(r, "write", 0, 0, 1, &d)) return 0;
        g.write_p = d;
        if (!p_int(r, "seed", 42, 0, 4294967295LL, &v)) return 0;
        g.seed = (unsigned)v;
        gen_refs(&g, out);
        *n = g.n;
        return 1;
    }
    char *buf = malloc(REFS_PARAM_MAX);
    if (!buf) abort();
    int got = qs_get(r->q, "refs", buf, REFS_PARAM_MAX);
    int ok = 0;
    if (got == 0) snprintf(r->err, sizeof r->err, "refs is required (or gen=random|locality|loop)");
    else if (got < 0) snprintf(r->err, sizeof r->err, "refs is too long");
    else ok = parse_refs(buf, addr_mode, out, MAX_REFS, n, r->err, sizeof r->err);
    free(buf);
    return ok;
}

static int fail(SBuf *out, const char *msg, int status) {
    sb_reset(out);
    sb_puts(out, "{\"error\":");
    sb_json_str(out, msg);
    sb_puts(out, "}");
    return status;
}

static void json_alg(SBuf *o, AlgId a) {
    const AlgInfo *i = &ALG_INFO[a];
    sb_puts(o, "{\"key\":");
    sb_json_str(o, i->key);
    sb_puts(o, ",\"name\":");
    sb_json_str(o, i->name);
    sb_puts(o, ",\"ds\":");
    sb_json_str(o, i->ds);
    sb_puts(o, ",\"unit\":");
    sb_json_str(o, i->unit);
    sb_puts(o, ",\"complexity\":");
    sb_json_str(o, i->complexity);
    sb_puts(o, ",\"summary\":");
    sb_json_str(o, i->summary);
    sb_printf(o, ",\"needs_future\":%s}", i->needs_future ? "true" : "false");
}

static int ceil_log2(long long v) {
    int b = 0;
    while ((1LL << b) < v) b++;
    return b;
}

/* ---------- endpoints ---------- */

static int ep_algorithms(SBuf *o) {
    sb_puts(o, "{\"algorithms\":[");
    for (int a = 0; a < ALG_COUNT; a++) {
        if (a) sb_putc(o, ',');
        json_alg(o, (AlgId)a);
    }
    sb_puts(o, "],\"page_tables\":[");
    for (int k = 0; k < PT_COUNT; k++) {
        if (k) sb_putc(o, ',');
        sb_puts(o, "{\"key\":");
        sb_json_str(o, PT_INFO[k].key);
        sb_puts(o, ",\"name\":");
        sb_json_str(o, PT_INFO[k].name);
        sb_puts(o, ",\"ds\":");
        sb_json_str(o, PT_INFO[k].ds);
        sb_putc(o, '}');
    }
    sb_puts(o, "]}");
    return 200;
}

static void json_refs(SBuf *o, const Access *refs, int n) {
    sb_putc(o, '"');
    for (int i = 0; i < n; i++) sb_printf(o, "%s%d%s", i ? "," : "", refs[i].page, refs[i].write ? "w" : "");
    sb_putc(o, '"');
}

static int ep_generate(Req *r, SBuf *o, Access *refs) {
    char kind[16];
    if (qs_get(r->q, "gen", kind, sizeof kind) != 1 || !kind[0]) {
        snprintf(r->err, sizeof r->err, "gen is required: random, locality or loop");
        return 400;
    }
    int n;
    if (!p_refs(r, 0, refs, &n)) return 400;
    sb_puts(o, "{\"refs\":");
    json_refs(o, refs, n);
    sb_printf(o, ",\"n\":%d}", n);
    return 200;
}

/* Reads the MMU settings and, in address mode, turns addresses into pages. */
static int read_mmu(Req *r, Access *refs, int n, int addr_mode, MmuConfig *m) {
    mmu_default_config(m);
    char buf[16];
    long long v;
    double d;
    const char *pt = p_str(r, "pt", "multi", buf, sizeof buf);
    if (!pt) return 0;
    int k = pt_from_key(pt);
    if (k < 0) {
        snprintf(r->err, sizeof r->err, "pt must be single, multi, hashed or inverted");
        return 0;
    }
    m->pt = (PTKind)k;
    if (!p_int(r, "levels", 2, 2, 3, &v)) return 0;
    m->levels = (int)v;
    if (!p_int(r, "buckets", 8, 1, 4096, &v)) return 0;
    m->buckets = (int)v;
    if (!p_int(r, "tlb", 4, 0, 64, &v)) return 0;
    m->tlb_size = (int)v;
    if (!p_int(r, "page_size", 4096, 16, 1 << 20, &v)) return 0;
    if (v & (v - 1)) {
        snprintf(r->err, sizeof r->err, "page_size must be a power of two");
        return 0;
    }
    m->page_size = (long)v;
    if (!p_num(r, "tlb_ns", 10, 0, 1e6, &d)) return 0;
    m->tlb_ns = d;
    if (!p_num(r, "mem_ns", 100, 1, 1e6, &d)) return 0;
    m->mem_ns = d;
    if (!p_num(r, "fault_ms", 8, 0, 1000, &d)) return 0;
    m->fault_ns = d * 1e6;

    int offset_bits = ceil_log2(m->page_size);
    long long max_ref = 0;
    for (int i = 0; i < n; i++) {
        long long x = addr_mode ? refs[i].addr : refs[i].page;
        if (x > max_ref) max_ref = x;
    }
    /* Default width: just enough to hold the largest reference. */
    int need = addr_mode ? ceil_log2(max_ref + 1) : offset_bits + ceil_log2(max_ref + 1);
    if (need < offset_bits + 4) need = offset_bits + 4; /* at least 16 pages */
    if (!p_int(r, "va_bits", need, 8, 32, &v)) return 0;
    m->va_bits = (int)v;
    if (m->va_bits <= offset_bits) {
        snprintf(r->err, sizeof r->err, "va_bits must be larger than the %d offset bits of a %ld-byte page",
                 offset_bits, m->page_size);
        return 0;
    }
    long vpages = (long)((1LL << m->va_bits) / m->page_size);
    if (vpages > MAX_VPAGES) {
        snprintf(r->err, sizeof r->err,
                 "the address space has %ld pages; the simulator allows at most %ld (use a bigger page or fewer va_bits)",
                 vpages, MAX_VPAGES);
        return 0;
    }
    for (int i = 0; i < n; i++) {
        if (addr_mode) {
            if (refs[i].addr >= (1LL << m->va_bits)) {
                snprintf(r->err, sizeof r->err, "address %lld does not fit in %d bits", refs[i].addr, m->va_bits);
                return 0;
            }
            refs[i].page = (int)(refs[i].addr / m->page_size);
        } else if (refs[i].page >= vpages) {
            snprintf(r->err, sizeof r->err, "page %d is outside the %ld-page address space", refs[i].page, vpages);
            return 0;
        }
    }
    return 1;
}

static void json_mmu(SBuf *o, const SimResult *s, const MmuConfig *m) {
    double h = (s->tlb_hits + s->tlb_misses) ? (double)s->tlb_hits / (s->tlb_hits + s->tlb_misses) : 0;
    double L = s->walks ? (double)s->walk_refs / s->walks : 0;
    double t = m->tlb_size ? m->tlb_ns : 0;
    double formula = h * (t + m->mem_ns) + (1 - h) * (t + L * m->mem_ns + m->mem_ns);
    double p = s->n ? (double)s->faults / s->n : 0;
    sb_puts(o, "{\"page_table\":");
    sb_json_str(o, PT_INFO[m->pt].key);
    sb_printf(o, ",\"levels\":%d,\"level_bits\":[", s->pt_levels);
    for (int l = 0; l < s->pt_levels; l++) sb_printf(o, "%s%d", l ? "," : "", s->pt_level_bits[l]);
    sb_printf(o, "],\"offset_bits\":%d,\"va_bits\":%d,\"page_size\":%ld,\"vpages\":%ld,", ceil_log2(m->page_size),
              m->va_bits, m->page_size, s->vpages);
    sb_printf(o, "\"tlb_size\":%d,\"tlb_hits\":%ld,\"tlb_misses\":%ld,\"tlb_hit_ratio\":", m->tlb_size, s->tlb_hits,
              s->tlb_misses);
    sb_json_num(o, h);
    sb_puts(o, ",\"avg_walk_refs\":");
    sb_json_num(o, L);
    sb_printf(o, ",\"pt_bytes\":%llu,\"tlb_ns\":", (unsigned long long)s->pt_bytes);
    sb_json_num(o, m->tlb_ns);
    sb_puts(o, ",\"mem_ns\":");
    sb_json_num(o, m->mem_ns);
    sb_puts(o, ",\"fault_ms\":");
    sb_json_num(o, m->fault_ns / 1e6);
    sb_puts(o, ",\"eat_formula_ns\":");
    sb_json_num(o, formula);
    sb_puts(o, ",\"eat_memory_ns\":");
    sb_json_num(o, s->n ? s->mem_ns_total / s->n : 0);
    sb_puts(o, ",\"eat_total_ns\":");
    sb_json_num(o, s->n ? (s->mem_ns_total + s->fault_ns_total) / s->n : 0);
    sb_puts(o, ",\"fault_rate\":");
    sb_json_num(o, p);
    sb_putc(o, '}');
}

static int ep_simulate(Req *r, SBuf *o, Access *refs) {
    AlgId alg;
    long long frames;
    char mbuf[16];
    if (!p_alg(r, "lru", &alg)) return 400;
    if (!p_int(r, "frames", 3, 1, SIM_MAX_FRAMES, &frames)) return 400;
    const char *mode = p_str(r, "mode", "pages", mbuf, sizeof mbuf);
    if (!mode) return 400;
    int addr_mode = strcmp(mode, "addr") == 0;
    if (!addr_mode && strcmp(mode, "pages") != 0) {
        snprintf(r->err, sizeof r->err, "mode must be pages or addr");
        return 400;
    }
    int n;
    if (!p_refs(r, addr_mode, refs, &n)) return 400;
    MmuConfig m;
    if (!read_mmu(r, refs, n, addr_mode, &m)) return 400;

    SimResult s;
    if (!sim_run(alg, (int)frames, refs, n, &m, 1, &s)) {
        snprintf(r->err, sizeof r->err, "the simulation could not run");
        return 400;
    }

    sb_puts(o, "{\"algorithm\":");
    json_alg(o, alg);
    sb_printf(o, ",\"frames\":%d,\"n\":%d,\"mode\":\"%s\",", s.frames, s.n, addr_mode ? "addr" : "pages");
    sb_printf(o, "\"summary\":{\"faults\":%ld,\"hits\":%ld,\"writebacks\":%ld,\"hit_ratio\":", s.faults, s.hits,
              s.writebacks);
    sb_json_num(o, (double)s.hits / n);
    sb_puts(o, ",\"fault_ratio\":");
    sb_json_num(o, (double)s.faults / n);
    sb_puts(o, "},\"mmu\":");
    json_mmu(o, &s, &m);

    /* Same input under each page-table organisation. */
    sb_puts(o, ",\"pt_compare\":[");
    for (int k = 0; k < PT_COUNT; k++) {
        MmuConfig mk = m;
        mk.pt = (PTKind)k;
        SimResult sk;
        sim_run(alg, (int)frames, refs, n, &mk, 0, &sk);
        if (k) sb_putc(o, ',');
        sb_puts(o, "{\"key\":");
        sb_json_str(o, PT_INFO[k].key);
        sb_puts(o, ",\"name\":");
        sb_json_str(o, PT_INFO[k].name);
        sb_puts(o, ",\"ds\":");
        sb_json_str(o, PT_INFO[k].ds);
        sb_printf(o, ",\"bytes\":%llu,\"avg_walk_refs\":", (unsigned long long)sk.pt_bytes);
        sb_json_num(o, sk.walks ? (double)sk.walk_refs / sk.walks : 0);
        sb_puts(o, ",\"eat_memory_ns\":");
        sb_json_num(o, sk.mem_ns_total / n);
        sb_putc(o, '}');
        sim_result_free(&sk);
    }

    sb_puts(o, "],\"steps\":[");
    for (int i = 0; i < n; i++) {
        const Step *st = &s.steps[i];
        if (i) sb_putc(o, ',');
        sb_printf(o, "{\"page\":%d,\"w\":%d,\"hit\":%d,\"slot\":%d,\"victim\":%d,\"wb\":%d,\"tlb\":%d,\"walk\":%d,",
                  st->page, st->write, st->hit, st->slot, st->victim, st->writeback, st->tlb_hit, st->walk_refs);
        sb_puts(o, "\"ns\":");
        sb_json_num(o, st->ns);
        if (st->addr >= 0) sb_printf(o, ",\"addr\":%lld,\"offset\":%lld,\"phys\":%lld", st->addr, st->offset, st->phys);
        sb_puts(o, ",\"frames\":[");
        for (int f = 0; f < s.frames; f++) sb_printf(o, "%s%d", f ? "," : "", st->frames[f]);
        sb_puts(o, "],\"dirty\":[");
        for (int f = 0; f < s.frames; f++) sb_printf(o, "%s%d", f ? "," : "", st->dirty[f]);
        sb_puts(o, "],\"state\":");
        sb_json_str(o, st->state);
        sb_putc(o, '}');
    }
    sb_puts(o, "]}");
    sim_result_free(&s);
    return 200;
}

static int ep_compare(Req *r, SBuf *o, Access *refs) {
    long long frames;
    if (!p_int(r, "frames", 3, 1, CMP_MAX_FRAMES, &frames)) return 400;
    int n;
    if (!p_refs(r, 0, refs, &n)) return 400;

    SimResult res[ALG_COUNT];
    long best = -1;
    for (int a = 0; a < ALG_COUNT; a++) {
        sim_run((AlgId)a, (int)frames, refs, n, NULL, 0, &res[a]);
        if (!ALG_INFO[a].needs_future && (best < 0 || res[a].faults < best)) best = res[a].faults;
    }
    long opt_faults = res[ALG_OPT].faults;
    sb_printf(o, "{\"frames\":%lld,\"n\":%d,\"refs\":", frames, n);
    json_refs(o, refs, n);
    sb_puts(o, ",\"results\":[");
    for (int a = 0; a < ALG_COUNT; a++) {
        if (a) sb_putc(o, ',');
        sb_puts(o, "{\"algorithm\":");
        json_alg(o, (AlgId)a);
        sb_printf(o, ",\"faults\":%ld,\"hits\":%ld,\"writebacks\":%ld,\"hit_ratio\":", res[a].faults, res[a].hits,
                  res[a].writebacks);
        sb_json_num(o, (double)res[a].hits / n);
        sb_puts(o, ",\"runtime_us\":");
        sb_json_num(o, res[a].runtime_ns / 1000.0);
        sb_printf(o, ",\"best\":%s}", (!ALG_INFO[a].needs_future && res[a].faults == best) ? "true" : "false");
        sim_result_free(&res[a]);
    }
    sb_printf(o, "],\"opt_faults\":%ld,\"best_faults\":%ld}", opt_faults, best);
    return 200;
}

static int ep_belady(Req *r, SBuf *o, Access *refs) {
    long long maxf;
    if (!p_int(r, "max_frames", 7, 1, BELADY_MAX_FRAMES, &maxf)) return 400;
    int n;
    if (!p_refs(r, 0, refs, &n)) return 400;
    BeladyResult *b = malloc(sizeof *b);
    if (!b) abort();
    belady_run(refs, n, (int)maxf, b);
    sb_printf(o, "{\"max_frames\":%d,\"n\":%d,\"refs\":", b->max_frames, n);
    json_refs(o, refs, n);
    sb_puts(o, ",\"curves\":[");
    for (int a = 0; a < ALG_COUNT; a++) {
        if (a) sb_putc(o, ',');
        sb_puts(o, "{\"algorithm\":");
        json_alg(o, (AlgId)a);
        sb_puts(o, ",\"faults\":[");
        for (int f = 1; f <= b->max_frames; f++) sb_printf(o, "%s%ld", f > 1 ? "," : "", b->faults[a][f]);
        sb_puts(o, "],\"anomalies\":[");
        int first = 1;
        for (int f = 2; f <= b->max_frames; f++) {
            if (b->faults[a][f] > b->faults[a][f - 1]) {
                sb_printf(o, "%s{\"from\":%d,\"to\":%d,\"faults_from\":%ld,\"faults_to\":%ld}", first ? "" : ",",
                          f - 1, f, b->faults[a][f - 1], b->faults[a][f]);
                first = 0;
            }
        }
        sb_puts(o, "]}");
    }
    sb_puts(o, "]}");
    free(b);
    return 200;
}

static int ep_workingset(Req *r, SBuf *o, Access *refs) {
    long long delta;
    if (!p_int(r, "delta", 4, 1, 1000, &delta)) return 400;
    int n;
    if (!p_refs(r, 0, refs, &n)) return 400;
    WSResult ws;
    int with_sets = n <= WS_SETS_MAX_N;
    ws_compute(refs, n, (int)delta, with_sets, &ws);
    sb_printf(o, "{\"delta\":%lld,\"n\":%d,\"refs\":", delta, n);
    json_refs(o, refs, n);
    sb_puts(o, ",\"avg\":");
    sb_json_num(o, ws.avg);
    sb_printf(o, ",\"max\":%d,\"sizes\":[", ws.max);
    for (int t = 0; t < n; t++) sb_printf(o, "%s%d", t ? "," : "", ws.size[t]);
    sb_puts(o, "]");
    if (with_sets) {
        sb_puts(o, ",\"sets\":[");
        for (int t = 0; t < n; t++) {
            sb_puts(o, t ? ",[" : "[");
            for (int k = 0; k < ws.set_len[t]; k++) sb_printf(o, "%s%d", k ? "," : "", ws.set[t][k]);
            sb_putc(o, ']');
        }
        sb_putc(o, ']');
    }
    sb_putc(o, '}');
    ws_free(&ws);
    return 200;
}

static int ep_thrashing(Req *r, SBuf *o) {
    MPConfig c;
    mp_default(&c);
    long long v;
    double d;
    char buf[16];
    AlgId alg;
    if (!p_alg(r, "lru", &alg)) return 400;
    if (ALG_INFO[alg].needs_future) {
        snprintf(r->err, sizeof r->err, "OPT needs the future reference string, which a multiprogrammed system cannot know");
        return 400;
    }
    c.alg = alg;
    if (!p_int(r, "frames", c.total_frames, 4, 512, &v)) return 400;
    c.total_frames = (int)v;
    if (!p_int(r, "max_procs", c.max_procs, 1, MP_MAX_PROCS, &v)) return 400;
    c.max_procs = (int)v;
    if (c.max_procs > c.total_frames) c.max_procs = c.total_frames;
    if (!p_int(r, "len", c.len, 100, 20000, &v)) return 400;
    c.len = (int)v;
    if (!p_int(r, "ws", c.ws, 1, 64, &v)) return 400;
    c.ws = (int)v;
    if (!p_int(r, "phase", c.phase, 10, 20000, &v)) return 400;
    c.phase = (int)v;
    if (!p_num(r, "noise", c.noise, 0, 1, &d)) return 400;
    c.noise = d;
    if (!p_num(r, "write", c.write_p, 0, 1, &d)) return 400;
    c.write_p = d;
    if (!p_int(r, "disk", c.disk_time, 1, 500, &v)) return 400;
    c.disk_time = (int)v;
    if (!p_int(r, "quantum", c.quantum, 1, 1000, &v)) return 400;
    c.quantum = (int)v;
    if (!p_int(r, "seed", c.seed, 0, 4294967295LL, &v)) return 400;
    c.seed = (unsigned)v;
    const char *scope = p_str(r, "scope", "local", buf, sizeof buf);
    if (!scope) return 400;
    if (strcmp(scope, "local") && strcmp(scope, "global")) {
        snprintf(r->err, sizeof r->err, "scope must be local or global");
        return 400;
    }
    c.global = strcmp(scope, "global") == 0;
    char abuf[16];
    const char *alloc = p_str(r, "alloc", "equal", abuf, sizeof abuf);
    if (!alloc) return 400;
    if (strcmp(alloc, "equal") && strcmp(alloc, "proportional")) {
        snprintf(r->err, sizeof r->err, "alloc must be equal or proportional");
        return 400;
    }
    c.proportional = strcmp(alloc, "proportional") == 0;

    sb_puts(o, "{\"algorithm\":");
    json_alg(o, alg);
    sb_printf(o, ",\"frames\":%d,\"scope\":\"%s\",\"alloc\":\"%s\",\"disk\":%d,\"ws\":%d,\"points\":[",
              c.total_frames, c.global ? "global" : "local", c.proportional ? "proportional" : "equal", c.disk_time,
              c.ws);
    int peak = 0;
    double peak_u = -1;
    for (int d2 = 1; d2 <= c.max_procs; d2++) {
        MPPoint p;
        mp_run(&c, d2, &p);
        if (p.utilization > peak_u) {
            peak_u = p.utilization;
            peak = d2;
        }
        if (d2 > 1) sb_putc(o, ',');
        sb_printf(o, "{\"procs\":%d,\"utilization\":", p.procs);
        sb_json_num(o, p.utilization);
        sb_puts(o, ",\"disk_util\":");
        sb_json_num(o, p.disk_util);
        sb_printf(o, ",\"faults\":%ld,\"accesses\":%ld,\"time\":%ld,\"fault_rate\":", p.faults, p.accesses, p.time);
        sb_json_num(o, p.fault_rate);
        sb_printf(o, ",\"min_alloc\":%d,\"max_alloc\":%d,\"wss_demand\":", p.min_alloc, p.max_alloc);
        sb_json_num(o, p.wss_demand);
        sb_putc(o, '}');
    }
    sb_printf(o, "],\"peak\":{\"procs\":%d,\"utilization\":", peak);
    sb_json_num(o, peak_u);
    sb_puts(o, "}}");
    return 200;
}

static int ep_benchmark(Req *r, SBuf *o) {
    long long n;
    if (!p_int(r, "n", 20000, 1000, 100000, &n)) return 400;
    BenchResult b;
    bench_run((int)n, 1234, &b);
    sb_printf(o, "{\"n\":%d,\"algorithms\":[", b.n);
    for (int a = 0; a < ALG_COUNT; a++) {
        if (a) sb_putc(o, ',');
        json_alg(o, (AlgId)a);
    }
    sb_puts(o, "],\"rows\":[");
    for (int s = 0; s < BENCH_SIZES; s++) {
        if (s) sb_putc(o, ',');
        sb_printf(o, "{\"frames\":%d,\"ns_per_ref\":{", b.frames[s]);
        for (int a = 0; a < ALG_COUNT; a++) {
            if (a) sb_putc(o, ',');
            sb_json_str(o, ALG_INFO[a].key);
            sb_putc(o, ':');
            sb_json_num(o, b.ns_per_ref[s][a]);
        }
        sb_puts(o, "}}");
    }
    sb_puts(o, "]}");
    return 200;
}

int api_dispatch(const char *path, const char *query, SBuf *out) {
    Req r = {query ? query : "", ""};
    Access *refs = malloc(sizeof(Access) * MAX_REFS);
    if (!refs) abort();
    int status;

    if (strcmp(path, "/api/algorithms") == 0) status = ep_algorithms(out);
    else if (strcmp(path, "/api/generate") == 0) status = ep_generate(&r, out, refs);
    else if (strcmp(path, "/api/simulate") == 0) status = ep_simulate(&r, out, refs);
    else if (strcmp(path, "/api/compare") == 0) status = ep_compare(&r, out, refs);
    else if (strcmp(path, "/api/belady") == 0) status = ep_belady(&r, out, refs);
    else if (strcmp(path, "/api/workingset") == 0) status = ep_workingset(&r, out, refs);
    else if (strcmp(path, "/api/thrashing") == 0) status = ep_thrashing(&r, out);
    else if (strcmp(path, "/api/benchmark") == 0) status = ep_benchmark(&r, out);
    else status = fail(out, "no such API endpoint", 404);

    if (status == 400) fail(out, r.err[0] ? r.err : "bad request", 400);
    free(refs);
    return status;
}
