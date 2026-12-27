/* ANetCHESS -- raw deflate data (RFC 1951) to exactly outn bytes: 1 = it was. */
#ifndef AC_INFLATE_H
#define AC_INFLATE_H
#include <stddef.h>
int inflate_raw(const unsigned char *in, size_t n, unsigned char *out, size_t outn);
#endif
