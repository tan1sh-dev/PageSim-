/*
 * access.h - One memory reference made by a process.
 */
#ifndef ACCESS_H
#define ACCESS_H

#define MAX_PAGE 65535      /* highest page number accepted from users */
#define MAX_REFS 5000       /* longest reference string accepted from users */

typedef struct {
    int page;       /* virtual page number */
    int write;      /* 1 = write (sets the dirty bit), 0 = read */
    long long addr; /* full logical address in address mode, -1 otherwise */
} Access;

#endif
