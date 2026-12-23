/* the cutting, keeping and letting go without the app: cutfilm outdir photo.raw seed  -> every shown picture at half size, and a list of sounds */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../stage.h"
#include "../keep.h"
#include "../sound.h"
Page clean; static FILE *o, *e; static int fr; int hurried(void) { return 0; } void ev(int k, int p) { fprintf(e, "%d %d %d\n", fr, k, p); }
int put(Page *p, int n) { static uint8_t h[512 * 384 * 3]; for (int y = 0; y < 384; y++) for (int x = 0; x < 512; x++) for (int q = 0; q < 3; q++) { const uint8_t *s = p->px + (y * 2 * SW + x * 2) * 3 + q; h[(y * 512 + x) * 3 + q] = (s[0] + s[3] + s[SW * 3] + s[SW * 3 + 3]) / 4; } for (int i = 0; i < n; i++) fwrite(h, 1, sizeof h, o), fr++; return 0; }
int main(int c, char **v) { if (c < 4) return 1; char n[300]; snprintf(n, sizeof n, "%s/film.rgb", v[1]); o = fopen(n, "wb"); snprintf(n, sizeof n, "%s/film.txt", v[1]); e = fopen(n, "w"); Page pg = {SW, SH, malloc(SW * SH * 3)}; clean = (Page){SW, SH, malloc(SW * SH * 3)}; show_paper(&clean); if (!o || !e || !scene_start()) return 1;
    static uint8_t raw[960 * 720 * 3]; FILE *f = fopen(v[2], "rb"); if (!f || fread(raw, sizeof raw, 1, f) != 1) return 1; fclose(f); static Photo ph; static Pieces ps; static Casting cs; photo_make(&ph, raw, 960, 720); find_pieces(&ph, &ps); for (int i = 0; i < CASTING; i++) cast_one(&cs, i, &ph, &ps, atoi(v[3]), 0, 0);
    scene_cut(&pg, &ph, &cs.best); int cut = fr; memcpy(pg.px, clean.px, SW * SH * 3); show_meet(&pg, &ph, &cs.best, 6, 0); put(&pg, 6); scene_kept(&pg, 0); scene_gone(&pg, &ph, &cs.best, atoi(v[3])); fprintf(stderr, "%s: %d cuts, cutting %.1f s, all %.1f s\n", cs.best.name, cs.best.ncut, cut / 12., fr / 12.); fclose(o); fclose(e); return 0; }
