/* fills a wall for the tests: people outdir n photo.raw ... */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../stage.h"
#include "../keep.h"
Page clean; int put(Page *p, int n) { (void)p; (void)n; return 0; } void ev(int k, int p) { (void)k; (void)p; } int hurried(void) { return 0; }
int main(int c, char **v) { if (c < 4) return 1; clean = (Page){SW, SH, malloc(SW * SH * 3)}; show_paper(&clean); if (!scene_start()) return 1; keep_open(v[1]); static uint8_t raw[960 * 720 * 3], tile[TW * TH * 3]; static Pieces ps; static Casting cs;
    for (int i = 0, n = atoi(v[2]); i < n; i++) { static Photo ph; FILE *f = fopen(v[3 + i % (c - 3)], "rb"); if (!f || fread(raw, sizeof raw, 1, f) != 1) return 1; fclose(f); photo_free(&ph); if (!photo_make(&ph, raw, 960, 720)) return 1; find_pieces(&ph, &ps); int nk; const Sig *k = keep_sigs(&nk); for (int q = 0; q < CASTING; q++) cast_one(&cs, q, &ph, &ps, i * 31 + 7, k, nk); scene_tile(tile, &ph, &cs.best); int id = keep_save(&cs.best, &ph, tile); printf("%d %s | %s | %d %d %d %d | plan %d\n", id, cs.best.name, MOOD_NAME[cs.best.mood], cs.best.stat[0], cs.best.stat[1], cs.best.stat[2], cs.best.stat[3], cs.best.plan); }
    return 0; }
