/* CUT-UP - the people you kept (see keep.h). A file is written under another name, pushed onto the card, and only then
 * given its real name: pulling the plug at any moment leaves the old wall or the new one, never half a person. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/stat.h>
#include "keep.h"
#include "log.h"

static const char MAGIC[8] = {'C', 'U', 'T', 'U', 'P', '-', '1', '\n'};
static char dir[200] = "people";
static Who *who; static Sig *sigs; static int nwho, room, next_id = 1;

static uint32_t crc(const uint8_t *p, size_t n) {
    static uint32_t t[256]; static int ok; if (!ok) { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; } ok = 1; }
    uint32_t c = 0xffffffffu; while (n--) c = t[(c ^ *p++) & 255] ^ (c >> 8); return ~c;
}
static void path_of(char *o, size_t n, int id, const char *sub) { snprintf(o, n, "%s/%s%04d.who", dir, sub, id); }

/* ---- one list of fields, used for writing and for reading ---- */
typedef struct { uint8_t *p; size_t at, n; int rd, bad; } Buf;
static void io(Buf *b, void *d, size_t n) { if (b->bad || n > b->n - b->at) { b->bad = 1; if (b->rd) memset(d, 0, n); return; } if (b->rd) memcpy(d, b->p + b->at, n); else memcpy(b->p + b->at, d, n); b->at += n; }
#define IO(x) io(b, &(x), sizeof(x))
static void count(Buf *b, int *n, int max) { IO(*n); if (*n < 0 || *n > max) { b->bad = 1; *n = 0; } }
static void head_io(Buf *b, Who *w) { IO(w->id); IO(w->when); IO(w->name); IO(w->line); IO(w->mood); IO(w->stat); IO(w->bg); IO(w->sig.mask); IO(w->sig.plan); IO(w->sig.bg); IO(w->sig.hue); if (b->rd) w->name[47] = 0, w->line[95] = 0; }
static void figure_io(Buf *b, Figure *f) {
    count(b, &f->n, MAXPART);
    for (int i = 0; i < f->n; i++) { Part *p = &f->p[i]; IO(p->cut); count(b, &p->n, MAXPT); io(b, p->x, p->n * sizeof(float)); io(b, p->y, p->n * sizeof(float)); IO(p->m); IO(p->lo); IO(p->hi); IO(p->gam); IO(p->col); IO(p->edge); IO(p->ew); IO(p->screen); IO(p->sang); IO(p->offx); IO(p->offy); IO(p->z); IO(p->grp); }
    IO(f->px); IO(f->py); count(b, &f->ncut, MAXCUT);
    for (int i = 0; i < f->ncut; i++) { Piece *p = &f->cut[i]; IO(p->kind); count(b, &p->n, MAXPT); io(b, p->x, p->n * sizeof(float)); io(b, p->y, p->n * sizeof(float)); IO(p->cx); IO(p->cy); IO(p->area); IO(p->ang); IO(p->len); IO(p->wid); IO(p->score); IO(p->edge); IO(p->r); IO(p->g); IO(p->b); IO(p->light); IO(p->chroma); IO(p->hue); IO(p->tex); IO(p->lo); IO(p->hi); IO(p->gam); IO(p->bits); }
    IO(f->x0); IO(f->y0); IO(f->x1); IO(f->y1); count(b, &f->neye, 24); for (int i = 0; i < f->neye; i++) { IO(f->eye[i].x); IO(f->eye[i].y); IO(f->eye[i].r); IO(f->eye[i].open); }
    IO(f->plan); IO(f->mood); IO(f->bg); IO(f->eyes); IO(f->heads); IO(f->legs); IO(f->seed); IO(f->name); IO(f->line); IO(f->stat);
}
static int sane(Figure *f) {        /* a file can say anything: nothing in it may lead outside the lists */
    if (f->n < 1 || f->bg < 0 || f->bg >= C_N || f->mood < 0 || f->mood >= NMOOD || !isfinite(f->x0 + f->x1 + f->y0 + f->y1) || f->x1 - f->x0 < 1 || f->y1 - f->y0 < 1) return 0;
    for (int i = 0; i < f->n; i++) { Part *p = &f->p[i]; if (p->n < 3 || p->col < 0 || p->col >= C_N || p->edge < C_NONE || p->edge >= C_N || p->grp < 0 || p->grp >= G_N || p->cut < -1 || p->cut >= f->ncut || !isfinite(p->ew + p->sang + p->offx + p->offy + p->lo + p->hi + p->gam)) return 0; for (int j = 0; j < 6; j++) if (!isfinite(p->m[j])) return 0; for (int j = 0; j < p->n; j++) if (!(fabsf(p->x[j]) < 1e5f && fabsf(p->y[j]) < 1e5f)) return 0; }
    for (int i = 0; i < 4; i++) if (f->stat[i] < 0 || f->stat[i] > 99) return 0;
    f->name[47] = 0; f->line[95] = 0; return 1;
}

/* ---- boxes ---- */
static int put_box(FILE *o, const char *tag, const void *d, uint32_t n) { uint32_t c = crc(d, n); return fwrite(tag, 1, 4, o) == 4 && fwrite(&n, 4, 1, o) == 1 && fwrite(d, 1, n, o) == n && fwrite(&c, 4, 1, o) == 1; }
/* finds a box and reads it whole. The caller frees it. 0: not there, or damaged */
static uint8_t *get_box(const char *path, const char *tag, uint32_t *len) {
    FILE *i = fopen(path, "rb"); if (!i) return 0; char m[8], t[4]; uint32_t n, c; uint8_t *d = 0;
    if (fread(m, 1, 8, i) == 8 && !memcmp(m, MAGIC, 8)) while (fread(t, 1, 4, i) == 4 && fread(&n, 4, 1, i) == 1 && n <= 8u << 20) {
        if (memcmp(t, tag, 4)) { if (fseek(i, (long)n + 4, SEEK_CUR)) break; continue; }
        d = malloc(n + 1); if (!d) break;
        if (fread(d, 1, n, i) != n || fread(&c, 4, 1, i) != 1 || c != crc(d, n)) { free(d); d = 0; } else *len = n;
        break; }
    fclose(i); return d;
}
static int read_head(const char *path, Who *w) { uint32_t n; uint8_t *d = get_box(path, "HEAD", &n); if (!d) return 0; memset(w, 0, sizeof *w); Buf b = {d, 0, n, 1, 0}; head_io(&b, w); free(d); return !b.bad && w->bg >= 0 && w->bg < C_N; }

/* ---- the wall ---- */
static int add_who(const Who *w) {
    if (nwho == room) { int r = room ? room * 2 : 64; Who *a = realloc(who, r * sizeof *a); if (a) who = a; Sig *s = realloc(sigs, r * sizeof *s); if (s) sigs = s; if (!a || !s) return 0; room = r; }
    int i = nwho++; while (i && who[i - 1].id > w->id) who[i] = who[i - 1], sigs[i] = sigs[i - 1], i--;
    who[i] = *w; sigs[i] = w->sig; return 1;
}
static void look_in(const char *sub, int take) {
    char p[300]; snprintf(p, sizeof p, "%s/%s", dir, sub); DIR *d = opendir(p); struct dirent *e; if (!d) return;
    while ((e = readdir(d))) { int id; char x[8] = "";
        if (take && strstr(e->d_name, ".new")) { char q[600]; snprintf(q, sizeof q, "%s/%s", dir, e->d_name); nlog("wall: %s was never finished, removed", e->d_name); remove(q); continue; }
        if (sscanf(e->d_name, "%d.%7s", &id, x) != 2 || strcmp(x, "who") || id < 1 || id > 99999999) continue;
        if (id >= next_id) next_id = id + 1;
        if (!take) continue;
        Who w; path_of(p, sizeof p, id, ""); if (read_head(p, &w)) { w.id = id; if (!add_who(&w)) break; } else nlog("wall: %s can't be read, left alone", e->d_name); }
    closedir(d);
}
int keep_open(const char *d) { snprintf(dir, sizeof dir, "%s", d); free(who); free(sigs); who = 0; sigs = 0; nwho = room = 0; next_id = 1; mkdir(dir, 0755); char p[300]; snprintf(p, sizeof p, "%s/let-go", dir); mkdir(p, 0755); look_in("", 1); look_in("let-go/", 0); return nwho; }
int keep_count(void) { return nwho; }
const Who *keep_who(int i) { return i >= 0 && i < nwho ? &who[i] : 0; }
int keep_place(int id) { for (int i = 0; i < nwho; i++) if (who[i].id == id) return i; return -1; }
int keep_next(void) { return next_id; }
const Sig *keep_sigs(int *n) { *n = nwho; return sigs; }
int keep_known(const char *name) { for (int i = 0; i < nwho; i++) if (!strcmp(who[i].name, name)) return 1; return 0; }

int keep_save(const Figure *f, const Photo *ph, const uint8_t *tile) {
    Who w; memset(&w, 0, sizeof w); w.id = next_id; w.when = (int64_t)time(0); memcpy(w.name, f->name, 48); memcpy(w.line, f->line, 96); w.mood = f->mood; w.bg = f->bg; memcpy(w.stat, f->stat, sizeof w.stat); w.sig = judge(f, ph, 0, 0).sig;
    static Small s; memset(&s, 0, sizeof s); small_figure(&s, f, ph, 60);
    size_t big = sizeof(Figure) + 1024; uint8_t *d = malloc(big), h[512]; if (!d) return 0;
    char tmp[300], end[300]; path_of(end, sizeof end, w.id, ""); snprintf(tmp, sizeof tmp, "%s/%04d.new", dir, w.id);
    FILE *o = fopen(tmp, "wb"); int ok = o != 0;
    if (o) {
        Buf b = {h, 0, sizeof h, 0, 0}; head_io(&b, &w); ok = !b.bad && fwrite(MAGIC, 1, 8, o) == 8 && put_box(o, "HEAD", h, b.at);
        memcpy(d, s.v, 4096); memcpy(d + 4096, s.grp, 4096); ok = ok && put_box(o, "NORN", d, 8192) && put_box(o, "TILE", tile, TW * TH * 3);
        Buf c = {d, 0, big, 0, 0}; figure_io(&c, (Figure *)f); ok = ok && !c.bad && put_box(o, "FIGU", d, c.at); free(d); d = 0;
        size_t n = (size_t)ph->w * ph->h * 3; uint8_t *q = ok ? malloc(n + 8) : 0; ok = ok && q; if (q) { memcpy(q, &ph->w, 4); memcpy(q + 4, &ph->h, 4); memcpy(q + 8, ph->rgb, n); ok = put_box(o, "FOTO", q, n + 8); free(q); }
        if (fflush(o)) ok = 0;
        if (fsync(fileno(o))) ok = 0;
        if (fclose(o)) ok = 0;
        if (ok && rename(tmp, end)) ok = 0;
        if (ok) { int k = open(dir, O_RDONLY); if (k >= 0) { fsync(k); close(k); } } else { nlog("wall: couldn't write %s: %s", end, strerror(errno)); remove(tmp); }
    } else nlog("wall: couldn't write %s: %s", tmp, strerror(errno));
    free(d); if (!ok) return 0;
    next_id++; if (!add_who(&w)) nlog("wall: no memory to show everybody, but %d is safely on the card", w.id); return w.id;
}
int keep_tile(int id, uint8_t *t) { char p[300]; uint32_t n; path_of(p, sizeof p, id, ""); uint8_t *d = get_box(p, "TILE", &n); int ok = d && n == TW * TH * 3; if (ok) memcpy(t, d, n); free(d); return ok; }
int keep_load(int id, Figure *f, Photo *ph) {
    char p[300]; uint32_t n; path_of(p, sizeof p, id, ""); memset(ph, 0, sizeof *ph); uint8_t *d = get_box(p, "FIGU", &n); if (!d) return 0;
    memset(f, 0, sizeof *f); Buf b = {d, 0, n, 1, 0}; figure_io(&b, f); free(d); if (b.bad || !sane(f)) return 0;
    d = get_box(p, "FOTO", &n); if (!d) return 0; int w = 0, h = 0; if (n > 8) memcpy(&w, d, 4), memcpy(&h, d + 4, 4);
    int ok = w >= 64 && h >= 64 && w <= 2000 && h <= 2000 && n == (uint32_t)(w * h * 3 + 8) && photo_make(ph, d + 8, w, h); free(d); return ok;
}
int keep_norns(int id, Who *w, Small *s) { char p[300]; uint32_t n; path_of(p, sizeof p, id, ""); if (!read_head(p, w)) return 0; uint8_t *d = get_box(p, "NORN", &n); int ok = d && n == 8192; if (ok) { memcpy(s->v, d, 4096); memcpy(s->grp, d + 4096, 4096); s->w = s->h = 64; } free(d); return ok; }
int keep_let_go(int id) {
    int i = keep_place(id); if (i < 0) return 0; char a[300], b[300]; path_of(a, sizeof a, id, ""); path_of(b, sizeof b, id, "let-go/"); if (rename(a, b)) { nlog("wall: couldn't let %d go: %s", id, strerror(errno)); return 0; }
    for (nwho--; i < nwho; i++) who[i] = who[i + 1], sigs[i] = sigs[i + 1];
    return 1;
}
int keep_bring_back(int id) {
    if (id < 1 || keep_place(id) >= 0) return 0;
    char a[300], b[300]; path_of(a, sizeof a, id, "let-go/"); path_of(b, sizeof b, id, ""); Who w; if (!access(b, F_OK) || !read_head(a, &w)) return 0;
    if (rename(a, b)) { nlog("wall: couldn't bring %d back: %s", id, strerror(errno)); return 0; }
    w.id = id; if (!add_who(&w)) nlog("wall: no memory to show %d, but the file is back", id); return 1;
}
