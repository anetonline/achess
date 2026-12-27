/* ANetCHESS -- files several nodes share. */
#ifndef AC_FILES_H
#define AC_FILES_H
#include <stdio.h>
void  make_dir(const char *path);
int   replace_file(const char *tmp, const char *path);  /* tmp takes path's place in one step */
void *lock_file(const char *path);                      /* waits up to 5 s; NULL = no luck */
void  unlock_file(void *lock);
#endif
