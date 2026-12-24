/* the wall's files, treated badly: keeptest photo.raw   (run it in an empty folder) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/resource.h>
#include "keep.h"
#include "life.h"
#define PW 1024
#define PH 768
#define OK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static uint8_t raw[960 * 720 * 3], tile[TW * TH * 3], t2[TW * TH * 3];
int main(int c, char **v) {
    if (c < 2) return 1;
    FILE *f = fopen(v[1], "rb"); OK(f && fread(raw, sizeof raw, 1, f) == 1); fclose(f); static Photo ph, q; static Pieces ps; static Casting cs; static Figure g; OK(photo_make(&ph, raw, 960, 720)); find_pieces(&ph, &ps); for (int i = 0; i < (int)sizeof tile; i++) tile[i] = i * 7;
    OK(keep_open("people") == 0); static Figure k[3]; for (int n = 0; n < 3; n++) { int nk; const Sig *s = keep_sigs(&nk); for (int i = 0; i < CASTING; i++) cast_one(&cs, i, &ph, &ps, n + 5, s, nk); k[n] = cs.best; OK(keep_save(&k[n], &ph, tile) == n + 1); }
    OK(keep_count() == 3 && keep_next() == 4 && keep_known(k[1].name)); OK(keep_open("people") == 3 && keep_next() == 4);
    for (int n = 0; n < 3; n++) { OK(keep_load(n + 1, &g, &q)); OK(!memcmp(q.rgb, ph.rgb, sizeof raw) && !memcmp(q.g[2], ph.g[2], q.mw[2] * q.mh[2])); static uint8_t a[PW * PH * 3], b[PW * PH * 3]; memset(a, 9, sizeof a); memset(b, 9, sizeof b); Page pa = {PW, PH, a}, pb = {PW, PH, b}; press_figure(&pa, &k[n], &ph, 400, 500, .8f); press_figure(&pb, &g, &q, 400, 500, .8f); OK(!memcmp(a, b, sizeof a)); OK(!strcmp(g.name, k[n].name) && !strcmp(g.line, k[n].line)); photo_free(&q); OK(keep_tile(n + 1, t2) && !memcmp(tile, t2, sizeof tile)); Who w; static Small s, s0; memset(&s0, 0, sizeof s0); small_figure(&s0, &k[n], &ph, 60); OK(keep_norns(n + 1, &w, &s) && !memcmp(&s, &s0, sizeof s) && !strcmp(w.name, k[n].name)); }
    printf("kept and read back: the same to the last dot\n");
    /* the card is full: at any point in the file */
    signal(SIGXFSZ, SIG_IGN); struct rlimit old, l; getrlimit(RLIMIT_FSIZE, &old); static const long AT[] = {0, 3, 100, 9000, 300000, 420000, 2000000, 2440000}; for (int i = 0; i < 8; i++) { l = old; l.rlim_cur = AT[i]; setrlimit(RLIMIT_FSIZE, &l); int r = keep_save(&k[0], &ph, tile); setrlimit(RLIMIT_FSIZE, &old); OK(r == 0 && keep_count() == 3 && keep_next() == 4); OK(access("people/0004.new", F_OK) && access("people/0004.who", F_OK)); }
    printf("full card: nothing lost, nothing half written\n");
    /* the plug was pulled while writing; and files that are damaged, cut short, or not ours */
    f = fopen("people/0009.new", "w"); fputs("half", f); fclose(f); f = fopen("people/0007.who", "w"); fputs("CUTUP-1\nHEAD\xff\xff\xff\xffxx", f); fclose(f); f = fopen("people/notes.txt", "w"); fputs("hello", f); fclose(f); OK(keep_open("people") == 3 && keep_next() == 8 && access("people/0009.new", F_OK)); remove("people/0007.who");
    f = fopen("people/0002.who", "rb"); static uint8_t d[4 << 20]; size_t n = fread(d, 1, sizeof d, f); fclose(f); srand(4); int bad = 0, good = 0;
    for (int i = 0; i < 400; i++) { static uint8_t e[4 << 20]; memcpy(e, d, n); size_t m = n; int how = i % 4; if (how == 0) m = rand() % n; else if (how == 1) e[rand() % 500] ^= 1 << rand() % 8; else if (how == 2) { size_t at = 8300 + TW * TH * 3 + rand() % 40000; e[at] = rand(); } else for (int j = 0; j < 30; j++) e[(size_t)rand() * 37 % n] = rand(); f = fopen("people/0002.who", "wb"); fwrite(e, 1, m, f); fclose(f); keep_open("people"); keep_tile(2, t2); Who w; static Small s; keep_norns(2, &w, &s); if (keep_load(2, &g, &q)) good++; else bad++; photo_free(&q); }
    printf("400 damaged files: %d refused, %d still fine, no crash\n", bad, good); remove("people/0002.who");
    OK(keep_open("people") == 2); OK(keep_let_go(3) && keep_count() == 1 && !access("people/let-go/0003.who", F_OK)); OK(keep_bring_back(3) && keep_count() == 2 && keep_place(3) == 1 && !access("people/0003.who", F_OK)); OK(!keep_bring_back(3) && !keep_bring_back(77)); OK(keep_let_go(3) && keep_count() == 1); OK(keep_open("people") == 1 && keep_next() == 4); { life_open("people"); Life l, m; OK(!life_load(5, &l) && l.id == 5 && !l.outings); l.outings = 12; l.fond = -7; l.first = l.last = 1766000000; for (int i = 1; i < 40; i++) life_meet(&l, i, i % 3 - 1); life_meet(&l, 77, 2); OK(life_save(&l) && life_load(5, &m) && !memcmp(&l, &m, sizeof l) && life_feel(&m, 77) == 2); FILE *q = fopen("people/life/0005.life", "rb"); static uint8_t b[4096]; size_t z = fread(b, 1, sizeof b, q); fclose(q);
        int lost = 0; for (int i = 0; i < 300; i++) { uint8_t e[4096]; memcpy(e, b, z); size_t len = i % 3 ? z : rand() % z; if (i % 3) e[rand() % z] ^= 1 << rand() % 8; q = fopen("people/life/0005.life", "wb"); fwrite(e, 1, len, q); fclose(q); lost += !life_load(5, &m); OK(m.id == 5 && m.outings >= 0 && m.fond >= -20 && m.fond <= 20); } printf("300 damaged memories: %d forgotten, no crash\n", lost); OK(keep_open("people") == 1); }
    printf("all fine\n"); photo_free(&ph); return 0;
}
