/* the stage without the app: alivefilm outdir people-folder id meal.raw script  -> every pose at half size (film.rgb) and the sound (film.s16, stereo 44100). FULL=1: whole size. FAST=1: no film
 * script: "pose what" pairs, e.g. "40 1 90 2 200 11": the DO_ numbers of alive.h */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include "../stage.h"
#include "../keep.h"
#include "../life.h"
#include "../sound.h"
#include "../alive.h"
Page clean; static FILE *o, *a; static int fr, nev, out, na, at[200], what[200], next_; static struct { int k, p; } e[16]; static Photo ph; static uint8_t raw[960 * 720 * 3]; static double t0, worst, all; static int np, fed;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int hurried(void) { return 0; } void ev(int k, int p) { if (nev < 16) e[nev].k = k, e[nev++].p = p; }
int stage_meal(Photo *m) { return photo_make(m, raw, 960, 720); }
static int go(Page *p, int n) {
    static uint8_t h[512 * 384 * 3]; const int full = getenv("FULL") != 0; static const uint8_t *last; if (p) last = p->px; double t = now(); if (p) { double d = t - t0; if (fr > 3) { all += d; np++; if (d > worst) worst = d; } for (int y = 0; y < 384; y++) for (int x = 0; x < 512; x++) for (int q = 0; q < 3; q++) { const uint8_t *s = p->px + (y * 2 * SW + x * 2) * 3 + q; h[(y * 512 + x) * 3 + q] = (s[0] + s[3] + s[SW * 3] + s[SW * 3 + 3]) / 4; } }
    if (!getenv("FAST")) usleep(9000);
    for (int i = 0; i < nev; i++) sound_play(e[i].k, e[i].p);
    nev = 0; for (int i = 0; i < n; i++) { if (!getenv("FAST")) { if (!full) fwrite(h, 1, sizeof h, o); else if (last) fwrite(last, 1, SW * SH * 3, o); } static int16_t b[3675 * 2]; sound_mix(b, 3675); fwrite(b, 4, 3675, a); fr++; while (next_ < na && at[next_] <= fr) { if (what[next_] == DO_HUNGRY) fed = 1; alive_press(what[next_++]); } }
    if (fed && alive_parked() > 0) { static Page tp; if (!tp.px) tp = (Page){SW, SH, malloc(SW * SH * 3)}; alive_table(&tp, 1, "", ""); FILE *f = fopen("table.ppm", "wb"); fprintf(f, "P6 %d %d 255\n", SW, SH); fwrite(tp.px, 3, SW * SH, f); fclose(f); fed = 0; }
    t0 = now(); return out;
}
int put(Page *p, int n) { return go(p, n); } int hold(void) { return go(0, 1); }
int main(int c, char **v) {
    if (c < 6) return 1; Page pg = {SW, SH, malloc(SW * SH * 3)}; clean = (Page){SW, SH, malloc(SW * SH * 3)}; show_paper(&clean); if (!scene_start()) return 1;
    FILE *f = fopen(v[4], "rb"); if (!f || fread(raw, sizeof raw, 1, f) != 1) return 1; fclose(f); char s[400]; snprintf(s, sizeof s, "%s/film.rgb", v[1]); o = fopen(s, "wb"); snprintf(s, sizeof s, "%s/film.s16", v[1]); a = fopen(s, "wb"); if (!o || !a) return 1;
    for (char *q = strtok(v[5], " "); q && na < 200; q = strtok(0, " ")) { at[na] = atoi(q); q = strtok(0, " "); if (!q) break; what[na++] = atoi(q); }
    printf("%d people\n", keep_open(v[2])); life_open(v[2]); sound_make(44100); sleep(1); static Figure g; if (!keep_load(atoi(v[3]), &g, &ph)) return 1; t0 = now(); double b = now(); int r = alive_run(&pg, &g, &ph, atoi(v[3])); printf("%s: ran %d, %d poses, a picture takes %.1f ms, the slowest %.0f ms, %.1f s\n", g.name, r, fr, all / np * 1e3, worst * 1e3, now() - b); sound_stop(); fclose(o); fclose(a); free(pg.px); free(clean.px); return 0; }
