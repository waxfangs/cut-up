/* film.c out.rgb events.json photo.raw:seed ...   the thinking, drawn by the app's own code, 12 poses a second */
#include "../cut.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Page pg, clean; static FILE *o, *e; static int fr; static void put(int n) { for (int i = 0; i < n; i++) fwrite(pg.px, 3, pg.w * pg.h, o), fr++; }
static void ev(const char *k, int p) { static int c; fprintf(e, "%s[%.3f,\"%s\",%d]", c++ ? "," : "", fr / 12., k, p); }
#define NEW memcpy(pg.px, clean.px, 1024 * 768 * 3)
int main(int c, char **v) { pg = (Page){1024, 768, malloc(1024 * 768 * 3)}; clean = (Page){1024, 768, malloc(1024 * 768 * 3)}; show_paper(&clean); o = fopen(v[1], "wb"); e = fopen(v[2], "w"); fprintf(e, "{\"ev\":["); static uint8_t raw[960 * 720 * 3]; static Pieces ps; static Casting cs; Sig known[8]; int nk = 0;
    for (int a = 3; a < c; a++) { char *k = strrchr(v[a], ':'); unsigned seed = 1; if (k) *k = 0, seed = atoi(k + 1); FILE *f = fopen(v[a], "rb"); size_t q = fread(raw, 1, sizeof raw, f); (void)q; fclose(f); Photo ph; photo_make(&ph, raw, 960, 720); find_pieces(&ph, &ps);
        NEW; ev("click", 0); show_print(&pg, &ph, 0); put(9); ev("roll", 0); for (int i = 1; i <= 14; i++) { NEW; show_print(&pg, &ph, i / 14.f); put(1); } ev("thud", 0); put(4);
        /* faces first if there are any, then the best, slower at the start */ static Pieces show; show.n = 0; for (int i = 0; i < ps.n && show.n < 9; i++) if (ps.p[i].kind >= K_EYE) show.p[show.n++] = ps.p[i]; for (int i = 0; i < ps.n && show.n < 40; i++) if (ps.p[i].kind < K_EYE) show.p[show.n++] = ps.p[i];
        int tick = 0; for (int i = 1; i <= show.n; i++) { int hold = i < 5 ? 5 : i < 10 ? 3 : i < 16 ? 2 : 1; ev(i < 16 ? "snip" : i & 1 ? "tick" : "snip", i); for (int j = 0; j < hold; j++) { NEW; show_look(&pg, &ph, &show, i, tick++); put(1); } } put(6);
        for (int i = 0; i < CASTING; i++) { cast_one(&cs, i, &ph, &ps, seed, known, nk); int slow = i < 6, mid = i < 14; ev(slow ? "slap" : "tick", i); NEW; show_cast(&pg, &ph, &cs, i, POSE_IN, tick++); put(1); if (mid) { NEW; show_cast(&pg, &ph, &cs, i, POSE_STAND, tick++); put(slow ? 5 : 1); } if (i < 26 || i % 2) { if (slow) ev("num", i); NEW; show_cast(&pg, &ph, &cs, i, POSE_VERDICT, tick++); put(slow ? 7 : mid ? 4 : 1); } if (slow) { ev("whoosh", i); NEW; show_cast(&pg, &ph, &cs, i, POSE_OUT, tick++); put(1); } }
        fprintf(stderr, "%s: best was %d of %d, %s: %s\n", v[a], cs.nbest + 1, CASTING, cs.best.name, cs.best.line); ev("stamp", 0); for (int i = 0; i < 16; i++) { NEW; show_cast(&pg, &ph, &cs, CASTING, i ? POSE_STAND : POSE_IN, tick++); put(1); }
        for (int s = 0; s <= 6; s++) { NEW; show_meet(&pg, &ph, &cs.best, s, tick); ev(s ? s == 5 ? "num" : "land" : "thud", s); put(s == 6 ? 30 : 5); } known[nk++] = judge(&cs.best, &ph, 0, 0).sig; photo_free(&ph); }
    fprintf(e, "],\"n\":%d}", fr); fclose(e); fclose(o); fprintf(stderr, "%d frames\n", fr); }
