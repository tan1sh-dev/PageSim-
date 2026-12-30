/*
 * deque.h - Double-ended queue on a circular array (Syllabus Unit III).
 * Used as the sliding window of the working-set model: new references
 * enter at the back, references older than delta leave from the front.
 */
#ifndef DEQUE_H
#define DEQUE_H

typedef struct {
    int *a;
    int cap;
    int head;
    int size;
} Deque;

int dq_init(Deque *d, int cap);
void dq_free(Deque *d);
int dq_push_back(Deque *d, int v);
int dq_push_front(Deque *d, int v);
int dq_pop_front(Deque *d, int *out);
int dq_pop_back(Deque *d, int *out);
int dq_at(const Deque *d, int i);

#endif
