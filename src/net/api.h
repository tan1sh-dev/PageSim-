/*
 * api.h - JSON API used by the web frontend. Every endpoint is a read-only
 * GET: it runs a simulation from the query parameters and returns JSON.
 * Nothing is stored on the server.
 *
 *   GET /api/algorithms   algorithm and page-table catalogue
 *   GET /api/generate     generate a reference string
 *   GET /api/simulate     step-by-step run of one algorithm + MMU/TLB/EAT
 *   GET /api/compare      every algorithm on the same input
 *   GET /api/belady       faults vs frames for every algorithm
 *   GET /api/workingset   working-set size over time
 *   GET /api/thrashing    CPU utilisation vs degree of multiprogramming
 *   GET /api/benchmark    measured cost per reference vs frame count
 */
#ifndef API_H
#define API_H

#include "../util/sbuf.h"

/* Writes the JSON body into out and returns the HTTP status code. */
int api_dispatch(const char *path, const char *query, SBuf *out);

#endif
