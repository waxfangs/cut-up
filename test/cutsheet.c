/* cutting sheets without the app: cutsheet photo.raw outdir from count [whole]  -> outdir/<seed>.png and a line about each */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../stage.h"
#include "../cutout.h"
#include "../png.h"
Page clean; int put(Page *p, int n) { (void)p; (void)n; return 0; } int hold(void) { return 0; } void ev(int k, int p) { (void)k; (void)p; } int hurried(void) { return 0; } int stage_meal(Photo *o) { (void)o; return 0; }
int main(int c, char **v) { if (c < 5) return 1; static uint8_t raw[960 * 720 * 3]; FILE *f = fopen(v[1], "rb"); if (!f || fread(raw, sizeof raw, 1, f) != 1) return 1; fclose(f); static Photo ph; static Pieces ps; static Casting cs; static Sheet s; if (!photo_make(&ph, raw, 960, 720)) return 1; find_pieces(&ph, &ps);
    for (int i = atoi(v[3]), e = i + atoi(v[4]); i < e; i++) { for (int q = 0; q < CASTING; q++) cast_one(&cs, q, &ph, &ps, i * 31 + 7, 0, 0); clock_t t = clock(); int ok = sheet_plan(&s, &cs.best, c > 5); clock_t t1 = clock(); for (int k = 0; ok && k < s.n; k++) ok = sheet_print(&s, &cs.best, &ph, k); if (!ok) { printf("FAILED %d\n", i); return 1; } sheet_trim(&s); clock_t t2 = clock(); char p[300]; snprintf(p, sizeof p, "%s/%d.png", v[2], i); ok = png_write(p, s.rgba + ((size_t)s.y0 * SHEET_W + s.x0) * 4, s.w, s.h, SHEET_W * 4, s.note, 0, 0); clock_t t3 = clock();
        printf("%d|%s|%d|%.2f|%.2f|%.2f|%d|%.0f %.0f %.0f|%s|%d\n", i, cs.best.name, s.n, s.w / 300., s.h / 300., (cs.best.y1 - cs.best.y0) * s.s * 4 / 300, cs.best.plan, (t1 - t) / 1e3, (t2 - t1) / 1e3, (t3 - t2) / 1e3, s.note, ok); }
    sheet_free(&s); photo_free(&ph); return 0; }
