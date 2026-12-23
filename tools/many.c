/* hammer: many.c n photo.raw ... builds n figures a photo, prints them small, counts twins and odd ones */
#include "../cut.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int cmp(const void *a, const void *b) { uint64_t x = *(uint64_t *)a, y = *(uint64_t *)b; return x < y ? -1 : x > y; }
int main(int c, char **v) { int n = atoi(v[1]), tot = 0, plan[32] = {0}, bg[8] = {0}, mood[16] = {0}, bad = 0, noface = 0, few = 0, mxp = 0, mxc = 0; uint64_t *h = malloc(sizeof *h * n * c); static uint8_t raw[960 * 720 * 3]; static Pieces ps; static Figure f; Page pg = {64, 64, malloc(64 * 64 * 3)}; static char names[200000][48]; int nn = 0;
    for (int i = 2; i < c; i++) { FILE *fp = fopen(v[i], "rb"); if (!fp) continue; size_t q = fread(raw, 1, sizeof raw, fp); (void)q; fclose(fp); Photo ph; photo_make(&ph, raw, 960, 720); find_pieces(&ph, &ps);
        for (int k = 0; k < n; k++) { figure_make(&f, &ph, &ps, k + 1); press_figure(&pg, &f, &ph, 32, 40, .06f); uint64_t z = f.plan * 31 + f.bg; for (int j = 0; j < f.n; j++) { z = z * 1099511628211ull ^ (f.p[j].z * 64 + f.p[j].col * 8 + f.p[j].n + (f.p[j].cut + 1) * 4096); for (int q2 = 0; q2 < f.p[j].n; q2++) if (!isfinite(f.p[j].x[q2]) || !isfinite(f.p[j].y[q2])) bad++; for (int q2 = 0; q2 < 6; q2++) if (!isfinite(f.p[j].m[q2])) bad++; }
            h[tot++] = z; plan[f.plan]++; bg[f.bg]++; mood[f.mood]++; noface += !f.eyes; if (f.ncut < 2) few++; if (f.n > mxp) mxp = f.n; if (f.ncut > mxc) mxc = f.ncut; float W = f.x1 - f.x0, H = f.y1 - f.y0; if (W > 2600 || H > 2600 || W < 80 || H < 150) bad++, printf("odd size %s:%d %.0fx%.0f\n", v[i], k + 1, W, H); if (nn < 200000) strcpy(names[nn++], f.name); } photo_free(&ph); }
    qsort(h, tot, 8, cmp); int tw = 0; for (int i = 1; i < tot; i++) tw += h[i] == h[i - 1]; qsort(names, nn, 48, (int (*)(const void *, const void *))strcmp); int un = 1; for (int i = 1; i < nn; i++) un += strcmp(names[i], names[i - 1]) != 0;
    printf("%d figures, %d same build, %d bad, %d without eyes, most parts %d, most cuts %d, %d different names, %d with under two snips\nplans", tot, tw, bad, noface, mxp, mxc, un, few); for (int i = 0; i < 20; i++) printf(" %d", plan[i]); printf("\nbg"); for (int i = 0; i < 6; i++) printf(" %d", bg[i]); printf("\nmood"); for (int i = 0; i < NMOOD; i++) printf(" %d", mood[i]); puts(""); }
