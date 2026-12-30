/*
 * PageSim - Virtual Memory and Page Replacement Simulator
 *
 * Usage:
 *   pagesim                                interactive menu
 *   pagesim serve [port] [frontend-dir]    start the web UI (default 8080)
 *   pagesim run <alg> <frames> "<refs>"    step-by-step frame table
 *   pagesim compare <frames> "<refs>"      every algorithm side by side
 *   pagesim belady "<refs>" [max-frames]   faults vs frames
 *   pagesim help
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/analysis.h"
#include "core/sim.h"
#include "net/http.h"
#include "os/multiprog.h"
#include "os/refgen.h"
#include "os/workingset.h"
#include "util/parse.h"

#define COLS 20

static const char *TEXTBOOK = "7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1";
static const char *BELADY = "1,2,3,4,1,2,5,1,2,3,4,5";

static void print_algs(void) {
    printf("  %-10s %-24s %-40s %s\n", "key", "algorithm", "data structure", "cost/ref");
    for (int a = 0; a < ALG_COUNT; a++)
        printf("  %-10s %-24s %-40s %s\n", ALG_INFO[a].key, ALG_INFO[a].name, ALG_INFO[a].ds, ALG_INFO[a].complexity);
}

static int load_refs(const char *s, Access *refs, int *n) {
    char err[256];
    if (!parse_refs(s, 0, refs, MAX_REFS, n, err, sizeof err)) {
        printf("  error: %s\n", err);
        return 0;
    }
    return 1;
}

/* Prints the classic textbook table: one column per reference, one row per frame. */
static void print_table(const SimResult *r) {
    for (int start = 0; start < r->n; start += COLS) {
        int end = start + COLS < r->n ? start + COLS : r->n;
        printf("\n  %-7s", "ref");
        for (int i = start; i < end; i++) printf("%4d%c", r->steps[i].page, r->steps[i].write ? 'w' : ' ');
        printf("\n  %-7s", "");
        for (int i = start; i < end; i++) printf("-----");
        for (int f = 0; f < r->frames; f++) {
            printf("\n  F%-6d", f);
            for (int i = start; i < end; i++) {
                int p = r->steps[i].frames[f];
                if (p < 0) printf("    ");
                else printf("%4d", p);
                putchar(r->steps[i].dirty[f] && p >= 0 ? '\'' : ' ');
            }
        }
        printf("\n  %-7s", "fault");
        for (int i = start; i < end; i++) printf("%4s ", r->steps[i].hit ? "" : "*");
        printf("\n  %-7s", "victim");
        for (int i = start; i < end; i++) {
            if (r->steps[i].victim >= 0) printf("%4d ", r->steps[i].victim);
            else printf("     ");
        }
        printf("\n");
    }
    printf("\n  (* = page fault, ' = dirty page)\n");
}

static void cmd_run(AlgId alg, int frames, const Access *refs, int n, int verbose) {
    SimResult r;
    if (!sim_run(alg, frames, refs, n, NULL, 1, &r)) {
        printf("  error: cannot run with %d frames\n", frames);
        return;
    }
    printf("\n  %s with %d frames  [%s, %s]\n", ALG_INFO[alg].name, frames, ALG_INFO[alg].ds, ALG_INFO[alg].unit);
    print_table(&r);
    if (verbose) {
        printf("\n  Data structure after each reference:\n");
        for (int i = 0; i < n; i++)
            printf("  t=%-3d ref %-5d %-6s %s\n", i + 1, r.steps[i].page, r.steps[i].hit ? "hit" : "FAULT",
                   r.steps[i].state);
    }
    printf("\n  Page faults: %ld   Hits: %ld   Hit ratio: %.2f%%   Write-backs: %ld\n", r.faults, r.hits,
           100.0 * r.hits / n, r.writebacks);
    sim_result_free(&r);
}

static void cmd_compare(int frames, const Access *refs, int n) {
    printf("\n  %-24s %8s %8s %10s %12s\n", "algorithm", "faults", "hits", "hit ratio", "write-backs");
    for (int a = 0; a < ALG_COUNT; a++) {
        SimResult r;
        sim_run((AlgId)a, frames, refs, n, NULL, 0, &r);
        printf("  %-24s %8ld %8ld %9.1f%% %12ld\n", ALG_INFO[a].name, r.faults, r.hits, 100.0 * r.hits / n,
               r.writebacks);
        sim_result_free(&r);
    }
}

static void cmd_belady(const Access *refs, int n, int maxf) {
    BeladyResult *b = malloc(sizeof *b);
    if (!b) abort();
    belady_run(refs, n, maxf, b);
    printf("\n  %-24s", "frames ->");
    for (int f = 1; f <= b->max_frames; f++) printf("%5d", f);
    printf("\n");
    for (int a = 0; a < ALG_COUNT; a++) {
        printf("  %-24s", ALG_INFO[a].name);
        for (int f = 1; f <= b->max_frames; f++) printf("%5ld", b->faults[a][f]);
        if (b->anomalies[a]) printf("   <- Belady's anomaly");
        printf("\n");
    }
    free(b);
}

static void cmd_workingset(const Access *refs, int n, int delta) {
    WSResult ws;
    if (!ws_compute(refs, n, delta, 1, &ws)) return;
    printf("\n  Working set with window delta = %d\n", delta);
    for (int t = 0; t < n; t++) {
        printf("  t=%-3d ref %-4d |WS|=%-3d {", t + 1, refs[t].page, ws.size[t]);
        for (int k = 0; k < ws.set_len[t]; k++) printf("%s%d", k ? "," : "", ws.set[t][k]);
        printf("}\n");
    }
    printf("  average |WS| = %.2f, max = %d\n", ws.avg, ws.max);
    ws_free(&ws);
}

static void cmd_thrashing(int global) {
    MPConfig c;
    mp_default(&c);
    c.global = global;
    printf("\n  %d frames, LRU, %s replacement, working set ~%d pages per process\n", c.total_frames,
           global ? "global" : "local", c.ws);
    printf("  %6s %10s %10s %12s %14s\n", "procs", "CPU util", "disk util", "fault rate", "WS demand");
    for (int d = 1; d <= c.max_procs; d++) {
        MPPoint p;
        mp_run(&c, d, &p);
        int bar = (int)(p.utilization * 40);
        printf("  %6d %9.1f%% %9.1f%% %11.2f%% %8.1f/%-4d ", d, 100 * p.utilization, 100 * p.disk_util,
               100 * p.fault_rate, p.wss_demand, c.total_frames);
        for (int i = 0; i < bar; i++) putchar('#');
        printf("%s\n", p.wss_demand > c.total_frames ? "  thrashing" : "");
    }
}

static void read_line(const char *prompt, char *buf, size_t len) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, (int)len, stdin)) {
        buf[0] = '\0';
        return;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
}

static int read_int(const char *prompt, int def, int lo, int hi) {
    char buf[64];
    for (;;) {
        read_line(prompt, buf, sizeof buf);
        if (!buf[0]) return def;
        long long v;
        if (parse_long(buf, &v) && v >= lo && v <= hi) return (int)v;
        printf("  please enter a number from %d to %d\n", lo, hi);
    }
}

static int read_refs(Access *refs, int *n) {
    char buf[8192];
    printf("  Reference string (e.g. 7,0,1,2w,0) - Enter for the textbook example,\n");
    read_line("  or type 'gen' to generate one: ", buf, sizeof buf);
    if (!buf[0]) strcpy(buf, TEXTBOOK);
    if (strcmp(buf, "gen") == 0) {
        GenConfig g;
        gen_default(&g);
        g.kind = (GenKind)(read_int("  kind: 0=random 1=locality 2=loop [1]: ", 1, 0, 2));
        g.n = read_int("  length [30]: ", 30, 1, MAX_REFS);
        g.pages = read_int("  distinct pages [10]: ", 10, 1, 1000);
        g.seed = (unsigned)read_int("  seed [42]: ", 42, 0, 1000000);
        gen_refs(&g, refs);
        *n = g.n;
        printf("  generated:");
        for (int i = 0; i < *n; i++) printf("%s%d", i ? "," : " ", refs[i].page);
        printf("\n");
        return 1;
    }
    return load_refs(buf, refs, n);
}

static int pick_alg(void) {
    print_algs();
    char buf[64];
    read_line("  algorithm key [lru]: ", buf, sizeof buf);
    if (!buf[0]) return ALG_LRU;
    int a = alg_from_key(buf);
    if (a < 0) printf("  unknown algorithm\n");
    return a;
}

static void menu(void) {
    Access *refs = malloc(sizeof(Access) * MAX_REFS);
    if (!refs) abort();
    for (;;) {
        printf("\n  ===== PageSim: Page Replacement Simulator =====\n"
               "  1. Run one algorithm (step-by-step table)\n"
               "  2. Compare all algorithms\n"
               "  3. Belady's anomaly analysis\n"
               "  4. Working-set model\n"
               "  5. Thrashing demo (multiprogramming)\n"
               "  6. Start the web interface\n"
               "  0. Exit\n");
        int choice = read_int("  choice: ", -1, -1, 6);
        int n, frames;
        switch (choice) {
        case 1: {
            int a = pick_alg();
            if (a < 0 || !read_refs(refs, &n)) break;
            frames = read_int("  frames [3]: ", 3, 1, 64);
            cmd_run((AlgId)a, frames, refs, n, 1);
            break;
        }
        case 2:
            if (!read_refs(refs, &n)) break;
            frames = read_int("  frames [3]: ", 3, 1, 1024);
            cmd_compare(frames, refs, n);
            break;
        case 3: {
            char buf[8192];
            read_line("  Reference string - Enter for 1,2,3,4,1,2,5,1,2,3,4,5: ", buf, sizeof buf);
            if (!load_refs(buf[0] ? buf : BELADY, refs, &n)) break;
            cmd_belady(refs, n, read_int("  max frames [7]: ", 7, 1, BELADY_MAX_FRAMES));
            break;
        }
        case 4:
            if (!read_refs(refs, &n)) break;
            cmd_workingset(refs, n, read_int("  window delta [4]: ", 4, 1, 1000));
            break;
        case 5:
            cmd_thrashing(read_int("  replacement scope: 0=local 1=global [0]: ", 0, 0, 1));
            break;
        case 6:
            free(refs);
            exit(http_serve(read_int("  port [8080]: ", 8080, 1, 65535), "frontend"));
        case 0:
        case -1:
            free(refs);
            return;
        }
    }
}

static void usage(void) {
    printf("PageSim - page replacement simulator\n\n"
           "  pagesim                               interactive menu\n"
           "  pagesim serve [port] [frontend-dir]   web interface (default 8080, ./frontend)\n"
           "  pagesim run <alg> <frames> \"<refs>\"   step-by-step frame table\n"
           "  pagesim compare <frames> \"<refs>\"     all algorithms side by side\n"
           "  pagesim belady \"<refs>\" [max]         faults vs frames\n\n"
           "Algorithms:\n");
    print_algs();
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 2) {
        menu();
        return 0;
    }
    const char *cmd = argv[1];
    if (!strcmp(cmd, "serve")) {
        long long port = 8080;
        if (argc > 2 && (!parse_long(argv[2], &port) || port < 1 || port > 65535)) {
            fprintf(stderr, "port must be 1-65535\n");
            return 2;
        }
        return http_serve((int)port, argc > 3 ? argv[3] : "frontend");
    }
    Access *refs = malloc(sizeof(Access) * MAX_REFS);
    if (!refs) abort();
    int n, rc = 0;
    long long v;
    if (!strcmp(cmd, "run") && argc == 5) {
        int a = alg_from_key(argv[2]);
        if (a < 0 || !parse_long(argv[3], &v) || v < 1 || v > 64) {
            fprintf(stderr, "usage: pagesim run <alg> <frames 1-64> \"<refs>\"\n");
            rc = 2;
        } else if (load_refs(argv[4], refs, &n)) {
            cmd_run((AlgId)a, (int)v, refs, n, 0);
        } else {
            rc = 2;
        }
    } else if (!strcmp(cmd, "compare") && argc == 4) {
        if (!parse_long(argv[2], &v) || v < 1 || v > 1024) {
            fprintf(stderr, "frames must be 1-1024\n");
            rc = 2;
        } else if (load_refs(argv[3], refs, &n)) {
            cmd_compare((int)v, refs, n);
        } else {
            rc = 2;
        }
    } else if (!strcmp(cmd, "belady") && (argc == 3 || argc == 4)) {
        long long maxf = 7;
        if (argc == 4 && (!parse_long(argv[3], &maxf) || maxf < 1 || maxf > BELADY_MAX_FRAMES)) {
            fprintf(stderr, "max frames must be 1-%d\n", BELADY_MAX_FRAMES);
            rc = 2;
        } else if (load_refs(argv[2], refs, &n)) {
            cmd_belady(refs, n, (int)maxf);
        } else {
            rc = 2;
        }
    } else {
        usage();
        rc = strcmp(cmd, "help") ? 2 : 0;
    }
    free(refs);
    return rc;
}
