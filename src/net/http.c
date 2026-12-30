#include "http.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../util/sbuf.h"
#include "api.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define CLOSESOCK closesocket
#define BAD_SOCK INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
typedef int sock_t;
#define CLOSESOCK close
#define BAD_SOCK (-1)
#endif

#define REQ_MAX 65536

int http_path_is_safe(const char *path) {
    if (!path || path[0] != '/') return 0;
    if (strstr(path, "..") || strchr(path, '\\') || strchr(path, ':')) return 0;
    return 1;
}

static const char *content_type(const char *path) {
    const char *dot = strrchr(path, '.');
    if (!dot) return "application/octet-stream";
    if (!strcmp(dot, ".html")) return "text/html; charset=utf-8";
    if (!strcmp(dot, ".css")) return "text/css; charset=utf-8";
    if (!strcmp(dot, ".js")) return "text/javascript; charset=utf-8";
    if (!strcmp(dot, ".json")) return "application/json";
    if (!strcmp(dot, ".svg")) return "image/svg+xml";
    if (!strcmp(dot, ".png")) return "image/png";
    if (!strcmp(dot, ".ico")) return "image/x-icon";
    if (!strcmp(dot, ".woff2")) return "font/woff2";
    if (!strcmp(dot, ".txt")) return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

static const char *reason(int status) {
    switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 431: return "Request Header Fields Too Large";
    default: return "Internal Server Error";
    }
}

static void send_all(sock_t s, const char *buf, size_t len) {
    while (len > 0) {
        int chunk = len > 1 << 20 ? 1 << 20 : (int)len;
        int sent = send(s, buf, chunk, 0);
        if (sent <= 0) return;
        buf += sent;
        len -= (size_t)sent;
    }
}

static void respond(sock_t s, int status, const char *type, const char *body, size_t len, int head_only,
                    const char *extra) {
    char hdr[512];
    int n = snprintf(hdr, sizeof hdr,
                     "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
                     "X-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\n%sConnection: close\r\n\r\n",
                     status, reason(status), type, len, extra ? extra : "");
    send_all(s, hdr, (size_t)n);
    if (!head_only) send_all(s, body, len);
}

static void respond_json_error(sock_t s, int status, const char *msg, int head_only, const char *extra) {
    SBuf b;
    sb_init(&b);
    sb_puts(&b, "{\"error\":");
    sb_json_str(&b, msg);
    sb_putc(&b, '}');
    respond(s, status, "application/json", b.s, b.len, head_only, extra);
    sb_free(&b);
}

static void serve_static(sock_t s, const char *root, const char *path, int head_only) {
    if (!http_path_is_safe(path)) {
        respond_json_error(s, 404, "not found", head_only, NULL);
        return;
    }
    if (strcmp(path, "/") == 0) path = "/index.html";
    char full[1024];
    snprintf(full, sizeof full, "%s%s", root, path);
    FILE *f = fopen(full, "rb");
    if (!f) {
        respond_json_error(s, 404, "not found", head_only, NULL);
        return;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc(size > 0 ? (size_t)size : 1);
    if (!buf) abort();
    size_t got = fread(buf, 1, (size_t)size, f);
    fclose(f);
    respond(s, 200, content_type(path), buf, got, head_only, NULL);
    free(buf);
}

static void handle(sock_t c, const char *root) {
    char *req = malloc(REQ_MAX + 1);
    if (!req) abort();
    size_t len = 0;
    char *hdr_end = NULL;
    while (len < REQ_MAX) {
        int got = recv(c, req + len, (int)(REQ_MAX - len), 0);
        if (got <= 0) break;
        len += (size_t)got;
        req[len] = '\0';
        if ((hdr_end = strstr(req, "\r\n\r\n")) != NULL) break;
    }
    if (!hdr_end) {
        if (len >= REQ_MAX) respond_json_error(c, 431, "request too large", 0, NULL);
        free(req);
        return;
    }

    /* Request line: METHOD SP TARGET SP VERSION */
    char method[8] = "";
    char *line_end = strstr(req, "\r\n");
    *line_end = '\0';
    char *sp1 = strchr(req, ' ');
    char *sp2 = sp1 ? strchr(sp1 + 1, ' ') : NULL;
    if (!sp1 || !sp2 || (size_t)(sp1 - req) >= sizeof method) {
        respond_json_error(c, 400, "malformed request line", 0, NULL);
        free(req);
        return;
    }
    memcpy(method, req, (size_t)(sp1 - req));
    method[sp1 - req] = '\0';
    char *target = sp1 + 1; /* parsed in place */
    *sp2 = '\0';

    int head_only = strcmp(method, "HEAD") == 0;
    if (strcmp(method, "GET") != 0 && !head_only) {
        respond_json_error(c, 405, "only GET is supported", 0, "Allow: GET, HEAD\r\n");
        free(req);
        return;
    }

    char *query = strchr(target, '?');
    if (query) *query++ = '\0';

    if (strncmp(target, "/api/", 5) == 0) {
        SBuf out;
        sb_init(&out);
        int status = api_dispatch(target, query ? query : "", &out);
        respond(c, status, "application/json", out.s, out.len, head_only, NULL);
        printf("%s %s -> %d (%zu bytes)\n", method, target, status, out.len);
        sb_free(&out);
    } else {
        serve_static(c, root, target, head_only);
    }
    fflush(stdout);
    free(req);
}

int http_serve(int port, const char *root) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed\n");
        return 1;
    }
#endif
    sock_t srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv == BAD_SOCK) {
        fprintf(stderr, "could not create socket\n");
        return 1;
    }
#ifndef _WIN32
    int yes = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, (const char *)&yes, sizeof yes);
#endif
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(srv, (struct sockaddr *)&addr, sizeof addr) != 0 || listen(srv, 16) != 0) {
        fprintf(stderr, "could not listen on 127.0.0.1:%d (is the port already in use?)\n", port);
        CLOSESOCK(srv);
        return 1;
    }
    printf("PageSim server running at http://127.0.0.1:%d/  (Ctrl+C to stop)\n", port);
    printf("Serving frontend from: %s\n", root);
    fflush(stdout);

    for (;;) {
        sock_t c = accept(srv, NULL, NULL);
        if (c == BAD_SOCK) continue;
        /* A client that never finishes its request must not hang the server. */
#ifdef _WIN32
        DWORD tmo = 5000;
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tmo, sizeof tmo);
#else
        struct timeval tmo = {5, 0};
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tmo, sizeof tmo);
#endif
        handle(c, root);
        CLOSESOCK(c);
    }
}
