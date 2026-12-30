/*
 * dlist.h - Doubly linked list (Syllabus Unit I).
 * Unlinking a known node is O(1), which is what makes LRU O(1) when paired
 * with a hash map from key to node.
 */
#ifndef DLIST_H
#define DLIST_H

#include <stdint.h>

typedef struct DNode {
    int key;
    intptr_t val;
    struct DNode *prev, *next;
} DNode;

typedef struct {
    DNode *head; /* most recently used end */
    DNode *tail; /* least recently used end */
    int size;
} DList;

void dl_init(DList *l);
void dl_free(DList *l);
DNode *dl_push_front(DList *l, int key, intptr_t val);
void dl_unlink(DList *l, DNode *n); /* removes n from the list, does not free */
void dl_move_front(DList *l, DNode *n);

#endif
