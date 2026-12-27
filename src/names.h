/* The name a caller plays under: their alias or their real name.
 *
 * The first time someone enters the door, if the BBS gave both an alias and
 * a different real name, they're asked which one to appear under. The answer
 * is kept in data/names.dat (one line per caller: real name, TAB, the name
 * shown), so they're never asked again. A sysop can delete a caller's line
 * to have them asked again.
 *
 * A name is never shared: an alias that already belongs to someone else
 * here (their records, or another caller's chosen name) isn't offered.
 * Choosing the alias moves the caller's existing records (kept under their
 * real name by earlier versions) over to it, through the door's hooks.
 */
#ifndef ANET_NAMES_H
#define ANET_NAMES_H

#include <stddef.h>

typedef struct {
    const char *game;                                  /* shown in the question */
    int  (*in_use)(const char *name);                  /* records kept under this name? */
    void (*migrate)(const char *from, const char *to); /* move them (under the door's locks) */
} NamesHooks;

/* Writes the caller's name into out. Call after od_init(). */
void names_choose(const NamesHooks *h, char *out, size_t outsize);

/* every name shown so far; returns how many */
int names_list(char (*out)[64], int max);
#endif
