/* CUT-UP - the cheap press: flat paper, big dots, ink that misses a little */
#include "cut.h"
#include "fonts.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)
const uint8_t INK[C_N][3] = {{0xec,0xe8,0xde}, {0x1c,0x1a,0x20}, {0xe2,0x45,0x2a}, {0xe9,0xa6,0x2f}, {0xa9,0xc4,0xc6}, {0x2f,0x4f,0x8f}};

float press_grain = 1;      /* bigger dots for real paper, where there are 300 to the inch */
/* pinholes, like a dry press. One tile, made once */
static uint8_t worn[256][256]; static int worn_ok;
static void make_worn(void) {
    Rng r; rng_seed(&r, 5); static float a[256][256], b[256][256]; for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) a[y][x] = rng_f(&r, -1, 1), b[y][x] = 0;
    for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) b[y][x] += a[(y + j) & 255][(x + i) & 255] * (i && j ? .5f : i || j ? .8f : 1);
    for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { float big = .35f * (sinf(x * .0491f + 2 * sinf(y * .0245f)) + sinf(y * .0736f + 1)); worn[y][x] = b[y][x] + big > 3.45f ? 70 : 255; } worn_ok = 1;
}
/* how much of every dot the shape covers: 4 lines a dot, exact along the line */
static void cover_path(uint8_t *m, int bw, int bh, const float *x, const float *y, const int *end, int nc) {
    int *row = calloc(bw + 2, sizeof(int)); if (!row) return; int n = end[nc - 1]; float lo = 1e9, hi = -1e9; for (int i = 0; i < n; i++) lo = MIN(lo, y[i]), hi = MAX(hi, y[i]);
    for (int Y = 0; Y < bh; Y++) { if (Y + 1 < lo || Y > hi) { memset(m + (size_t)Y * bw, 0, bw); continue; } memset(row, 0, (bw + 2) * sizeof(int));
        for (int s = 0; s < 4; s++) { float yy = Y + (s + .5f) / 4, xs[64]; int dir[64], c = 0; for (int q = 0, st = 0; q < nc; st = end[q++]) for (int i = st; i < end[q] && c < 63; i++) { int j = i + 1 == end[q] ? st : i + 1; if ((y[i] <= yy) != (y[j] <= yy)) { float X = x[i] + (yy - y[i]) * (x[j] - x[i]) / (y[j] - y[i]); int d = y[j] > y[i] ? 1 : -1, k = c++; while (k && xs[k - 1] > X) xs[k] = xs[k - 1], dir[k] = dir[k - 1], k--; xs[k] = X; dir[k] = d; } }
            int w = 0; for (int i = 0; i + 1 < c; i++) { w += dir[i]; if (!w) continue; float a = CL(xs[i], 0, bw), b = CL(xs[i + 1], 0, bw); if (b <= a) continue; int ia = (int)a, ib = (int)b; if (ia == ib) row[ia] += (int)((b - a) * 64); else { row[ia] += (int)((ia + 1 - a) * 64); for (int q = ia + 1; q < ib; q++) row[q] += 64; if (ib < bw) row[ib] += (int)((b - ib) * 64); } } }
        for (int X = 0; X < bw; X++) m[(size_t)Y * bw + X] = MIN(255, row[X]); }
    free(row);
}
void press_cover(uint8_t *m, int bw, int bh, const float *x, const float *y, int n) { cover_path(m, bw, bh, x, y, &n, 1); }
/* the white rim that scissors leave */
void press_rim(uint8_t *m, int bw, int bh, const float *x, const float *y, int n, float r) {
    for (int i = 0; i < n; i++) { int j = (i + 1) % n; float dx = x[j] - x[i], dy = y[j] - y[i], l2 = dx * dx + dy * dy + 1e-6f; int X0 = MAX(0, (int)(MIN(x[i], x[j]) - r - 1)), X1 = MIN(bw - 1, (int)(MAX(x[i], x[j]) + r + 1)), Y0 = MAX(0, (int)(MIN(y[i], y[j]) - r - 1)), Y1 = MIN(bh - 1, (int)(MAX(y[i], y[j]) + r + 1));
        for (int Y = Y0; Y <= Y1; Y++) for (int X = X0; X <= X1; X++) { uint8_t *q = m + Y * bw + X; if (*q == 255) continue; float px = X + .5f - x[i], py = Y + .5f - y[i], t = CL((px * dx + py * dy) / l2, 0, 1); px -= t * dx; py -= t * dy; float d2 = px * px + py * py; if (d2 > (r + .5f) * (r + .5f)) continue; float v = r + .5f - sqrtf(d2); int k = v >= 1 ? 255 : (int)(v * 255); if (k > *q) *q = k; } }
}
static inline void lay(uint8_t *p, const uint8_t *c, int a) { for (int k = 0; k < 3; k++) p[k] += ((c[k] - p[k]) * a + (c[k] > p[k] ? 127 : -127)) / 255; }

void press_block(Page *pg, const float *x, const float *y, int n, int col) {
    if (!worn_ok) make_worn(); uint8_t *m = malloc((size_t)pg->w * pg->h); if (!m) return; press_cover(m, pg->w, pg->h, x, y, n);
    for (int Y = 0; Y < pg->h; Y++) for (int X = 0; X < pg->w; X++) { int a = m[Y * pg->w + X]; if (a) { a = a * worn[(Y + 77) & 255][(X + 31) & 255] / 255; lay(pg->px + ((size_t)Y * pg->w + X) * 3, INK[col], a); } } free(m);
}
static void press_part(Page *pg, const Part *p, const Photo *ph, float ox, float oy, float s) {
    float x[MAXPT], y[MAXPT], x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; for (int i = 0; i < p->n; i++) { x[i] = ox + p->x[i] * s; y[i] = oy + p->y[i] * s; x0 = MIN(x0, x[i]); y0 = MIN(y0, y[i]); x1 = MAX(x1, x[i]); y1 = MAX(y1, y[i]); }
    float ew = p->edge == C_NONE ? 0 : MAX(p->ew * s, 1.1f); int pad = (int)ew + 3, X0 = MAX(0, (int)floorf(x0) - pad), Y0 = MAX(0, (int)floorf(y0) - pad), X1 = MIN(pg->w, (int)x1 + pad + 1), Y1 = MIN(pg->h, (int)y1 + pad + 1), bw = X1 - X0, bh = Y1 - Y0; if (bw <= 0 || bh <= 0) return;
    uint8_t *m = calloc((size_t)bw * bh, 2), *e; if (!m) return; e = m + (size_t)bw * bh; for (int i = 0; i < p->n; i++) x[i] -= X0, y[i] -= Y0; press_cover(m, bw, bh, x, y, p->n);
    memcpy(e, m, (size_t)bw * bh); if (ew > 0) { press_rim(e, bw, bh, x, y, p->n, ew); for (int Y = 0; Y < bh; Y++) for (int X = 0; X < bw; X++) { int a = e[Y * bw + X]; if (a) lay(pg->px + ((size_t)(Y + Y0) * pg->w + X + X0) * 3, INK[p->edge], a); } }
    if (p->cut < 0) { for (int Y = 0; Y < bh; Y++) for (int X = 0; X < bw; X++) { int a = m[Y * bw + X]; if (a) lay(pg->px + ((size_t)(Y + Y0) * pg->w + X + X0) * 3, INK[p->col], a * worn[(Y + Y0) & 255][(X + X0) & 255] / 255); } free(m); return; }
    /* a piece of photo: paper, a colour that slipped, then black dots */
    int sx = (int)lroundf(p->offx * s), sy = (int)lroundf(p->offy * s); const uint8_t *base = INK[p->edge == C_NONE ? C_PAPER : p->edge]; float is = 1 / s, sc = hypotf(p->m[0], p->m[1]) * is; int mip = 0; while (mip < MIPS - 1 && sc > 1.5f) sc /= 2, mip++;
    const uint8_t *g = ph->g[mip]; int gw = ph->mw[mip], gh = ph->mh[mip]; float ms = 1.f / (1 << mip), cell = (p->screen == S_FINE ? 2.9f : p->screen == S_COARSE ? 4.6f : p->screen == S_LINE ? 3.1f : 3.6f) * press_grain, ca = cosf(p->sang) * (float)M_PI / cell, sa = sinf(p->sang) * (float)M_PI / cell, rg = 1 / (p->hi - p->lo + 1e-3f), hard = p->screen == S_COARSE ? 4.2f : 3.4f;
    float glut[65]; for (int i = 0; i < 65; i++) glut[i] = powf(i / 64.f, p->gam) * 1.12f - .04f;
    static float sint[1024]; static int sok; if (!sok) { for (int i = 0; i < 1024; i++) sint[i] = sinf(i * 6.2831853f / 1024); sok = 1; }
#define SN(a) sint[(int)((a) * 162.97466f + 1048576.f) & 1023]
    for (int Y = 0; Y < bh; Y++) for (int X = 0; X < bw; X++) { int a = m[Y * bw + X], b = e[Y * bw + X]; if (!b) continue; uint8_t *q = pg->px + ((size_t)(Y + Y0) * pg->w + X + X0) * 3; if (a) lay(q, base, a);
        int tx = X - sx, ty = Y - sy; if (tx >= 0 && ty >= 0 && tx < bw && ty < bh) { int t = MIN(m[ty * bw + tx], b); if (t) lay(q, INK[p->col], t); } if (!a) continue;
        float fx = (X + X0 + .5f - ox) * is, fy = (Y + Y0 + .5f - oy) * is, u = (p->m[0] * fx + p->m[2] * fy + p->m[4]) * ms - .5f, v = (p->m[1] * fx + p->m[3] * fy + p->m[5]) * ms - .5f; u = CL(u, 0, gw - 1.01f); v = CL(v, 0, gh - 1.01f); int iu = (int)u, iv = (int)v; u -= iu; v -= iv; const uint8_t *z = g + iv * gw + iu;
        float t = ((1 - v) * ((1 - u) * z[0] + u * z[1]) + v * ((1 - u) * z[gw] + u * z[gw + 1])) / 255; t = CL((t - p->lo) * rg, 0, 1) * 64; int it = MIN(63, (int)t); t = glut[it] + (t - it) * (glut[it + 1] - glut[it]);
        float A = (X + X0) * ca + (Y + Y0) * sa, B = -(X + X0) * sa + (Y + Y0) * ca, dot = p->screen == S_LINE ? SN(B * 1.6f) * .5f + .5f : SN(A) * SN(B) * .5f + .5f; int k = (int)(CL((dot - t) * hard + .5f, 0, 1) * 255); if (k) lay(q, INK[C_BLACK], k * a / 255 * worn[(Y + Y0 + 19) & 255][(X + X0 + 143) & 255] / 255); }
    free(m);
}
void press_figure(Page *pg, const Figure *f, const Photo *ph, float x, float y, float s) { if (!worn_ok) make_worn(); for (int i = 0; i < f->n; i++) press_part(pg, &f->p[i], ph, x, y, s); }

/* ---- words ---- font 0: Anton, 1: Heros. Returns the width. align: 0 left, 1 middle, 2 right. x, y: where the line stands. col -1: only measure */
float press_text(Page *pg, int font, const char *t, float x, float y, float size, int col, int align) {
    if (!worn_ok) make_worn(); float w = 0, k = size / 1000; for (const char *c = t; *c; c++) if (*c >= 32 && *c < 127) w += FGL[font][*c - 32].w * k; if (col < 0) return w; x -= align * w / 2;
    for (; *t; t++) { if (*t < 32 || *t > 126) continue; int g = *t - 32, a = FGL[font][g].a, b = FGL[font][g].b; float px[700], py[700], x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9; int end[8], nc = 0; if (b > a) { int s = a ? FEND[a - 1] : 0, n = 0; for (int c = a; c < b && nc < 8; c++) { for (int i = c == a ? s : FEND[c - 1]; i < FEND[c] && n < 700; i++) { px[n] = x + FPT[i][0] * k; py[n] = y - FPT[i][1] * k; x0 = MIN(x0, px[n]); x1 = MAX(x1, px[n]); y0 = MIN(y0, py[n]); y1 = MAX(y1, py[n]); n++; } end[nc++] = n; }
            int X0 = MAX(0, (int)floorf(x0)), Y0 = MAX(0, (int)floorf(y0)), X1 = MIN(pg->w, (int)x1 + 2), Y1 = MIN(pg->h, (int)y1 + 2), bw = X1 - X0, bh = Y1 - Y0; if (bw > 0 && bh > 0) { uint8_t *m = malloc((size_t)bw * bh); if (m) { for (int i = 0; i < n; i++) px[i] -= X0, py[i] -= Y0; cover_path(m, bw, bh, px, py, end, nc); for (int Y = 0; Y < bh; Y++) for (int X = 0; X < bw; X++) { int q = m[(size_t)Y * bw + X]; if (q) lay(pg->px + ((size_t)(Y + Y0) * pg->w + X + X0) * 3, INK[col], size > 40 ? q * worn[(Y + Y0) & 255][(X + X0) & 255] / 255 : q); } free(m); } } } x += FGL[font][g].w * k; }
    return w;
}
void press_part1(Page *pg, const Part *p, const Photo *ph, float x, float y, float s) { if (!worn_ok) make_worn(); press_part(pg, p, ph, x, y, s); }
