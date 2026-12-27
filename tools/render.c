/* ANetCHESS -- the pieces and the boards, rendered: a little ray marcher.
 * Every shape is ours: turned profiles, and a carved horse's head.
 *
 *   render piece TYPE COLOR SIZE OUT       one piece, seen from the front (PAM with alpha)
 *   render board W H OUT                   the playing board from straight above (368 x 368 units)
 *   render title W H OUT                   the set on its table
 *   render scene W H OUT                   the end of a game, for the sign-off
 *
 * cc -O3 -march=native -fopenmp -o render render.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { float x, y, z; } V;
static V v(float x, float y, float z) { V r = { x, y, z }; return r; }
static V add(V a, V b) { return v(a.x + b.x, a.y + b.y, a.z + b.z); }
static V sub(V a, V b) { return v(a.x - b.x, a.y - b.y, a.z - b.z); }
static V mul(V a, float k) { return v(a.x * k, a.y * k, a.z * k); }
static V had(V a, V b) { return v(a.x * b.x, a.y * b.y, a.z * b.z); }
static float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V norm(V a) { return mul(a, 1 / sqrtf(dot(a, a) + 1e-20f)); }
static V cross(V a, V b) { return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static V mix(V a, V b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static float sm(float a, float b, float x) { x = cl((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

/* ---- shapes: a board square is 1 wide ---- */
enum { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, KINDS };
typedef struct { float r, y; } P2;
static const P2 BASE[] = { { .36f, 0 }, { .375f, .03f }, { .375f, .075f }, { .35f, .10f }, { .335f, .115f }, { .345f, .14f }, { .33f, .175f }, { .27f, .215f } };
static const P2 PR[KINDS][24] = {
    { { .20f, .27f }, { .145f, .36f }, { .115f, .47f }, { .11f, .54f }, { .175f, .565f }, { .18f, .59f }, { .11f, .615f }, { 0, .63f } },
    { { .29f, .235f }, { .27f, .28f }, { .23f, .31f }, { 0, .33f } },
    { { .21f, .29f }, { .15f, .42f }, { .118f, .60f }, { .11f, .74f }, { .215f, .765f }, { .22f, .795f }, { .13f, .82f }, { .13f, .845f }, { .175f, .865f }, { .17f, .885f }, { .125f, .90f }, { .165f, .95f }, { .182f, 1.01f }, { .172f, 1.08f }, { .125f, 1.16f }, { .06f, 1.215f }, { .038f, 1.23f }, { .055f, 1.255f }, { .05f, 1.285f }, { 0, 1.305f } },
    { { .235f, .28f }, { .20f, .38f }, { .185f, .52f }, { .19f, .64f }, { .215f, .68f }, { .275f, .71f }, { .285f, .74f }, { .275f, .77f }, { .29f, .80f }, { .295f, .96f }, { .215f, .96f }, { .21f, .885f }, { 0, .875f } },
    { { .22f, .30f }, { .16f, .46f }, { .128f, .68f }, { .122f, .90f }, { .235f, .93f }, { .24f, .96f }, { .145f, .985f }, { .145f, 1.01f }, { .195f, 1.03f }, { .19f, 1.05f }, { .135f, 1.07f }, { .15f, 1.16f }, { .20f, 1.27f }, { .262f, 1.36f }, { .225f, 1.365f }, { .18f, 1.34f }, { .10f, 1.40f }, { .06f, 1.415f }, { 0, 1.42f } },
    { { .23f, .30f }, { .165f, .48f }, { .135f, .72f }, { .128f, .98f }, { .245f, 1.01f }, { .25f, 1.04f }, { .15f, 1.065f }, { .15f, 1.09f }, { .205f, 1.11f }, { .20f, 1.13f }, { .14f, 1.15f }, { .155f, 1.24f }, { .20f, 1.36f }, { .245f, 1.43f }, { .235f, 1.455f }, { .14f, 1.49f }, { .06f, 1.505f }, { 0, 1.51f } },
};
static const float TALL[KINDS] = { .90f, 1.17f, 1.31f, .97f, 1.50f, 1.78f };
#define GR 96
#define GY 384
static float lathe[KINDS][GY][GR];          /* distance in the half plane, r 0 .. .6, y -.1 .. 1.9 */
static float seg(float px, float py, float ax, float ay, float bx, float by)
{
    float dx = bx - ax, dy = by - ay, t = cl(((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy + 1e-12f), 0, 1);
    return hypotf(px - ax - t * dx, py - ay - t * dy);
}
static float poly(const P2 *p, int n, float x, float y)
{
    float d = 9; int i, in = 0;
    for (i = 0; i < n; i++) { P2 a = p[i], b = p[(i + 1) % n]; d = fminf(d, seg(x, y, a.r, a.y, b.r, b.y)); if ((a.y > y) != (b.y > y) && x < (b.r - a.r) * (y - a.y) / (b.y - a.y) + a.r) in = !in; }
    return in ? -d : d;
}
static float fat = 1;                       /* the board's small pictures want stouter pieces */
static P2 curve[400]; static int ncurve;
static P2 cat(P2 a, P2 b, P2 c, P2 d, float t)
{
    P2 o; float t2 = t * t, t3 = t2 * t;
    o.r = .5f * (2 * b.r + (c.r - a.r) * t + (2 * a.r - 5 * b.r + 4 * c.r - d.r) * t2 + (3 * b.r - a.r - 3 * c.r + d.r) * t3);
    o.y = .5f * (2 * b.y + (c.y - a.y) * t + (2 * a.y - 5 * b.y + 4 * c.y - d.y) * t2 + (3 * b.y - a.y - 3 * c.y + d.y) * t3);
    return o;
}
static void shapes(void)
{
    int k, i, j, s;
    for (k = 0; k < KINDS; k++) {
        P2 p[40]; int n = 0;
        for (i = 0; i < 8; i++) p[n++] = BASE[i];
        for (i = 0; i < 24 && (i == 0 || PR[k][i].y > 0); i++) { p[n++] = PR[k][i]; if (PR[k][i].r == 0) break; }
        for (i = 0; i < n; i++) p[i].r *= fat;
        ncurve = 0; curve[ncurve].r = 0; curve[ncurve++].y = 0;
        for (i = 0; i + 1 < n; i++) for (s = 0; s < 6; s++) { P2 c = k == ROOK && i > 16 ? p[i] : cat(p[i ? i - 1 : 0], p[i], p[i + 1], p[i + 2 < n ? i + 2 : n - 1], s / 6.f); if (c.r < 0) c.r = 0; curve[ncurve++] = c; }
        curve[ncurve++] = p[n - 1];
        #pragma omp parallel for private(i)
        for (j = 0; j < GY; j++) for (i = 0; i < GR; i++) lathe[k][j][i] = poly(curve, ncurve, i * .6f / (GR - 1), -.1f + j * 2.f / (GY - 1));
    }
}
static float turned(int k, V p)
{
    float r = hypotf(p.x, p.z), a = r / .6f * (GR - 1), b = (p.y + .1f) / 2 * (GY - 1), fa, fb; int i, j;
    float over = 0;
    if (r > .59f) { over = r - .59f; a = .59f / .6f * (GR - 1); }
    if (b < 0) { over += -b * 2 / (GY - 1); b = 0; } if (b > GY - 1.01f) { over += (b - GY + 1.01f) * 2 / (GY - 1); b = GY - 1.01f; }
    i = (int)a; j = (int)b; fa = a - i; fb = b - j;
    return over + (lathe[k][j][i] * (1 - fa) + lathe[k][j][i + 1] * fa) * (1 - fb) + (lathe[k][j + 1][i] * (1 - fa) + lathe[k][j + 1][i + 1] * fa) * fb;
}
/* the horse, from the side; it looks along +x */
static const P2 HEAD[] = { { -.225f, .28f }, { -.245f, .42f }, { -.262f, .58f }, { -.248f, .74f }, { -.195f, .90f }, { -.11f, 1.02f }, { -.05f, 1.07f }, { -.035f, 1.165f }, { .012f, 1.085f }, { .055f, 1.045f }, { .11f, .985f }, { .185f, .885f }, { .265f, .785f }, { .305f, .715f }, { .30f, .655f }, { .255f, .625f }, { .205f, .64f }, { .165f, .655f }, { .10f, .665f }, { .045f, .69f }, { .055f, .615f }, { .12f, .52f }, { .185f, .42f }, { .215f, .33f }, { .215f, .28f } };
static float box(V p, V b) { V q = v(fabsf(p.x) - b.x, fabsf(p.y) - b.y, fabsf(p.z) - b.z); return sqrtf(powf(fmaxf(q.x, 0), 2) + powf(fmaxf(q.y, 0), 2) + powf(fmaxf(q.z, 0), 2)) + fminf(fmaxf(q.x, fmaxf(q.y, q.z)), 0); }
static float ball(V p, V c, float r) { V d = sub(p, c); return sqrtf(dot(d, d)) - r; }
static float smin(float a, float b, float k) { float h = fmaxf(k - fabsf(a - b), 0) / k; return fminf(a, b) - h * h * k * .25f; }
static float shape(int k, V p)              /* one piece standing at the origin */
{
    float d = turned(k, p), a;
    switch (k) {
    case PAWN: return fminf(d, ball(p, v(0, .74f, 0), .155f * (fat > 1 ? 1.22f : 1)));
    case KNIGHT: {
        float w = (.165f - .075f * sm(.55f, 1.12f, p.y) - .070f * sm(.02f, .31f, p.x)) * (fat > 1 ? 1.15f : 1), h, x = p.x / (fat > 1 ? 1.12f : 1), zz = fabsf(p.z);
        h = poly(HEAD, sizeof HEAD / sizeof *HEAD, x, p.y);
        { float q = h + .060f, s = zz - w + .060f; h = sqrtf(powf(fmaxf(q, 0), 2) + powf(fmaxf(s, 0), 2)) + fminf(fmaxf(q, s), 0) - .060f; }
        h = fmaxf(h, -(ball(v(x, p.y, zz), v(.075f, .895f, w + .012f), .034f)));                                       /* the eye */
        h = fmaxf(h, -(ball(v(x, p.y, zz), v(.262f, .715f, w - .02f), .022f)));                                        /* nostril */
        h = fmaxf(h, -(fmaxf(seg(x, p.y, .30f, .682f, .185f, .70f) - .010f, w - .035f - zz)));                          /* mouth */
        { float g = hypotf(x + .02f, p.y - .60f); g = fabsf(fmodf(atan2f(p.y - .60f, x + .02f) * 5.2f + 40, 1.f) - .5f) * .16f * g / .25f; h = fmaxf(h, -(fmaxf(fmaxf(g - .012f, fabsf(hypotf(x + .02f, p.y - .60f) - .255f) - .055f), fmaxf(w - .03f - zz, x - .0f)))); }          /* the mane */
        return smin(d, h, .03f) * .8f; }
    case BISHOP: { V q = sub(p, v(.075f, 1.10f, 0)); float c = .80f, s = .60f; V r = v(q.x * c - q.y * s, q.x * s + q.y * c, q.z); return fmaxf(d, -box(r, v(.017f, .16f, .4f))) * .9f; }
    case ROOK: a = d; { int i; for (i = 0; i < 3; i++) { float t = i * 3.14159265f / 3, c = cosf(t), s = sinf(t); V q = v(p.x * c + p.z * s, p.y - .97f, p.z * c - p.x * s); a = fmaxf(a, -box(q, v(.6f, .068f, .048f * fat))); } } return a * .9f;
    case QUEEN: { float t = atan2f(p.z, p.x), n = 9, s = 6.2831853f / n, R = .262f * fat; t = t - s * roundf(t / s); { float r = hypotf(p.x, p.z); V q = v(r * cosf(t), p.y, r * sinf(t)); (void)q; d = fmaxf(d, -(hypotf(r * sinf(s / 2 - fabsf(t)), p.y - 1.385f) - .052f * fat) - (r < .17f * fat ? 9 : 0)); (void)R; } return fminf(d, ball(p, v(0, 1.445f, 0), .055f * (fat > 1 ? 1.3f : 1))) * .8f; }
    case KING: { float c = fat > 1 ? 2.0f : 1; V q = sub(p, v(0, 1.635f, 0)); a = fminf(box(q, v(.030f * c, .125f, .028f * c)), box(sub(q, v(0, .025f, 0)), v(.095f * c, .030f * c, .028f * c))) - .008f; return fminf(d, a); }
    }
    return d;
}

/* ---- wood and stone ---- */
static float h3(int x, int y, int z) { unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)z * 2147483647u; n = (n ^ n >> 13) * 1274126177u; return ((n ^ n >> 16) & 0xffffff) / 16777215.f; }
static float noise(V p) { int x = (int)floorf(p.x), y = (int)floorf(p.y), z = (int)floorf(p.z), i; float fx = p.x - x, fy = p.y - y, fz = p.z - z, r = 0; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy); fz = fz * fz * (3 - 2 * fz); for (i = 0; i < 8; i++) r += h3(x + (i & 1), y + (i >> 1 & 1), z + (i >> 2)) * (i & 1 ? fx : 1 - fx) * (i & 2 ? fy : 1 - fy) * (i & 4 ? fz : 1 - fz); return r; }
static float fbm(V p) { return noise(p) * .5f + noise(mul(p, 2.1f)) * .3f + noise(mul(p, 4.3f)) * .2f; }
static V wood(V p, V dark, V light, float along, int seed)          /* grain runs along x */
{
    V q = v(p.x * along + seed * 7.3f, p.y * 3 + seed * 3.1f, p.z);
    float w = fbm(v(q.x * .55f, q.y, q.z * 2.2f)), ring = (p.z * 5 + w * 6 + seed * 1.7f), s = .5f + .5f * sinf(ring * 6.2831853f * .55f), fine = noise(v(q.x * 2.5f, q.y * 9, q.z * 60));
    return mul(mix(dark, light, cl(.30f + .5f * s * (.55f + .45f * w) + .2f * w, 0, 1)), .90f + .16f * fine);
}
static V square(int f, int r, V p)
{
    int light = !((f + r) & 1), seed = f * 13 + r * 29 + 3;
    return light ? wood(p, v(.40f, .225f, .095f), v(.62f, .40f, .20f), .8f, seed) : wood(p, v(.052f, .021f, .011f), v(.125f, .050f, .023f), .8f, seed);
}

/* ---- the scene ---- */
typedef struct { int k, white; float x, z, turn; int fallen; } Man;
static Man men[40]; static int nmen;
static int g_board;                         /* is there one, or only the piece? */
static int ortho;
static V at(const Man *m, V p)
{
    float c = cosf(m->turn), s = sinf(m->turn); V q;
    p.x -= m->x; p.z -= m->z;
    if (m->fallen) { q = v(p.x * c + p.z * s, p.y - .368f, p.z * c - p.x * s); { float t = .075f, cc = cosf(t), ss = sinf(t); V w = v(q.x * cc - q.y * ss, q.x * ss + q.y * cc, q.z); q = v(-w.y, w.x, w.z); } return q; }
    return v(p.x * c + p.z * s, p.y, p.z * c - p.x * s);
}
static float world(V p, int *who, V ro, V rd)
{
    float d = 1e9f; int i;
    (void)ro; (void)rd;
    for (i = 0; i < nmen; i++) {
        float bx = p.x - men[i].x, bz = p.z - men[i].z, b, e;
        b = men[i].fallen ? hypotf(hypotf(bx, bz), p.y) - 2.0f : fmaxf(hypotf(bx, bz) - .56f, p.y - TALL[men[i].k] - .12f);
        if (b > .12f) { if (b < d) d = b; continue; }
        e = shape(men[i].k, at(&men[i], p));
        if (e < d) { d = e; if (who) *who = i; }
    }
    return d;
}
static float mindist(V p) { return world(p, NULL, p, p); }
static float march(V o, V d, float far, int *who)
{
    float t = .001f; int i;
    for (i = 0; i < 220 && t < far; i++) { int w = -1; float h = world(add(o, mul(d, t)), &w, o, d); if (h < .0009f && w >= 0) { *who = w; return t; } t += fmaxf(h * .92f, .0008f); }
    return far + 1;
}
static float shadow(V o, V d, float far, float k)
{
    float t = .02f, s = 1; int i;
    for (i = 0; i < 260 && t < far; i++) { float h = mindist(add(o, mul(d, t))); if (h < .001f) return 0; s = fminf(s, k * h / t); t += cl(h * .55f, .008f, .3f); if (o.y + d.y * t > 2.2f) break; }
    return cl(s, 0, 1);
}
static float occl(V p, V n)
{
    float o = 0, w = 1; int i;
    for (i = 1; i <= 5; i++) { float h = .055f * i, d = mindist(add(p, mul(n, h))); if (g_board && p.y + n.y * h < d) d = p.y + n.y * h; o += (h - fminf(d, h)) * w; w *= .72f; }
    return cl(1 - 2.3f * o, 0, 1);
}
static V KEYL, FILL;
static V sky(V d)                           /* what polished wood mirrors: a dim room with a window */
{
    float up = d.y * .5f + .5f, win = sm(.82f, .95f, dot(d, KEYL)); 
    float bar = win * (.55f + .45f * sm(.02f, .035f, fabsf(d.x - KEYL.x))) ;
    return add(mix(v(.05f, .035f, .03f), v(.20f, .19f, .22f), up), mul(v(1.9f, 1.65f, 1.3f), bar));
}
static V trace(V o, V d, int deep, float *alpha);
static V lit(V p, V n, V d, V base, float gloss, float shine, int deep, V seen)
{
    float k = fmaxf(dot(n, KEYL), 0), f = fmaxf(dot(n, FILL), 0), s = k > 0 ? shadow(add(p, mul(n, .006f)), KEYL, 7, 9) : 0, a = occl(p, n), fr = powf(1 - fmaxf(-dot(n, d), 0), 4);
    V h = norm(sub(KEYL, d)), c = had(base, add(mul(v(1.55f, 1.40f, 1.16f), k * s), add(mul(v(.26f, .30f, .42f), f * a), mul(v(.30f, .27f, .27f), a * (.6f + .4f * n.y)))));
    c = add(c, mul(v(1, .93f, .8f), powf(fmaxf(dot(n, h), 0), shine) * gloss * s * 1.6f));
    if (deep >= 0) c = add(c, mul(seen, (.05f + .5f * fr) * gloss * 1.4f));
    return c;
}
static V trace(V o, V d, int deep, float *alpha)
{
    int who = -1; float far = 26, t = march(o, d, far, &who), g = 1e9f; V refl = v(0, 0, 0);
    if (g_board && d.y < -1e-4f) g = -o.y / d.y;
    if (alpha) *alpha = 1;
    if (t < g && t <= far) {
        V p = add(o, mul(d, t)), n, b, q; float e = .0012f; const Man *m = &men[who];
        n = norm(v(mindist(v(p.x + e, p.y, p.z)) - mindist(v(p.x - e, p.y, p.z)), mindist(v(p.x, p.y + e, p.z)) - mindist(v(p.x, p.y - e, p.z)), mindist(v(p.x, p.y, p.z + e)) - mindist(v(p.x, p.y, p.z - e))));
        q = at(m, p);
        b = m->white ? wood(v(q.y * 1.4f, q.x * .5f, q.z * .5f), v(.74f, .56f, .335f), v(.93f, .80f, .575f), 1.3f, who * 5 + 2) : wood(v(q.y * 1.4f, q.x * .5f, q.z * .5f), v(.012f, .0085f, .009f), v(.034f, .019f, .017f), 1.3f, who * 5 + 1);
        if (!m->white && ortho) b = add(mul(b, 1.3f), v(.010f, .009f, .013f));
        if (q.y < .012f) b = v(.03f, .10f, .05f);                       /* the felt */
        refl = sky(sub(d, mul(n, 2 * dot(d, n))));
        return lit(p, n, d, b, m->white ? .42f : .75f, m->white ? 46 : 70, deep, refl);
    }
    if (g < far) {
        V p = add(o, mul(d, g)), n = v(0, 1, 0), b; float X = p.x + 4, Z = p.z + 4, gloss = .5f; int f = (int)floorf(X), r = (int)floorf(Z);
        if (X >= 0 && X < 8 && Z >= 0 && Z < 8) b = square(f, r, v(X - f + f * 3.7f, 0, Z - r + r * 1.9f));
        else {
            float e = fmaxf(fabsf(p.x), fabsf(p.z)) - 4;
            if (e < .045f) b = v(.42f, .28f, .10f);                                        /* a line of brass-colored maple */
            else if (e < .55f) { int side = fabsf(p.x) > fabsf(p.z); b = wood(side ? v(p.z, 0, p.x) : v(p.x, 0, p.z), v(.035f, .012f, .007f), v(.095f, .034f, .016f), .6f, side ? 71 : 72); if (e > .48f) n = norm(side ? v(p.x > 0 ? 1.2f : -1.2f, 1, 0) : v(0, 1, p.z > 0 ? 1.2f : -1.2f)); }
            else { b = mul(wood(v(p.x * .5f, 0, p.z * .5f), v(.030f, .016f, .011f), v(.07f, .036f, .022f), .5f, 90), .8f); gloss = .3f; b = mul(b, .35f + .65f * sm(.5f, .95f, e)); }
        }
        if (deep > 0) { V rd = v(d.x, -d.y, d.z); refl = trace(add(p, v(0, .003f, 0)), rd, 0, NULL); }
        { V c = lit(p, n, d, b, gloss, 90, deep, refl); float fog = sm(8, 24, g); return mix(c, v(.012f, .009f, .011f), fog); }
    }
    if (alpha) *alpha = 0;
    return deep > 0 ? mul(sky(d), .10f) : sky(d);
}
static float tone(float x) { x = x < 0 ? 0 : x; x = x * (2.51f * x + .03f) / (x * (2.43f * x + .59f) + .14f); x = cl(x, 0, 1); return x <= .0031308f ? 12.92f * x : 1.055f * powf(x, 1 / 2.4f) - .055f; }
static void place(const char *rows[8])
{
    int r, f; const char *L = "PNBRQK";
    for (r = 0; r < 8; r++) for (f = 0; f < 8; f++) { char c = rows[r][f]; const char *q = strchr(L, c >= 'a' ? c - 32 : c); if (c == '.' || !q) continue; men[nmen].k = (int)(q - L); men[nmen].white = c < 'a'; men[nmen].x = f - 3.5f; men[nmen].z = r - 3.5f; men[nmen].turn = men[nmen].k == KNIGHT ? (c < 'a' ? 1.25f : -1.9f) : men[nmen].k == BISHOP ? .9f : 0; nmen++; }
}
int main(int c, char **a)
{
    int W, H, x, y, ss = 4; V eye, look, F, R, U; float zoom, *px; FILE *f; const char *out = a[c - 1], *what = c > 1 ? a[1] : "";
    if (c < 5) return 2;
    KEYL = norm(v(-.55f, .95f, .50f)); FILL = norm(v(.8f, .35f, .55f));
    if (!strcmp(what, "piece")) {
        int k = atoi(a[2]); float h;
        W = H = atoi(a[4]); ortho = 1; ss = 5; fat = 1.34f; shapes(); men[0].k = k; men[0].white = a[3][0] == 'w'; men[0].turn = k == KNIGHT ? .16f : k == BISHOP ? .35f : 0; nmen = 1;
        KEYL = norm(v(-.6f, .75f, .75f)); FILL = norm(v(.9f, .25f, .5f));
        { static const float S[KINDS] = { 1.40f, 1.34f, 1.48f, 1.32f, 1.62f, 1.84f }; h = S[k]; }          /* small men a little small, but not as small as they are */
        look = v(k == KNIGHT ? .02f : 0, TALL[k] * .5f - .035f, 0); eye = add(look, v(0, 1.35f, 5)); zoom = h;
    } else if (!strcmp(what, "board")) {
        W = atoi(a[2]); H = atoi(a[3]); ortho = 2; g_board = 1; shapes(); KEYL = norm(v(-.5f, 1.2f, -.4f)); look = v(0, 0, 0); eye = v(0, 9, .0001f); zoom = 368 / 42.f;
    } else if (!strcmp(what, "title")) {
        static const char *B[8] = { "r.bqk..r", "pp.n.ppp", "..pb.n..", "...p....", "...P....", "..NBPN..", "PPQ..PPP", "R.B..RK." };
        W = atoi(a[2]); H = atoi(a[3]); ss = 3; g_board = 1; shapes(); place(B); eye = v(-2.2f, 1.75f, 6.7f); look = v(.35f, 1.08f, 0); zoom = .40f; KEYL = norm(v(-.75f, .62f, .32f));
    } else {
        static const char *B[8] = { "....R...", ".......p", "......p.", "..N.....", "...P....", "..B.....", "........", "........" };
        W = atoi(a[2]); H = atoi(a[3]); ss = 3; g_board = 1; shapes(); place(B); men[nmen].k = KING; men[nmen].white = 0; men[nmen].x = 1.0f; men[nmen].z = -1.5f; men[nmen].turn = .35f; men[nmen++].fallen = 1; eye = v(-.6f, 1.6f, 3.3f); look = v(1.1f, .72f, -1.6f); zoom = .40f; KEYL = norm(v(-.75f, .62f, .32f));
    }
    F = norm(sub(look, eye)); R = norm(cross(F, ortho == 2 ? v(0, 0, -1) : v(0, 1, 0))); U = cross(R, F);
    px = malloc(sizeof(float) * 4 * (size_t)W * H);
    #pragma omp parallel for schedule(dynamic, 2) private(x)
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
        float s[4] = { 0 }; int i, j;
        for (j = 0; j < ss; j++) for (i = 0; i < ss; i++) {
            float ux = ((x + (i + .5f) / ss) / W - .5f) * (ortho ? 1 : (float)W / (H * 1.0f)), uy = .5f - (y + (j + .5f) / ss) / H, al; V col, o, d;
            if (ortho) { o = add(eye, add(mul(R, ux * zoom), mul(U, uy * zoom))); d = F; } else { o = eye; d = norm(add(F, add(mul(R, ux * zoom * 1.5f), mul(U, uy * zoom * 1.5f)))); }
            col = trace(o, d, ortho ? 0 : 1, &al);
            s[0] += tone(col.x) * al; s[1] += tone(col.y) * al; s[2] += tone(col.z) * al; s[3] += al;
        }
        for (i = 0; i < 3; i++) px[(y * W + x) * 4 + i] = s[3] > 0 ? s[i] / s[3] : 0;
        px[(y * W + x) * 4 + 3] = s[3] / (ss * ss);
    }
    f = fopen(out, "wb"); fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", W, H);
    for (x = 0; x < W * H * 4; x++) fputc((int)(cl(px[x], 0, 1) * 255 + .5f), f);
    fclose(f); return 0;
}
