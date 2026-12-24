/* CUT-UP - what they remember (see life.h) */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include "life.h"
#include "log.h"
static char dir[240] = "people/life"; static const char MAGIC[8] = "CULIFE1\n";
#define N (6 + 9 + FRIENDS * 2)
void life_open(const char *people) { snprintf(dir, sizeof dir, "%s/life", people); mkdir(dir, 0755); }
static void path(char *o, size_t n, int id, const char *end) { snprintf(o, n, "%s/%04d.%s", dir, id, end); }
static uint32_t sum(const int32_t *v, int n) { uint32_t h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ (uint32_t)v[i]) * 16777619u, h ^= h >> 13; return h; }
static void pack(const Life *l, int32_t *v) { int k = 0; v[k++] = l->id; v[k++] = (int32_t)l->first; v[k++] = (int32_t)(l->first >> 32); v[k++] = (int32_t)l->last; v[k++] = (int32_t)(l->last >> 32); v[k++] = l->outings; v[k++] = l->pokes; v[k++] = l->dances; v[k++] = l->meals; v[k++] = l->visits; v[k++] = l->learned; v[k++] = l->fond; v[k++] = l->last_meal; v[k++] = 0; v[k++] = 0; for (int i = 0; i < FRIENDS; i++) v[k++] = l->pal[i].id, v[k++] = l->pal[i].feel; }
static int in(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
int life_load(int id, Life *l) {
    char p[300], m[8]; int32_t v[N]; uint32_t c; memset(l, 0, sizeof *l); l->id = id; path(p, sizeof p, id, "life"); FILE *f = fopen(p, "rb"); if (!f) return 0;
    int ok = fread(m, 1, 8, f) == 8 && !memcmp(m, MAGIC, 8) && fread(v, 4, N, f) == N && fread(&c, 4, 1, f) == 1 && c == sum(v, N) && v[0] == id; fclose(f); if (!ok) { nlog("life: %d has forgotten everything", id); return 0; }
    int k = 1; l->first = (uint32_t)v[1] | (int64_t)v[2] << 32; l->last = (uint32_t)v[3] | (int64_t)v[4] << 32; k = 5; int *q[] = {&l->outings, &l->pokes, &l->dances, &l->meals, &l->visits, &l->learned}; for (int i = 0; i < 6; i++) *q[i] = in(v[k++], 0, 100000000); l->fond = in(v[k++], -20, 20); l->last_meal = in(v[k++], 0, 8); k += 2; for (int i = 0; i < FRIENDS; i++) l->pal[i].id = v[k++], l->pal[i].feel = in(v[k++], -5, 5); return 1;
}
int life_save(const Life *l) {
    char p[300], t[300]; int32_t v[N]; pack(l, v); uint32_t c = sum(v, N); path(p, sizeof p, l->id, "life"); path(t, sizeof t, l->id, "new"); FILE *f = fopen(t, "wb"); int ok = f != 0;
    if (f) { ok = fwrite(MAGIC, 1, 8, f) == 8 && fwrite(v, 4, N, f) == N && fwrite(&c, 4, 1, f) == 1; if (fflush(f)) ok = 0; if (fsync(fileno(f))) ok = 0; if (fclose(f)) ok = 0; if (ok && rename(t, p)) ok = 0; if (!ok) remove(t); }
    if (!ok) nlog("life: couldn't write %d: %s", l->id, strerror(errno)); return ok;
}
int life_feel(const Life *l, int id) { for (int i = 0; i < FRIENDS; i++) if (l->pal[i].id == id) return l->pal[i].feel; return 0; }
void life_meet(Life *l, int id, int by) { int e = -1; for (int i = 0; i < FRIENDS; i++) { if (l->pal[i].id == id) { e = i; break; } if (e < 0 && !l->pal[i].id) e = i; } if (e < 0) { e = 0; for (int i = 1; i < FRIENDS; i++) if (abs(l->pal[i].feel) < abs(l->pal[e].feel)) e = i; } if (l->pal[e].id != id) l->pal[e].id = id, l->pal[e].feel = 0; l->pal[e].feel = in(l->pal[e].feel + by, -5, 5); }
