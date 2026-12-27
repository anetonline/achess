/* ANetCHESS -- unpacking the art (from RDQ3).  See inflate.h. */
#include "inflate.h"
#include <string.h>

/* ------------------------------------------------------------------ */
/*  Inflate (RFC 1951): our own data, but never trusted past the ends  */
/* ------------------------------------------------------------------ */
typedef struct { const unsigned char *in; size_t n, at; unsigned bits; int nbits, bad; } In;
typedef struct { unsigned short count[16], sym[288]; } Huff;

static int bits(In *s, int need)
{
    unsigned v;
    while (s->nbits < need) {
        if (s->at >= s->n) { s->bad = 1; return 0; }
        s->bits |= (unsigned)s->in[s->at++] << s->nbits;
        s->nbits += 8;
    }
    v = s->bits & ((1u << need) - 1);
    s->bits >>= need;
    s->nbits -= need;
    return (int)v;
}
static int decode(In *s, const Huff *h)
{
    int len, code = 0, first = 0, index = 0;
    for (len = 1; len <= 15; len++) {
        int count = h->count[len];
        code |= bits(s, 1);
        if (s->bad) return -1;
        if (code - count < first) return h->sym[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    s->bad = 1;
    return -1;
}
static void build(Huff *h, const unsigned char *len, int n)
{
    int i, offs[16];
    memset(h->count, 0, sizeof h->count);
    for (i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0;
    offs[1] = 0;
    for (i = 1; i < 15; i++) offs[i + 1] = offs[i] + h->count[i];
    for (i = 0; i < n; i++) if (len[i]) h->sym[offs[len[i]]++] = (unsigned short)i;
}
int inflate_raw(const unsigned char *in, size_t n, unsigned char *out, size_t outn)
{
    static const unsigned short LB[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const unsigned char  LX[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const unsigned short DB[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const unsigned char  DX[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    static const unsigned char  ORD[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    In s;
    size_t o = 0;
    int last = 0;
    memset(&s, 0, sizeof s);
    s.in = in; s.n = n;
    while (!last && !s.bad) {
        int type;
        Huff lc, dc;
        unsigned char len[320];
        last = bits(&s, 1);
        type = bits(&s, 2);
        if (type == 0) {
            unsigned k;
            s.bits = 0; s.nbits = 0;
            if (s.at + 4 > n) return 0;
            k = in[s.at] | (unsigned)in[s.at + 1] << 8;
            s.at += 4;
            if (s.at + k > n || o + k > outn) return 0;
            memcpy(out + o, in + s.at, k);
            o += k; s.at += k;
            continue;
        }
        if (type == 3) return 0;
        memset(len, 0, sizeof len);
        if (type == 1) {
            int i;
            for (i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            build(&lc, len, 288);
            memset(len, 5, 30);
            build(&dc, len, 30);
        } else {
            int nl = bits(&s, 5) + 257, nd = bits(&s, 5) + 1, nc = bits(&s, 4) + 4, i;
            unsigned char cl[19];
            memset(cl, 0, sizeof cl);
            for (i = 0; i < nc; i++) cl[ORD[i]] = (unsigned char)bits(&s, 3);
            build(&lc, cl, 19);
            for (i = 0; i < nl + nd && !s.bad; ) {
                int y = decode(&s, &lc), prev = 0, rep;
                if (y < 0) return 0;
                if (y < 16) { len[i++] = (unsigned char)y; continue; }
                if (y == 16) { if (!i) return 0; prev = len[i - 1]; rep = 3 + bits(&s, 2); }
                else rep = y == 17 ? 3 + bits(&s, 3) : 11 + bits(&s, 7);
                if (i + rep > nl + nd || i + rep > (int)sizeof len) return 0;
                while (rep--) len[i++] = (unsigned char)prev;
            }
            if (nl > 286 || nd > 30) return 0;
            build(&lc, len, nl);
            build(&dc, len + nl, nd);
        }
        for (;;) {
            int y = decode(&s, &lc), l, d;
            if (y < 0) return 0;
            if (y < 256) { if (o >= outn) return 0; out[o++] = (unsigned char)y; continue; }
            if (y == 256) break;
            y -= 257;
            if (y >= 29) return 0;
            l = LB[y] + bits(&s, LX[y]);
            y = decode(&s, &dc);
            if (y < 0 || y >= 30) return 0;
            d = DB[y] + bits(&s, DX[y]);
            if ((size_t)d > o || o + (size_t)l > outn) return 0;
            while (l--) { out[o] = out[o - (size_t)d]; o++; }
        }
    }
    return !s.bad && o == outn;
}
