/*
 * stack.h - Array stack of ints (Syllabus Unit II).
 *
 * The textbook "stack implementation of LRU" keeps the most recently used
 * page on top. On every reference the page is pulled out of the stack and
 * pushed back on top, so the bottom is always the least recently used.
 * Pulling from the middle is O(n), which is exactly what the benchmark
 * compares against the O(1) hash map + linked list version.
 */
#ifndef STACK_H
#define STACK_H

typedef struct {
    int *a;
    int cap;
    int size; /* a[size-1] is the top, a[0] the bottom */
} Stack;

int st_init(Stack *s, int cap);
void st_free(Stack *s);
int st_push(Stack *s, int v);
int st_pop(Stack *s, int *out);
int st_peek(const Stack *s, int *out);
int st_at(const Stack *s, int i); /* 0 = bottom */
int st_find(const Stack *s, int v); /* index or -1, linear search */
void st_remove_at(Stack *s, int i);  /* shifts elements above i down */

#endif
