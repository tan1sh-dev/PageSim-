#include "clist.h"

#include <stdlib.h>

void cl_init(CList *l) {
    l->hand = l->tail = NULL;
    l->size = 0;
}

void cl_free(CList *l) {
    if (!l->hand) return;
    CNode *n = l->hand->next;
    while (n != l->hand) {
        CNode *next = n->next;
        free(n);
        n = next;
    }
    free(l->hand);
    cl_init(l);
}

CNode *cl_insert_behind_hand(CList *l, int page) {
    CNode *n = calloc(1, sizeof *n);
    if (!n) abort();
    n->page = page;
    if (!l->hand) {
        n->next = n;
        l->hand = l->tail = n;
    } else {
        n->next = l->hand;
        l->tail->next = n;
        l->tail = n;
    }
    l->size++;
    return n;
}

void cl_advance(CList *l) {
    if (!l->hand) return;
    l->tail = l->hand;
    l->hand = l->hand->next;
}
