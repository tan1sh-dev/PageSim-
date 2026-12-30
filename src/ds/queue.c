#include "queue.h"

#include <stdlib.h>

int q_init(Queue *q, int cap) {
    q->a = malloc(sizeof(int) * (size_t)(cap > 0 ? cap : 1));
    q->cap = cap > 0 ? cap : 1;
    q->head = 0;
    q->size = 0;
    return q->a != NULL;
}

void q_free(Queue *q) {
    free(q->a);
    q->a = NULL;
    q->size = 0;
}

int q_push(Queue *q, int v) {
    if (q->size == q->cap) return 0;
    q->a[(q->head + q->size) % q->cap] = v; /* rear wraps around */
    q->size++;
    return 1;
}

int q_pop(Queue *q, int *out) {
    if (q->size == 0) return 0;
    if (out) *out = q->a[q->head];
    q->head = (q->head + 1) % q->cap;
    q->size--;
    return 1;
}

int q_front(const Queue *q) { return q->a[q->head]; }

int q_at(const Queue *q, int i) { return q->a[(q->head + i) % q->cap]; }
