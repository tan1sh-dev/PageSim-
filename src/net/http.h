/*
 * http.h - Minimal single-threaded HTTP/1.1 server (Winsock on Windows,
 * BSD sockets elsewhere). Serves the frontend's static files and the JSON
 * API. It binds to 127.0.0.1 only, so it is not reachable from the network.
 */
#ifndef HTTP_H
#define HTTP_H

/* Blocks forever serving requests. Returns non-zero if it cannot start. */
int http_serve(int port, const char *root);

/* 1 if a URL path is safe to map onto the static root (no "..", no
 * backslashes, no drive letters). Exposed for tests. */
int http_path_is_safe(const char *path);

#endif
