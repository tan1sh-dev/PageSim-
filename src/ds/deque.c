#include "deque.h"

#include <stdlib.h>

int dq_init(Deque *d, int cap) {
    d->cap = cap > 0 ? cap : 1;
    d->a = malloc(sizeof(int) * (size_t)d->cap);
    d->head = 0;
    d->size = 0;
    return d->a != NULL;
}

void dq_free(Deque *d) {
    free(d->a);
    d->a = NULL;
    d->size = 0;
}

int dq_push_back(Deque *d, int v) {
    if (d->size == d->cap) return 0;
    d->a[(d->head + d->size) % d->cap] = v;
    d->size++;
    return 1;
}

int dq_push_front(Deque *d, int v) {
    if (d->size == d->cap) return 0;
    d->head = (d->head - 1 + d->cap) % d->cap;
    d->a[d->head] = v;
    d->size++;
    return 1;
}

int dq_pop_front(Deque *d, int *out) {
    if (d->size == 0) return 0;
    if (out) *out = d->a[d->head];
    d->head = (d->head + 1) % d->cap;
    d->size--;
    return 1;
}

int dq_pop_back(Deque *d, int *out) {
    if (d->size == 0) return 0;
    if (out) *out = d->a[(d->head + d->size - 1) % d->cap];
    d->size--;
    return 1;
}

int dq_at(const Deque *d, int i) { return d->a[(d->head + i) % d->cap]; }
