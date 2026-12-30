/*
 * clist.h - Circular singly linked list (Syllabus Unit I).
 *
 * Models the frames arranged in a circle for the Clock (second chance)
 * algorithm. `hand` is the clock hand; `tail` is the node just behind it,
 * so a new node can be inserted "behind the hand" in O(1).
 */
#ifndef CLIST_H
#define CLIST_H

typedef struct CNode {
    int page;
    unsigned char ref; /* reference bit (set by "hardware" on every access) */
    unsigned char mod; /* modify (dirty) bit */
    struct CNode *next;
} CNode;

typedef struct {
    CNode *hand;
    CNode *tail; /* predecessor of hand */
    int size;
} CList;

void cl_init(CList *l);
void cl_free(CList *l);
CNode *cl_insert_behind_hand(CList *l, int page);
void cl_advance(CList *l);

#endif
