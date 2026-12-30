#include "multiprog.h"

#include <stdlib.h>
#include <string.h>

#include "../core/pager.h"
#include "../ds/queue.h"
#include "refgen.h"
#include "workingset.h"

#define KEY_SHIFT 16 /* global replacement key = pid << 16 | page */

void mp_default(MPConfig *c) {
    c->alg = ALG_LRU;
    c->total_frames = 48;
    c->max_procs = 14;
    c->len = 3000;
    c->ws = 6;
    c->phase = 300;
    c->noise = 0.01;
    c->write_p = 0.2;
    c->disk_time = 20;
    c->quantum = 10;
    c->global = 0;
    c->proportional = 0;
    c->seed = 7;
}

int mp_proc_pages(const MPConfig *c, int p) {
    /* Processes come in three sizes so proportional allocation matters. */
    return c->ws * 3 + (p % 3) * c->ws * 2;
}

void mp_allocate(int frames, int d, const int *sizes, int proportional, int *alloc) {
    if (!proportional) {
        for (int i = 0; i < d; i++) alloc[i] = frames / d + (i < frames % d ? 1 : 0);
        return;
    }
    long total = 0;
    for (int i = 0; i < d; i++) total += sizes[i];
    int given = 0;
    for (int i = 0; i < d; i++) {
        alloc[i] = (int)((long)sizes[i] * frames / total); /* a_i = s_i / S * m */
        if (alloc[i] < 1) alloc[i] = 1;
        given += alloc[i];
    }
    /* Hand out the frames lost to rounding, or take back extras given by
     * the minimum of 1, starting from the largest allocation. */
    for (int i = 0; given < frames; i = (i + 1) % d) {
        alloc[i]++;
        given++;
    }
    while (given > frames) {
        int big = 0;
        for (int i = 1; i < d; i++)
            if (alloc[i] > alloc[big]) big = i;
        if (alloc[big] <= 1) break;
        alloc[big]--;
        given--;
    }
}

int mp_run(const MPConfig *c, int d, MPPoint *out) {
    memset(out, 0, sizeof *out);
    if (d < 1 || d > MP_MAX_PROCS || d > c->total_frames || ALG_INFO[c->alg].needs_future) return 0;

    Access *refs[MP_MAX_PROCS];
    int sizes[MP_MAX_PROCS], alloc[MP_MAX_PROCS], pos[MP_MAX_PROCS];
    Pager *pagers[MP_MAX_PROCS] = {0};
    Pager *shared = NULL;

    for (int p = 0; p < d; p++) {
        sizes[p] = mp_proc_pages(c, p);
        refs[p] = malloc(sizeof(Access) * (size_t)c->len);
        if (!refs[p]) abort();
        GenConfig g;
        gen_default(&g);
        g.kind = GEN_LOCALITY;
        g.n = c->len;
        g.pages = sizes[p];
        g.ws = c->ws;
        g.phase = c->phase;
        g.noise = c->noise;
        g.write_p = c->write_p;
        g.seed = c->seed + (unsigned)p * 7919u;
        gen_refs(&g, refs[p]);
        pos[p] = 0;

        WSResult ws;
        /* Window of two locality-widths: long enough to see the whole
         * locality, short enough to not span two of them. */
        int delta = 2 * c->ws;
        if (delta > c->phase) delta = c->phase;
        if (ws_compute(refs[p], c->len, delta, 0, &ws)) {
            out->wss_demand += ws.avg;
            ws_free(&ws);
        }
    }

    mp_allocate(c->total_frames, d, sizes, c->proportional, alloc);
    out->min_alloc = out->max_alloc = alloc[0];
    for (int p = 0; p < d; p++) {
        if (alloc[p] < out->min_alloc) out->min_alloc = alloc[p];
        if (alloc[p] > out->max_alloc) out->max_alloc = alloc[p];
        if (!c->global) pagers[p] = pager_create(c->alg, alloc[p], NULL, 0);
    }
    if (c->global) shared = pager_create(c->alg, c->total_frames, NULL, 0);

    Queue ready, disk;
    q_init(&ready, d);
    q_init(&disk, d);
    for (int p = 0; p < d; p++) q_push(&ready, p);

    long time = 0, busy = 0, disk_busy = 0, faults = 0, accesses = 0;
    int done = 0, cur = -1, slice = 0, disk_cur = -1;
    long disk_done_at = 0;
    const long time_cap = 50000000L;

    while (done < d && time < time_cap) {
        /* Disk: finish the current request, then start the next one. */
        if (disk_cur >= 0 && time >= disk_done_at) {
            if (pos[disk_cur] >= c->len) done++;
            else q_push(&ready, disk_cur);
            disk_cur = -1;
        }
        if (disk_cur < 0 && disk.size > 0) {
            q_pop(&disk, &disk_cur);
            disk_done_at = time + c->disk_time;
        }
        if (disk_cur >= 0) disk_busy++;

        /* CPU: run the current process for one reference. */
        if (cur < 0 && ready.size > 0) {
            q_pop(&ready, &cur);
            slice = 0;
        }
        if (cur >= 0) {
            busy++;
            accesses++;
            const Access *a = &refs[cur][pos[cur]++];
            int hit = c->global
                          ? pager_access(shared, (cur << KEY_SHIFT) | a->page, a->write, NULL)
                          : pager_access(pagers[cur], a->page, a->write, NULL);
            if (!hit) {
                faults++;
                q_push(&disk, cur); /* blocked until the page arrives */
                cur = -1;
            } else if (pos[cur] >= c->len) {
                done++;
                cur = -1;
            } else if (++slice >= c->quantum) {
                q_push(&ready, cur); /* time slice over */
                cur = -1;
            }
        }
        time++;
    }

    out->procs = d;
    out->time = time;
    out->faults = faults;
    out->accesses = accesses;
    out->utilization = time ? (double)busy / time : 0;
    out->disk_util = time ? (double)disk_busy / time : 0;
    out->fault_rate = accesses ? (double)faults / accesses : 0;

    q_free(&ready);
    q_free(&disk);
    for (int p = 0; p < d; p++) {
        free(refs[p]);
        pager_free(pagers[p]);
    }
    pager_free(shared);
    return 1;
}
