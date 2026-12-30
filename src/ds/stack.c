#include "stack.h"

#include <stdlib.h>

int st_init(Stack *s, int cap) {
    s->cap = cap > 0 ? cap : 1;
    s->a = malloc(sizeof(int) * (size_t)s->cap);
    s->size = 0;
    return s->a != NULL;
}

void st_free(Stack *s) {
    free(s->a);
    s->a = NULL;
    s->size = 0;
}

int st_push(Stack *s, int v) {
    if (s->size == s->cap) return 0;
    s->a[s->size++] = v;
    return 1;
}

int st_pop(Stack *s, int *out) {
    if (s->size == 0) return 0;
    s->size--;
    if (out) *out = s->a[s->size];
    return 1;
}

int st_peek(const Stack *s, int *out) {
    if (s->size == 0) return 0;
    if (out) *out = s->a[s->size - 1];
    return 1;
}

int st_at(const Stack *s, int i) { return s->a[i]; }

int st_find(const Stack *s, int v) {
    for (int i = s->size - 1; i >= 0; i--)
        if (s->a[i] == v) return i;
    return -1;
}

void st_remove_at(Stack *s, int i) {
    if (i < 0 || i >= s->size) return;
    for (int j = i; j < s->size - 1; j++) s->a[j] = s->a[j + 1];
    s->size--;
}
