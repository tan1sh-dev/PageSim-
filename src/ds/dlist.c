#include "dlist.h"

#include <stdlib.h>

void dl_init(DList *l) {
    l->head = l->tail = NULL;
    l->size = 0;
}

void dl_free(DList *l) {
    DNode *n = l->head;
    while (n) {
        DNode *next = n->next;
        free(n);
        n = next;
    }
    dl_init(l);
}

static void link_front(DList *l, DNode *n) {
    n->prev = NULL;
    n->next = l->head;
    if (l->head) l->head->prev = n;
    l->head = n;
    if (!l->tail) l->tail = n;
    l->size++;
}

DNode *dl_push_front(DList *l, int key, intptr_t val) {
    DNode *n = malloc(sizeof *n);
    if (!n) abort();
    n->key = key;
    n->val = val;
    link_front(l, n);
    return n;
}

void dl_unlink(DList *l, DNode *n) {
    if (n->prev) n->prev->next = n->next;
    else l->head = n->next;
    if (n->next) n->next->prev = n->prev;
    else l->tail = n->prev;
    n->prev = n->next = NULL;
    l->size--;
}

void dl_move_front(DList *l, DNode *n) {
    if (l->head == n) return;
    dl_unlink(l, n);
    link_front(l, n);
}
