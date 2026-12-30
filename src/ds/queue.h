/*
 * queue.h - Circular queue of ints backed by an array (Syllabus Unit III).
 * Used by FIFO replacement, the CPU ready queue and the disk I/O queue.
 */
#ifndef QUEUE_H
#define QUEUE_H

typedef struct {
    int *a;
    int cap;
    int head; /* index of the front element */
    int size;
} Queue;

int q_init(Queue *q, int cap); /* returns 0 on allocation failure */
void q_free(Queue *q);
int q_push(Queue *q, int v);   /* enqueue at rear; returns 0 if full */
int q_pop(Queue *q, int *out); /* dequeue from front; returns 0 if empty */
int q_front(const Queue *q);   /* caller must check size > 0 */
int q_at(const Queue *q, int i); /* i-th element from the front */

#endif
