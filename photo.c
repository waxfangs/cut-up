/* CUT-UP - chance, and getting a photo ready for cheap printing */
#include "cut.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

void rng_seed(Rng *r, uint64_t s) { s ^= s >> 31; s *= 0xD6E8FEB86659FD93ull; s ^= s >> 32; s *= 0xA0761D6478BD642Full; s ^= s >> 29; r->s = s; rng_u(r); }   /* well stirred, or neighbours become twins */
uint32_t rng_u(Rng *r) { r->s += 0x9E3779B97F4A7C15ull; uint64_t z = r->s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (uint32_t)(z >> 32); }
float rng_f(Rng *r, float a, float b) { return a + (b - a) * (rng_u(r) >> 8) / 16777216.f; }
int rng_i(Rng *r, int n) { return n > 0 ? (int)(((uint64_t)rng_u(r) * n) >> 32) : 0; }
int rng_p(Rng *r, float p) { return rng_f(r, 0, 1) < p; }
float rng_n(Rng *r) { float s = 0; for (int i = 0; i < 6; i++) s += rng_f(r, -1, 1); return s * .707f; }

static uint8_t *shrink(const uint8_t *s, int w, int h, int c, int W, int H) {
    uint8_t *o = malloc((size_t)W * H * c); if (!o) return 0;
    for (int y = 0; y < H; y++) { int y0 = (int)((int64_t)y * h / H), y1 = (int)((int64_t)(y + 1) * h / H); if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < W; x++) { int x0 = (int)((int64_t)x * w / W), x1 = (int)((int64_t)(x + 1) * w / W); if (x1 <= x0) x1 = x0 + 1;
            unsigned a[3] = {0, 0, 0}, n = (y1 - y0) * (x1 - x0);
            for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) for (int k = 0; k < c; k++) a[k] += s[((size_t)j * w + i) * c + k];
            for (int k = 0; k < c; k++) o[((size_t)y * W + x) * c + k] = (a[k] + n / 2) / n; } }
    return o;
}
/* every corner of the photo gets its own full range of greys (CLAHE, 4 x 4 tiles) */
static void even_out(uint8_t *g, int w, int h) {
    enum { T = 4 }; static uint8_t lut[T][T][256];
    for (int ty = 0; ty < T; ty++) for (int tx = 0; tx < T; tx++) {
        int hist[256] = {0}, n = 0, x0 = tx * w / T, x1 = (tx + 1) * w / T, y0 = ty * h / T, y1 = (ty + 1) * h / T;
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) hist[g[y * w + x]]++, n++;
        int lim = n * 3 / 256 + 1, ex = 0; for (int i = 0; i < 256; i++) if (hist[i] > lim) ex += hist[i] - lim, hist[i] = lim;
        int c = 0; for (int i = 0; i < 256; i++) { c += hist[i] + ex / 256; int v = (int)(c * 255.0 / (n ? n : 1)); lut[ty][tx][i] = v > 255 ? 255 : v; } }
    for (int y = 0; y < h; y++) { float fy = (y + .5f) * T / h - .5f; int a = (int)floorf(fy); float v = fy - a; int b = a + 1; if (a < 0) a = 0; if (b > T - 1) b = T - 1; if (a > T - 1) a = T - 1;
        for (int x = 0; x < w; x++) { float fx = (x + .5f) * T / w - .5f; int c = (int)floorf(fx); float u = fx - c; int d = c + 1; if (c < 0) c = 0; if (d > T - 1) d = T - 1;
            int k = g[y * w + x]; g[y * w + x] = (uint8_t)((1 - v) * ((1 - u) * lut[a][c][k] + u * lut[a][d][k]) + v * ((1 - u) * lut[b][c][k] + u * lut[b][d][k]) + .5f); } }
}
int photo_make(Photo *p, const uint8_t *rgb, int w, int h) {
    memset(p, 0, sizeof *p); int m = w > h ? w : h, W = w, H = h; if (m > 960) { W = (int)((int64_t)w * 960 / m); H = (int)((int64_t)h * 960 / m); }
    p->rgb = shrink(rgb, w, h, 3, W, H); if (!p->rgb) return 0; p->w = W; p->h = H;
    p->mw[0] = W; p->mh[0] = H; if (!(p->g[0] = malloc((size_t)W * H))) { photo_free(p); return 0; }
    uint32_t hs = 2166136261u; double s = 0, ss = 0, ch = 0, wm = 0;
    for (int i = 0; i < W * H; i++) { const uint8_t *q = p->rgb + i * 3; int g = (77 * q[0] + 150 * q[1] + 29 * q[2]) >> 8; p->g[0][i] = g; s += g; ss += (double)g * g;
        int hi = q[0] > q[1] ? q[0] : q[1], lo = q[0] < q[1] ? q[0] : q[1]; if (q[2] > hi) hi = q[2]; if (q[2] < lo) lo = q[2]; ch += hi - lo; wm += q[0] - q[2]; if (i % 97 == 0) hs = (hs ^ q[0] ^ (q[1] << 8) ^ (q[2] << 16)) * 16777619u; }
    double n = W * H; s /= n; p->light = s / 255; p->contrast = fmin(1, sqrt(fmax(0, ss / n - s * s)) / 80); p->chroma = fmin(1, ch / n / 110); p->warm = fmax(0, fmin(1, .5 + wm / n / 160)); p->seed = hs;
    double gr = 0, gx2 = 0, gy2 = 0, gxy = 0; for (int y = 2; y < H - 2; y += 2) for (int x = 2; x < W - 2; x += 2) { const uint8_t *g = p->g[0] + y * W + x; double a = g[2] - g[-2], b = g[2 * W] - g[-2 * W]; gr += fabs(a) + fabs(b); gx2 += a * a; gy2 += b * b; gxy += a * b; }
    p->grain = fmin(1, gr / (n / 4) / 45); p->order = sqrt((gx2 - gy2) * (gx2 - gy2) + 4 * gxy * gxy) / (gx2 + gy2 + 1);
    even_out(p->g[0], W, H);
    for (int i = 1; i < MIPS; i++) { p->mw[i] = p->mw[i - 1] / 2; p->mh[i] = p->mh[i - 1] / 2; if (!(p->g[i] = shrink(p->g[i - 1], p->mw[i - 1], p->mh[i - 1], 1, p->mw[i], p->mh[i]))) { photo_free(p); return 0; } }
    return 1;
}
void photo_free(Photo *p) { free(p->rgb); for (int i = 0; i < MIPS; i++) free(p->g[i]); memset(p, 0, sizeof *p); }
