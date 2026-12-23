/* CUT-UP - looking for good pieces in any photo.
 * Works on a small copy (320 dots on the long side). Four ways of looking, because every photo is different:
 *   1. patches of one colour, at three levels of fussiness      2. light and dark things against what's around them
 *   3. round things, by asking every edge where its middle is   4. "the thing": whatever isn't connected to the rim of the photo
 * Every find is cut with straight-ish snips and marked: how clean its edge is, how big, which shape it has. */
#include "cut.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define N0 320
#define MAXPX (N0 * N0)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)

typedef struct {
    const Photo *ph; int w, h; float k;             /* small dots -> photo dots */
    float *L, *A, *B, *gx, *gy, *gm; uint8_t *mask, *seen; int *lab, *stack; float *t1, *t2;
    int bx0, by0, bx1, by1; Pieces *out; } Ctx;

static float sstep(float a, float b, float x) { x = CL((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

/* ---- polygons ---- */
static int simplify(const float *x, const float *y, int n, float eps, uint8_t *keep, int a, int b) {
    float dx = x[b % n] - x[a], dy = y[b % n] - y[a], l = sqrtf(dx * dx + dy * dy) + 1e-6f, best = 0; int bi = -1;
    for (int i = a + 1; i < b; i++) { float d = l > .01f ? fabsf((x[i] - x[a]) * dy - (y[i] - y[a]) * dx) / l : hypotf(x[i] - x[a], y[i] - y[a]); if (d > best) best = d, bi = i; }
    if (bi < 0 || best < eps) return 0;
    keep[bi] = 1; return 1 + simplify(x, y, n, eps, keep, a, bi) + simplify(x, y, n, eps, keep, bi, b);
}
/* outline of any length -> at most 34 snips */
static int snip(const float *x, const float *y, int n, float eps, float *ox, float *oy) {
    enum { M = 160 }; float sx[M], sy[M], tx[M], ty[M], per = 0; if (n < 3) return 0;
    for (int i = 0; i < n; i++) per += hypotf(x[(i + 1) % n] - x[i], y[(i + 1) % n] - y[i]);
    if (per < 4) return 0; float st = per / M, pos = 0, next = 0; int m = 0;
    for (int i = 0; i < n && m < M; i++) { float l = hypotf(x[(i + 1) % n] - x[i], y[(i + 1) % n] - y[i]); while (m < M && next <= pos + l) { float t = l > 0 ? (next - pos) / l : 0; tx[m] = x[i] + t * (x[(i + 1) % n] - x[i]); ty[m] = y[i] + t * (y[(i + 1) % n] - y[i]); m++; next += st; } pos += l; }
    while (m < M) tx[m] = tx[m - 1], ty[m] = ty[m - 1], m++;
    for (int p = 0; p < 2; p++) { for (int i = 0; i < M; i++) { int a = (i + M - 1) % M, b = (i + 1) % M; sx[i] = tx[i] * .5f + (tx[a] + tx[b]) * .25f; sy[i] = ty[i] * .5f + (ty[a] + ty[b]) * .25f; } memcpy(tx, sx, sizeof tx); memcpy(ty, sy, sizeof ty); }
    int far = 0; float bd = 0; for (int i = 0; i < M; i++) { float d = hypotf(tx[i] - tx[0], ty[i] - ty[0]); if (d > bd) bd = d, far = i; } if (!far) return 0;
    for (;;) { uint8_t keep[M + 1]; memset(keep, 0, sizeof keep); keep[0] = keep[far] = 1; simplify(tx, ty, M, eps, keep, 0, far); simplify(tx, ty, M, eps, keep, far, M); int c = 0; for (int i = 0; i < M; i++) c += keep[i];
        if (c <= 34) { m = 0; for (int i = 0; i < M; i++) if (keep[i]) ox[m] = tx[i], oy[m++] = ty[i]; return m >= 4 ? m : 0; } eps *= 1.25f; }
}
static int cross(const float *x, const float *y, int n, float Y, float *xs) {
    int c = 0; for (int i = 0; i < n && c < 62; i++) { int j = (i + 1) % n; if ((y[i] <= Y) != (y[j] <= Y)) xs[c++] = x[i] + (Y - y[i]) * (x[j] - x[i]) / (y[j] - y[i]); }
    for (int i = 1; i < c; i++) { float v = xs[i]; int j = i; while (j && xs[j - 1] > v) xs[j] = xs[j - 1], j--; xs[j] = v; } return c & ~1;
}

/* all about one outline (photo dots). 0 if it's no use */
int piece_from_poly(const Photo *ph, const float *x, const float *y, int n, Piece *o) {
    memset(o, 0, sizeof *o); if (n < 3 || n > MAXPT) return 0; o->n = n; memcpy(o->x, x, n * sizeof *x); memcpy(o->y, y, n * sizeof *y);
    float y0 = 1e9, y1 = -1e9, x0 = 1e9, x1 = -1e9; for (int i = 0; i < n; i++) y0 = MIN(y0, y[i]), y1 = MAX(y1, y[i]), x0 = MIN(x0, x[i]), x1 = MAX(x1, x[i]);
    float big = MAX(x1 - x0, y1 - y0); int st = MAX(1, (int)(big / 90)); double c = 0, mx = 0, my = 0, xx = 0, yy = 0, xy = 0, R = 0, G = 0, Bb = 0, gg = 0, g2 = 0; int hist[256] = {0}; float xs[64];
    for (int Y = MAX(0, (int)y0); Y < ph->h && Y <= y1; Y += st) { int k = cross(x, y, n, Y + .5f, xs); for (int q = 0; q < k; q += 2) for (int X = MAX(0, (int)ceilf(xs[q] - .5f)); X < ph->w && X + .5f < xs[q + 1]; X += st) {
        const uint8_t *p = ph->rgb + ((size_t)Y * ph->w + X) * 3; int g = ph->g[0][Y * ph->w + X]; c++; mx += X; my += Y; xx += (double)X * X; yy += (double)Y * Y; xy += (double)X * Y; R += p[0]; G += p[1]; Bb += p[2]; hist[g]++;
        if (X + 2 < ph->w) { int d = g - ph->g[0][Y * ph->w + X + 2]; g2 += abs(d); } gg += g; } }
    if (c < 12) return 0; mx /= c; my /= c; xx = xx / c - mx * mx; yy = yy / c - my * my; xy = xy / c - mx * my;
    o->cx = mx; o->cy = my; o->area = c * st * st / ((double)ph->w * ph->h); o->r = R / c / 255; o->g = G / c / 255; o->b = Bb / c / 255; o->tex = MIN(1, g2 / c / 28);
    double tr = (xx + yy) / 2, dt = sqrt((xx - yy) * (xx - yy) / 4 + xy * xy); o->ang = .5 * atan2(2 * xy, xx - yy); o->len = 4 * sqrt(MAX(tr + dt, .1)); o->wid = 4 * sqrt(MAX(tr - dt, .1));
    { float ca = cosf(o->ang), sa = sinf(o->ang), a = 0, b = 0; for (int i = 0; i < n; i++) { float u = (x[i] - mx) * ca + (y[i] - my) * sa; a = MIN(a, u); b = MAX(b, u); } if (b > -a) o->ang += (float)M_PI; }   /* the middle sits nearer the fat end */
    float hi = MAX(o->r, MAX(o->g, o->b)), lo = MIN(o->r, MIN(o->g, o->b)), d = hi - lo; o->light = .3f * o->r + .59f * o->g + .11f * o->b; o->chroma = d; if (d > .001f) { o->hue = hi == o->r ? (o->g - o->b) / d : hi == o->g ? 2 + (o->b - o->r) / d : 4 + (o->r - o->g) / d; o->hue /= 6; if (o->hue < 0) o->hue += 1; }
    int a = 0, l = 0, m = 128, h = 255; for (int i = 0, s = 0; i < 256; i++) { s += hist[i]; if (s < c * .04) l = i; if (s < c * .5) m = i; if (s < c * .96) h = i; a = s; } (void)a;
    if (h - l < 56) { int q = (h + l) / 2; l = q - 34; h = q + 22; } o->lo = l / 255.f; o->hi = h / 255.f; float med = CL((m - l) / (float)(h - l), .08f, .92f); o->gam = CL(logf(.60f) / logf(med), .45f, 1.5f);
    for (int j = 0; j < 48; j++) { int k = cross(x, y, n, (j + .5f) * ph->h / 48, xs); for (int q = 0; q < k; q += 2) for (int i = MAX(0, (int)ceilf(xs[q] * 64 / ph->w - .5f)); i < 64 && i + .5f < xs[q + 1] * 64 / ph->w; i++) o->bits[j] |= 1ull << i; }
    return 1;
}
static float same(const Piece *a, const Piece *b) { int i = 0, u = 0; for (int j = 0; j < 48; j++) i += __builtin_popcountll(a->bits[j] & b->bits[j]), u += __builtin_popcountll(a->bits[j] | b->bits[j]); return u ? (float)i / u : hypotf(a->cx - b->cx, a->cy - b->cy) < 6; }

static float grad_at(const Ctx *c, float x, float y) { float b = 0; for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { int X = CL((int)(x + i), 0, c->w - 1), Y = CL((int)(y + j), 0, c->h - 1); b = MAX(b, c->gm[Y * c->w + X]); } return b; }

/* an outline in small dots: judge it, name its shape, keep it if it's better than what we have there */
static void offer(Ctx *c, const float *x, const float *y, int n, int kind) {
    float ox[MAXPT], oy[MAXPT], a = 0, x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; for (int i = 0; i < n; i++) { int j = (i + 1) % n; a += x[i] * y[j] - x[j] * y[i]; x0 = MIN(x0, x[i]); x1 = MAX(x1, x[i]); y0 = MIN(y0, y[i]); y1 = MAX(y1, y[i]); } a = fabsf(a) / 2;
    float fr = a / (c->w * c->h); if (fr < .0035f || fr > .55f) return;
    int m = snip(x, y, n, .5f + .013f * sqrtf(a), ox, oy); if (!m) return;
    float e = 0, brd = 0, tot = 0; for (int i = 0; i < m; i++) { int j = (i + 1) % m; float l = hypotf(ox[j] - ox[i], oy[j] - oy[i]); int s = MAX(1, (int)(l / 2)); for (int q = 0; q < s; q++) { float t = (q + .5f) / s, X = ox[i] + t * (ox[j] - ox[i]), Y = oy[i] + t * (oy[j] - oy[i]); tot += l / s; if (X < 2.5f || Y < 2.5f || X > c->w - 2.5f || Y > c->h - 2.5f) brd += l / s; else e += grad_at(c, X, Y) * l / s; } }
    if (tot < 1) return; e /= MAX(tot - brd, tot * .4f); brd /= tot; if (brd > .5f) return;
    float px[MAXPT], py[MAXPT]; for (int i = 0; i < m; i++) px[i] = ox[i] * c->k, py[i] = oy[i] * c->k;
    Piece p; if (!piece_from_poly(c->ph, px, py, m, &p)) return; p.edge = e;
    /* how much is it an egg? how much a box? how thin? */
    float asp = p.len / p.wid, ca = cosf(p.ang), sa = sinf(p.ang), in = 0, all = 0, A = p.len / 2, B = p.wid / 2; float xs[64];
    for (float Y = y0 * c->k; Y < y1 * c->k; Y += c->k * 1.5f) { int k = cross(px, py, m, Y, xs); for (int q = 0; q < k; q += 2) for (float X = xs[q]; X < xs[q + 1]; X += c->k * 1.5f) { float u = ((X - p.cx) * ca + (Y - p.cy) * sa) / A, v = (-(X - p.cx) * sa + (Y - p.cy) * ca) / B; all++; in += u * u + v * v <= 1.02f; } }
    float egg = all ? in / all : 0, box = 0, hull; for (int t = 0; t < 18; t++) { float C = cosf(t * .0873f), S = sinf(t * .0873f), u0 = 1e9, u1 = -1e9, v0 = 1e9, v1 = -1e9; for (int i = 0; i < m; i++) { float u = ox[i] * C + oy[i] * S, v = -ox[i] * S + oy[i] * C; u0 = MIN(u0, u); u1 = MAX(u1, u); v0 = MIN(v0, v); v1 = MAX(v1, v); } box = MAX(box, a / ((u1 - u0) * (v1 - v0) + 1)); } hull = box;
    float q; if (kind < 0) { if (egg > .925f && asp < 1.75f && brd < .12f) kind = K_ROUND; else if (asp > 2.5f) kind = K_LONG; else if (box > .76f) kind = K_SLAB; else kind = K_ODD; } if (kind == K_ROUND && egg < .93f) kind = asp > 2.5f ? K_LONG : K_ODD;
    if (kind == K_ROUND) q = .4f + .9f * sstep(.88f, .97f, egg); else if (kind == K_LONG) q = .5f + .5f * sstep(2.4f, 5, asp); else if (kind == K_SLAB) q = .55f + .3f * box; else if (kind == K_THING) q = 1.15f * sstep(.2f, .5f, hull); else q = .9f * sstep(.22f, .5f, hull);
    float sz = kind == K_ROUND ? sstep(.002f, .02f, fr) : kind == K_LONG ? sstep(.003f, .02f, fr) : sstep(.006f, .05f, fr); sz *= 1 - .6f * sstep(.3f, .55f, fr);
    p.kind = kind; p.score = (.12f + e) * q * (.25f + .75f * sz) * (1 - 1.1f * brd); if (p.score < .1f) return;
    Pieces *P = c->out; int w = -1; for (int i = 0; i < P->n; i++) if (same(&P->p[i], &p) > .62f) { if (P->p[i].score >= p.score || (P->p[i].kind == K_ROUND && kind != K_ROUND)) return; w = i; break; }
    if (w < 0) { if (P->n < MAXPIECE) w = P->n++; else { w = 0; for (int i = 1; i < P->n; i++) if (P->p[i].score < P->p[w].score) w = i; if (P->p[w].score >= p.score) return; } } P->p[w] = p;
}
/* walk around the outside of c->mask starting at its top-left dot */
static void trace(Ctx *c, int sx, int sy, int kind) {
    static float X[8192], Y[8192]; int n = 0, x = sx, y = sy, d = 0; const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1}; int w = c->w;
#define IN(a, b) ((a) >= c->bx0 && (b) >= c->by0 && (a) <= c->bx1 && (b) <= c->by1 && c->mask[(b) * w + (a)])
    do { if (n < 8192) X[n] = x, Y[n++] = y; else break; x += DX[d]; y += DY[d];   /* the inside is on the right hand */
        int fl, fr; switch (d) { case 0: fl = IN(x, y - 1); fr = IN(x, y); break; case 1: fl = IN(x, y); fr = IN(x - 1, y); break; case 2: fl = IN(x - 1, y); fr = IN(x - 1, y - 1); break; default: fl = IN(x - 1, y - 1); fr = IN(x, y - 1); }
        if (!fr) d = (d + 1) & 3; else if (fl) d = (d + 3) & 3;
    } while (x != sx || y != sy || d != 0);
#undef IN
    if (n > 12) offer(c, X, Y, n, kind);
}
/* c->mask holds something: shave off hairs, then trace each lump big enough */
static void lumps(Ctx *c, int bx0, int by0, int bx1, int by1, int open, int minpx, int kind) {
    int w = c->w; uint8_t *m = c->mask, *s = c->seen; c->bx0 = bx0; c->by0 = by0; c->bx1 = bx1; c->by1 = by1;
    if (open) { for (int y = by0; y <= by1; y++) for (int x = bx0; x <= bx1; x++) { int i = y * w + x; s[i] = m[i] && (x > 0 ? m[i - 1] : 1) && (x < w - 1 ? m[i + 1] : 1) && (y > 0 ? m[i - w] : 1) && (y < c->h - 1 ? m[i + w] : 1); }
        for (int y = by0; y <= by1; y++) for (int x = bx0; x <= bx1; x++) { int i = y * w + x; m[i] = s[i] || (x > bx0 && s[i - 1]) || (x < bx1 && s[i + 1]) || (y > by0 && s[i - w]) || (y < by1 && s[i + w]); } }
    for (int y = by0; y <= by1; y++) memset(s + y * w + bx0, 0, bx1 - bx0 + 1);
    for (int y = by0; y <= by1; y++) for (int x = bx0; x <= bx1; x++) { int i = y * w + x; if (!m[i] || s[i]) continue; int sp = 0, cnt = 0; c->stack[sp++] = i; s[i] = 1;
        while (sp) { int q = c->stack[--sp], X = q % w, Y = q / w; cnt++; if (X > bx0 && m[q - 1] && !s[q - 1]) s[q - 1] = 1, c->stack[sp++] = q - 1; if (X < bx1 && m[q + 1] && !s[q + 1]) s[q + 1] = 1, c->stack[sp++] = q + 1; if (Y > by0 && m[q - w] && !s[q - w]) s[q - w] = 1, c->stack[sp++] = q - w; if (Y < by1 && m[q + w] && !s[q + w]) s[q + w] = 1, c->stack[sp++] = q + w; }
        if (cnt >= minpx) trace(c, x, y, kind); }
}
static void by_label(Ctx *c, int nl) {
    int n = c->w * c->h; int *bb = malloc(nl * 5 * sizeof(int)); if (!bb) return; for (int i = 0; i < nl; i++) bb[i * 5] = bb[i * 5 + 1] = 1 << 20, bb[i * 5 + 2] = bb[i * 5 + 3] = -1, bb[i * 5 + 4] = 0;
    for (int i = 0; i < n; i++) { int *b = bb + c->lab[i] * 5, x = i % c->w, y = i / c->w; b[0] = MIN(b[0], x); b[1] = MIN(b[1], y); b[2] = MAX(b[2], x); b[3] = MAX(b[3], y); b[4]++; }
    for (int l = 0; l < nl; l++) { int *b = bb + l * 5; if (b[4] < 240 || b[4] > n * .6) continue; for (int y = b[1]; y <= b[3]; y++) for (int x = b[0]; x <= b[2]; x++) c->mask[y * c->w + x] = c->lab[y * c->w + x] == l; lumps(c, b[0], b[1], b[2], b[3], 1, 240, -1); }
    free(bb);
}
static int root(int *p, int i) { while (p[i] != i) i = p[i] = p[p[i]]; return i; }
/* 1. patches of one colour: neighbours join while their difference is small next to what's inside (Felzenszwalb) */
static void patches(Ctx *c) {
    int w = c->w, h = c->h, n = w * h, ne = 0; int *ea = malloc(n * 4 * sizeof(int)), *eo = malloc(n * 4 * sizeof(int)), *par = malloc(n * sizeof(int)), *sz = malloc(n * sizeof(int)); uint8_t *ed = malloc(n * 4); uint16_t *ew = malloc(n * 4 * 2); float *th = malloc(n * sizeof(float));
    if (ea && eo && par && sz && ed && ew && th) { const int D[4] = {1, w, w + 1, w - 1}; int cnt[1026] = {0};
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int d = 0; d < 4; d++) { if ((d == 0 || d == 2) && x == w - 1) continue; if (d && y == h - 1) continue; if (d == 3 && !x) continue; int i = y * w + x, j = i + D[d]; float a = c->L[i] - c->L[j], b = 1.6f * (c->A[i] - c->A[j]), e = 1.6f * (c->B[i] - c->B[j]); int v = MIN(1023, (int)(sqrtf(a * a + b * b + e * e) * 1600)); ea[ne] = i; ed[ne] = d; ew[ne] = v; cnt[v + 1]++; ne++; }
        for (int i = 1; i < 1026; i++) cnt[i] += cnt[i - 1]; for (int e = 0; e < ne; e++) eo[cnt[ew[e]]++] = e;
        const float KK[3] = {220, 900, 3200}; for (int s = 0; s < 3; s++) { for (int i = 0; i < n; i++) par[i] = i, sz[i] = 1, th[i] = KK[s];
            for (int q = 0; q < ne; q++) { int e = eo[q], a = root(par, ea[e]), b = root(par, ea[e] + D[ed[e]]); if (a == b) continue; if (ew[e] <= th[a] && ew[e] <= th[b]) { if (sz[a] < sz[b]) { int t = a; a = b; b = t; } par[b] = a; sz[a] += sz[b]; th[a] = ew[e] + KK[s] / sz[a]; } }
            int mn = 60 + 60 * s; for (int q = 0; q < ne; q++) { int e = eo[q], a = root(par, ea[e]), b = root(par, ea[e] + D[ed[e]]); if (a != b && (sz[a] < mn || sz[b] < mn)) { if (sz[a] < sz[b]) { int t = a; a = b; b = t; } par[b] = a; sz[a] += sz[b]; } }
            int nl = 0; for (int i = 0; i < n; i++) if (par[i] == i) sz[i] = nl++; for (int i = 0; i < n; i++) c->lab[i] = sz[root(par, i)]; by_label(c, nl); } }
    free(ea); free(eo); free(par); free(sz); free(ed); free(ew); free(th);
}
static void boxblur(const float *s, float *o, int w, int h, int r) { /* running mean, both ways */
    float *t = malloc(w * h * sizeof(float)); if (!t) { memcpy(o, s, w * h * sizeof(float)); return; }
    for (int y = 0; y < h; y++) { double a = 0; int n = 0; for (int x = -r; x < w; x++) { if (x + r < w) a += s[y * w + x + r], n++; if (x - r - 1 >= 0) a -= s[y * w + x - r - 1], n--; if (x >= 0) t[y * w + x] = a / n; } }
    for (int x = 0; x < w; x++) { double a = 0; int n = 0; for (int y = -r; y < h; y++) { if (y + r < h) a += t[(y + r) * w + x], n++; if (y - r - 1 >= 0) a -= t[(y - r - 1) * w + x], n--; if (y >= 0) o[y * w + x] = a / n; } } free(t);
}
/* 2. lighter or darker, redder or bluer than the neighbourhood: spoons, stems, lamps, legs */
static void against(Ctx *c) {
    int n = c->w * c->h; float *ch[3] = {c->L, c->A, c->B}; const float lim[3] = {.035f, .014f, .014f};
    for (int q = 0; q < 3; q++) for (int r = 14; r <= 48; r += 34) { boxblur(ch[q], c->t1, c->w, c->h, r); double v = 0; for (int i = 0; i < n; i++) { float d = ch[q][i] - c->t1[i]; v += d * d; } float t = MAX(lim[q], .75f * sqrt(v / n));
        for (int s = -1; s <= 1; s += 2) { for (int i = 0; i < n; i++) c->mask[i] = s * (ch[q][i] - c->t1[i]) > t; lumps(c, 0, 0, c->w - 1, c->h - 1, 1, 260, -1); } }
}
/* 3. round things */
static void rounds(Ctx *c) {
    int w = c->w, h = c->h, n = w * h; static const float RR[] = {6, 8, 10, 13, 17, 22, 28, 36, 46, 58, 72, 88}; typedef struct { float v; int i; float r; } Pk; Pk pk[72]; int np = 0;
    for (int k = 0; k < 12; k++) { float r = RR[k]; if (r * 2.1f > MIN(w, h)) break; memset(c->t1, 0, n * sizeof(float));
        for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) { int i = y * w + x; float m = c->gm[i]; if (m < .22f) continue; float gx = c->gx[i], gy = c->gy[i], l = sqrtf(gx * gx + gy * gy) + 1e-9f; for (int s = -1; s <= 1; s += 2) for (float q = .94f; q < 1.1f; q += .12f) { int X = (int)(x + s * q * r * gx / l + .5f), Y = (int)(y + s * q * r * gy / l + .5f); if (X >= 0 && Y >= 0 && X < w && Y < h) c->t1[Y * w + X] += .5f * m; } }
        int b = MAX(1, (int)(r * .09f + .5f)); boxblur(c->t1, c->t2, w, h, b); float nrm = (2 * b + 1) * (2 * b + 1) / (6.2832f * r); int R = MAX(4, (int)(r * .5f));
        for (int y = 2; y < h - 2; y++) for (int x = 2; x < w - 2; x++) { float v = c->t2[y * w + x] * nrm; if (v < .2f) continue; int top = 1; for (int j = -R; j <= R && top; j += 2) for (int q = -R; q <= R; q += 2) if (x + q >= 0 && y + j >= 0 && x + q < w && y + j < h && c->t2[(y + j) * w + x + q] * nrm > v) { top = 0; break; } if (!top) continue; Pk z = {v, y * w + x, r}; if (np < 72) pk[np++] = z; else { int lo = 0; for (int i = 1; i < np; i++) if (pk[i].v < pk[lo].v) lo = i; if (pk[lo].v < v) pk[lo] = z; } } }
    for (int k = 0; k < np; k++) { enum { T = 40, Q = 26 }; float cx = pk[k].i % w + .5f, cy = pk[k].i / w + .5f, r = pk[k].r; float g[T][Q];   /* let the outline breathe to where the edge really is */
        for (int t = 0; t < T; t++) { float C = cosf(t * 6.2832f / T), S = sinf(t * 6.2832f / T); for (int q = 0; q < Q; q++) { float rr = r * (.68f + .7f * q / (Q - 1)); int X = (int)(cx + rr * C), Y = (int)(cy + rr * S); if (X < 1 || Y < 1 || X >= w - 1 || Y >= h - 1) { g[t][q] = -.3f; continue; } int i = Y * w + X; float gl = sqrtf(c->gx[i] * c->gx[i] + c->gy[i] * c->gy[i]) + 1e-9f; g[t][q] = c->gm[i] * fabsf(c->gx[i] * C + c->gy[i] * S) / gl; } }
        float best = -1e9; int path[T], bp[T]; for (int s = 0; s < Q; s += 2) { float v[Q], nv[Q]; int8_t bk[T][Q]; for (int q = 0; q < Q; q++) v[q] = abs(q - s) <= 1 ? g[0][q] : -1e6f; for (int t = 1; t < T; t++) { for (int q = 0; q < Q; q++) { float bv = v[q]; int bd = 0; if (q && v[q - 1] - .04f > bv) bv = v[q - 1] - .04f, bd = -1; if (q < Q - 1 && v[q + 1] - .04f > bv) bv = v[q + 1] - .04f, bd = 1; nv[q] = bv + g[t][q]; bk[t][q] = bd; } memcpy(v, nv, sizeof v); }
            for (int q = MAX(0, s - 1); q <= MIN(Q - 1, s + 1); q++) if (v[q] > best) { best = v[q]; int z = q; for (int t = T - 1; t >= 0; t--) { bp[t] = z; if (t) z += bk[t][z]; } memcpy(path, bp, sizeof path); } }
        if (best / T < .3f) continue; float X[T], Y[T]; for (int t = 0; t < T; t++) { float rr = r * (.68f + .7f * (path[(t + T - 1) % T] + 2 * path[t] + path[(t + 1) % T]) / 4.f / (Q - 1)); X[t] = CL(cx + rr * cosf(t * 6.2832f / T), 0, w); Y[t] = CL(cy + rr * sinf(t * 6.2832f / T), 0, h); } offer(c, X, Y, T, K_ROUND); }
}
/* 4. the thing: how hard is it to get here from the rim of the photo? (minimum barrier distance) */
static void the_thing(Ctx *c) {
    int w = c->w, h = c->h, n = w * h; float *D = c->t1, *sum = c->t2, *U = malloc(n * sizeof(float)), *V = malloc(n * sizeof(float)); if (!U || !V) { free(U); free(V); return; } float *ch[3] = {c->L, c->A, c->B}; memset(sum, 0, n * sizeof(float));
    for (int q = 0; q < 3; q++) { const float *I = ch[q]; for (int i = 0; i < n; i++) { int x = i % w, y = i / w; U[i] = V[i] = I[i]; D[i] = (x < 2 || y < 2 || x >= w - 2 || y >= h - 2) ? 0 : 1e6f; }
        for (int p = 0; p < 4; p++) { int f = !(p & 1), s = f ? 1 : -1; for (int k = 0; k < n; k++) { int i = f ? k : n - 1 - k, x = i % w, y = i / w; for (int d = 0; d < 2; d++) { int j; if (d) { if (f ? !y : y == h - 1) continue; j = i - s * w; } else { if (f ? !x : x == w - 1) continue; j = i - s; } float u = MAX(U[j], I[i]), v = MIN(V[j], I[i]); if (u - v < D[i]) D[i] = u - v, U[i] = u, V[i] = v; } } }
        for (int i = 0; i < n; i++) sum[i] += D[i] * (q ? 2.f : 1.f); }
    float mx = 1e-6f; for (int i = 0; i < n; i++) mx = MAX(mx, sum[i]); int hist[256] = {0}; for (int i = 0; i < n; i++) hist[MIN(255, (int)(sum[i] / mx * 255))]++;
    double tot = 0, sB = 0, wB = 0, bv = 0; int bt = 90; for (int i = 0; i < 256; i++) tot += i * (double)hist[i]; for (int t = 0; t < 256; t++) { wB += hist[t]; if (!wB || wB >= n) continue; sB += t * (double)hist[t]; double a = sB / wB - (tot - sB) / (n - wB), v = wB * (n - wB) * a * a; if (v > bv) bv = v, bt = t; }
    if (mx > .1f) for (int k = 0; k < 3; k++) { float t = bt / 255.f * (k == 0 ? 1 : k == 1 ? .72f : 1.3f) * mx; for (int i = 0; i < n; i++) c->t1[i] = sum[i] > t; boxblur(c->t1, D, w, h, 2); for (int i = 0; i < n; i++) c->mask[i] = D[i] > .5f; lumps(c, 0, 0, w - 1, h - 1, 1, n / 45, K_THING); }
    free(U); free(V);
}
static int by_score(const void *a, const void *b) { float d = ((const Piece *)b)->score - ((const Piece *)a)->score; return d > 0 ? 1 : d < 0 ? -1 : 0; }

void find_pieces(const Photo *ph, Pieces *out) {
    out->n = out->nface = 0; Ctx c; memset(&c, 0, sizeof c); c.ph = ph; c.out = out; c.k = MAX(ph->w, ph->h) / (float)N0; c.w = MIN(N0, (int)(ph->w / c.k)); c.h = MIN(N0, (int)(ph->h / c.k)); int w = c.w, h = c.h, n = w * h;
    float *mem = malloc(n * 8 * sizeof(float)); uint8_t *mb = malloc(n * 2); int *mi = malloc(n * 2 * sizeof(int)); if (!mem || !mb || !mi || w < 40 || h < 40) { free(mem); free(mb); free(mi); return; }
    c.L = mem; c.A = mem + n; c.B = mem + 2 * n; c.gx = mem + 3 * n; c.gy = mem + 4 * n; c.gm = mem + 5 * n; c.t1 = mem + 6 * n; c.t2 = mem + 7 * n; c.mask = mb; c.seen = mb + n; c.lab = mi; c.stack = mi + n;
    float lin[256]; for (int i = 0; i < 256; i++) lin[i] = powf(i / 255.f, 2.2f);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint8_t v[3][9]; float o[3]; for (int k = 0; k < 9; k++) { int X = CL((int)((x + .5f + (k % 3 - 1) * .8f) * c.k), 0, ph->w - 1), Y = CL((int)((y + .5f + (k / 3 - 1) * .8f) * c.k), 0, ph->h - 1); const uint8_t *q = ph->rgb + ((size_t)Y * ph->w + X) * 3; for (int j = 0; j < 3; j++) v[j][k] = q[j]; }
        for (int j = 0; j < 3; j++) { for (int a = 1; a < 9; a++) { uint8_t t = v[j][a]; int b = a; while (b && v[j][b - 1] > t) v[j][b] = v[j][b - 1], b--; v[j][b] = t; } o[j] = (lin[v[j][3]] + lin[v[j][4]] + lin[v[j][5]]) / 3; }
        float l = cbrtf(.4122f * o[0] + .5363f * o[1] + .0515f * o[2]), m = cbrtf(.2119f * o[0] + .6807f * o[1] + .1074f * o[2]), s = cbrtf(.0883f * o[0] + .2817f * o[1] + .63f * o[2]); int i = y * w + x; c.L[i] = .2105f * l + .7936f * m - .0041f * s; c.A[i] = 1.978f * l - 2.4286f * m + .4506f * s; c.B[i] = .026f * l + .7828f * m - .8087f * s; }
    float *ch[3] = {c.L, c.A, c.B}; for (int q = 0; q < 3; q++) { boxblur(ch[q], c.t1, w, h, 1); memcpy(ch[q], c.t1, n * sizeof(float)); }
    memset(c.gx, 0, n * 3 * sizeof(float)); int hist[512] = {0}; for (int y = 1; y < h - 1; y++) for (int x = 1; x < w - 1; x++) { int i = y * w + x; float b = -1; for (int q = 0; q < 3; q++) { const float *I = ch[q] + i; float k = q ? 1.8f : 1, gx = k * (I[1] - I[-1] + .5f * (I[1 - w] - I[-1 - w] + I[1 + w] - I[-1 + w])), gy = k * (I[w] - I[-w] + .5f * (I[w - 1] - I[-w - 1] + I[w + 1] - I[-w + 1])), m = gx * gx + gy * gy; if (m > b) b = m, c.gx[i] = gx, c.gy[i] = gy; } c.gm[i] = sqrtf(b); hist[MIN(511, (int)(c.gm[i] * 400))]++; }
    int s = 0, t = 0; for (; t < 511 && s < n * .93f; t++) s += hist[t]; float nm = MAX(t / 400.f, .035f); for (int i = 0; i < n; i++) c.gm[i] = MIN(1, c.gm[i] / nm);
    rounds(&c); the_thing(&c); patches(&c); against(&c);
    qsort(out->p, out->n, sizeof(Piece), by_score); if (out->n > MAXPIECE - 20) out->n = MAXPIECE - 20; find_faces(ph, out); free(mem); free(mb); free(mi);
}
