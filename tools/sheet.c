/* a wall of characters: sheet out.raw W H cols rows tag photo.raw:seed ...   ("tag" 1: raw photo is 960x720)
 * writes RGB; prints one line a character: x y bg name | line | mood | plan | stats */
#include "../cut.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int main(int c, char **v) {
    int W = atoi(v[2]), H = atoi(v[3]), C = atoi(v[4]), R = atoi(v[5]); (void)c; Page pg = {W * C, H * R, malloc((size_t)W * C * H * R * 3)}; static Pieces ps; static Figure f; Photo ph; char last[256] = ""; memset(&ph, 0, sizeof ph); double tf = 0, tb = 0, tp = 0; int nf = 0;
    static uint8_t raw[960 * 720 * 3]; Rng nr; rng_seed(&nr, 3); Page t = {W, H, malloc((size_t)W * H * 3)};
    for (int i = 0; i < C * R && i + 7 <= c && i < 256; i++) { char nm[256]; snprintf(nm, sizeof nm, "%s", v[6 + i]); char *k = strrchr(nm, ':'); unsigned seed = 1; if (k) *k = 0, seed = atoi(k + 1);
        if (strcmp(nm, last)) { FILE *fp = fopen(nm, "rb"); if (!fp) { fprintf(stderr, "no %s\n", nm); return 1; } size_t q = fread(raw, 1, sizeof raw, fp); (void)q; fclose(fp); photo_free(&ph); clock_t t0 = clock(); photo_make(&ph, raw, 960, 720); find_pieces(&ph, &ps); tf += clock() - t0; nf++; strcpy(last, nm); }
        clock_t t1 = clock(); static Sig known[256]; static Casting cs; static Small sm; if (getenv("RAWDICE")) figure_make(&f, &ph, &ps, seed); else { for (int q = 0; q < CASTING; q++) { cast_one(&cs, q, &ph, &ps, seed, known, i); if (getenv("WORST")) { static float lo; if (!q) lo = 9; if (cs.vnow.score < lo) { lo = cs.vnow.score; f = cs.now; snprintf(f.name, sizeof f.name, "%s", verdict_words(cs.vnow.why, q)); } } } if (!getenv("WORST")) f = cs.best; } known[i] = judge(&f, &ph, 0, 0).sig; small_figure(&sm, &f, &ph, 60); { static FILE *so; if (!so) so = fopen("/tmp/small.raw", "wb"); fwrite(sm.v, 1, 4096, so); fflush(so); } clock_t t2 = clock(); tb += t2 - t1; for (int j = 0; j < W * H; j++) { int e = (int)rng_f(&nr, -3, 4); for (int q = 0; q < 3; q++) { int z = INK[C_PAPER][q] + e; t.px[j * 3 + q] = z > 255 ? 255 : z; } }
        float x[4] = {-9, W + 9, W + 9, -9}, y[4] = {-9, -9, H + 9, H + 9}; press_block(&t, x, y, 4, f.bg); float foot = H * .165f, s = (H - foot - H * .055f) / (f.y1 - f.y0), sx = W * .9f / (f.x1 - f.x0); if (sx < s) s = sx; if (s > H / 780.f) s = H / 780.f;
        press_figure(&t, &f, &ph, W / 2.f - (f.x0 + f.x1) / 2 * s, H - foot - f.y1 * s - (H - foot - H * .055f - (f.y1 - f.y0) * s) * .4f, s); tp += clock() - t2;
        int X = i % C, Y = i / C; for (int j = 0; j < H; j++) memcpy(pg.px + ((size_t)(Y * H + j) * pg.w + X * W) * 3, t.px + (size_t)j * W * 3, W * 3); printf("%d|%d|%d|%s|%s|%s|%s|%d %d %d %d|%d cuts %d parts|%d\n", X * W, Y * H, f.bg, f.name, f.line, MOOD_NAME[f.mood], PLAN_NAME[f.plan], f.stat[0], f.stat[1], f.stat[2], f.stat[3], f.ncut, f.n, cs.nbest); }
    fflush(stdout); FILE *o = fopen(v[1], "wb"); fwrite(pg.px, 3, (size_t)pg.w * pg.h, o); fclose(o); fprintf(stderr, "find %.0f ms a photo, build %.1f, print %.1f ms a character\n", tf * 1e3 / CLOCKS_PER_SEC / nf, tb * 1e3 / CLOCKS_PER_SEC / (C * R), tp * 1e3 / CLOCKS_PER_SEC / (C * R));
}
