/* prints what find_pieces sees: finds photo.raw w h */
#include "../cut.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
int main(int c, char **v) { int w = atoi(v[2]), h = atoi(v[3]); uint8_t *b = malloc(w * h * 3); FILE *f = fopen(v[1], "rb"); if (fread(b, 3, w * h, f) < 1) return 1; Photo p; clock_t t0 = clock(); photo_make(&p, b, w, h); clock_t t1 = clock(); static Pieces s; find_pieces(&p, &s); fprintf(stderr, "%d pieces, %.0f + %.0f ms\n", s.n, (t1 - t0) * 1e3 / CLOCKS_PER_SEC, (clock() - t1) * 1e3 / CLOCKS_PER_SEC);
    printf("%d %d\n", p.w, p.h); for (int i = 0; i < s.n; i++) { printf("%d %.3f %.3f", s.p[i].kind, s.p[i].score, s.p[i].edge); for (int j = 0; j < s.p[i].n; j++) printf(" %.1f %.1f", s.p[i].x[j], s.p[i].y[j]); puts(""); } }
