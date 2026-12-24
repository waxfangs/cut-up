/* CUT-UP - what you see while it thinks. Nothing here is acted: the outlines are the pieces it found, the people are the ones it tried */
#include "cut.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define PX 296.f
#define PY 292.f
#define PW 520.f
#define PR (-.05f)
static void area(Page *pg, float a, float b, float c, float d, float e, float f, float g, float h, int col) { float x[4] = {a, c, e, g}, y[4] = {b, d, f, h}; press_block(pg, x, y, 4, col); }
void show_paper(Page *pg) { Rng r; rng_seed(&r, 3); for (int j = 0; j < pg->w * pg->h; j++) { int e = (int)rng_f(&r, -3, 4); for (int q = 0; q < 3; q++) { int z = INK[C_PAPER][q] + e; pg->px[j * 3 + q] = z > 255 ? 255 : z; } } }
/* photo dots -> page */
static void spot(const Photo *ph, float u, float v, float *x, float *y) { float k = PW / ph->w; u = (u - ph->w / 2.f) * k; v = (v - ph->h / 2.f) * k; *x = PX + u * cosf(PR) - v * sinf(PR); *y = PY + u * sinf(PR) + v * cosf(PR); }
static void photo_paper(Page *pg, const Photo *ph, float done) {
    Part p; memset(&p, 0, sizeof p); p.n = 4; p.cut = 0; float U[4] = {0, ph->w, ph->w, 0}, V[4] = {0, 0, ph->h, ph->h}; for (int i = 0; i < 4; i++) spot(ph, U[i], V[i], &p.x[i], &p.y[i]); float k = ph->w / PW, c = cosf(PR) * k, s = sinf(PR) * k; p.m[0] = c; p.m[2] = s; p.m[1] = -s; p.m[3] = c; p.m[4] = ph->w / 2.f - c * PX - s * PY; p.m[5] = ph->h / 2.f + s * PX - c * PY;
    p.lo = 0; p.hi = 1; p.gam = .72f; p.col = p.edge = C_PAPER; p.ew = 7; p.screen = S_DOT; p.sang = .52f; if (done >= 1) { press_part1(pg, &p, ph, 0, 0, 1); return; }    /* else it lies there already */
    float line = done * ph->h; for (int y = 0; y < 560 && y < pg->h; y++) for (int x = 0; x < 600; x++) { float u = p.m[0] * x + p.m[2] * y + p.m[4], v = p.m[1] * x + p.m[3] * y + p.m[5]; if (u < 0 || v < line || u >= ph->w || v >= ph->h) continue; memcpy(pg->px + ((size_t)y * pg->w + x) * 3, ph->rgb + ((size_t)(int)v * ph->w + (int)u) * 3, 3); }
    if (done > 0) { float x[4], y[4], q = line / ph->h * ph->h; spot(ph, -30, q - 16, &x[0], &y[0]); spot(ph, ph->w + 30, q - 16, &x[1], &y[1]); spot(ph, ph->w + 30, q + 22, &x[2], &y[2]); spot(ph, -30, q + 22, &x[3], &y[3]); press_block(pg, x, y, 4, C_BLACK); }
}
static void table(Page *pg, int left, int right) { area(pg, -9, -9, 1033, -9, 1033, 777, -9, 777, left); area(pg, 596, -9, 1033, -9, 1033, 777, 566, 777, right); }
/* The table with the whole printed photo on it is the same picture again and again, and by far the slowest thing to draw:
 * it's printed once and then copied. pg must be plain paper, as always. */
static void backdrop(Page *pg, const Photo *ph, int left, int right) {
    static uint8_t *px[2]; static struct { const void *rgb; uint32_t seed; int w, h, left, right; } k[2]; static int turn; size_t n = (size_t)pg->w * pg->h * 3;
    for (int i = 0; i < 2; i++) if (px[i] && k[i].rgb == ph->rgb && k[i].seed == ph->seed && k[i].w == pg->w && k[i].h == pg->h && k[i].left == left && k[i].right == right) { memcpy(pg->px, px[i], n); return; }
    table(pg, left, right); photo_paper(pg, ph, 1); turn ^= 1; if (!px[turn] || k[turn].w * k[turn].h != pg->w * pg->h) { free(px[turn]); px[turn] = malloc(n); } if (!px[turn]) return;
    memcpy(px[turn], pg->px, n); k[turn].rgb = ph->rgb; k[turn].seed = ph->seed; k[turn].w = pg->w; k[turn].h = pg->h; k[turn].left = left; k[turn].right = right;
}
static float shrink(int font, const char *t, float size, float w) { float a = press_text(0, font, t, 0, 0, size, -1, 0); return a > w ? size * w / a : size; }
static void seg(Page *pg, float ax, float ay, float bx, float by, float w, int col) { float dx = bx - ax, dy = by - ay, l = hypotf(dx, dy) + 1e-4f; dx *= w / 2 / l; dy *= w / 2 / l; float x[4] = {ax - dy, bx - dy, bx + dy, ax + dy}, y[4] = {ay + dx, by + dx, by - dx, ay - dx}; Part p; memset(&p, 0, sizeof p); p.cut = -1; p.n = 4; p.edge = C_NONE; p.col = col; memcpy(p.x, x, sizeof x); memcpy(p.y, y, sizeof y); press_part1(pg, &p, 0, 0, 0, 1); }
/* a dashed line that walks */
static void dashes(Page *pg, const Photo *ph, const Piece *c, float share, float phase, float w, int col) {
    float X[MAXPT + 1], Y[MAXPT + 1], tot = 0; for (int i = 0; i <= c->n; i++) { spot(ph, c->x[i % c->n], c->y[i % c->n], &X[i], &Y[i]); if (i) tot += hypotf(X[i] - X[i - 1], Y[i] - Y[i - 1]); } float stop = tot * share, pos = 0;
    for (int i = 0; i < c->n; i++) { float l = hypotf(X[i + 1] - X[i], Y[i + 1] - Y[i]); float a = -fmodf(pos + phase, 17); for (; a < l; a += 17) { float s = MAX(a, 0), e = MIN(a + 10, l); if (pos + s > stop) return; e = MIN(e, stop - pos); if (e > s) seg(pg, X[i] + (X[i + 1] - X[i]) * s / l, Y[i] + (Y[i + 1] - Y[i]) * s / l, X[i] + (X[i + 1] - X[i]) * e / l, Y[i] + (Y[i + 1] - Y[i]) * e / l, w, col); } pos += l; }
}
static void turned(Part *p, float a, float s, float x, float y) { float c = cosf(a) * s, q = sinf(a) * s; for (int i = 0; i < p->n; i++) { float u = p->x[i], v = p->y[i]; p->x[i] = x + u * c - v * q; p->y[i] = y + u * q + v * c; } }
static void scissors(Page *pg, float x, float y, float rot, float open) {
    for (int sg = -1; sg <= 1; sg += 2) { Part p; memset(&p, 0, sizeof p); p.cut = -1; p.col = C_BLACK; p.edge = C_PAPER; p.ew = 3; float a = rot + sg * open; p.n = 4; const float bx[4] = {-8, 10, 5, -2}, by[4] = {15, 10, -150, -160}; for (int i = 0; i < 4; i++) p.x[i] = bx[i] * sg, p.y[i] = by[i]; turned(&p, a, .8f, x, y); press_part1(pg, &p, 0, 0, 0, 1);
        p.n = 4; const float hx[4] = {-6, 10, -6, -22}, hy[4] = {8, 8, 58, 54}; for (int i = 0; i < 4; i++) p.x[i] = hx[i] * sg, p.y[i] = hy[i]; turned(&p, a, .8f, x, y); press_part1(pg, &p, 0, 0, 0, 1);
        p.n = 40; for (int i = 0; i < 20; i++) { float t = i * 6.2832f / 19; p.x[i] = -29 * sg + 34 * cosf(t); p.y[i] = 98 + 44 * sinf(t); p.x[39 - i] = -29 * sg + 20 * cosf(t); p.y[39 - i] = 98 + 29 * sinf(t); } turned(&p, a, .8f, x, y); press_part1(pg, &p, 0, 0, 0, 1); }
    Part p; memset(&p, 0, sizeof p); p.cut = -1; p.col = C_PAPER; p.edge = C_NONE; p.n = 12; for (int i = 0; i < 12; i++) p.x[i] = 5 * cosf(i * .5236f), p.y[i] = 5 * sinf(i * .5236f); turned(&p, 0, 1, x, y); press_part1(pg, &p, 0, 0, 0, 1);
}
void show_print(Page *pg, const Photo *ph, float done) { backdrop(pg, ph, C_OCHRE, C_OCHRE); if (done < 1) photo_paper(pg, ph, done); press_text(pg, 0, done <= 0 ? "HOLD STILL." : "PRINTING.", 36, 736, 104, C_BLACK, 0); }

static const char *KIND[K_KINDS] = {"SOMETHING ROUND", "SOMETHING LONG", "A GOOD SLAB", "AN ODD BIT", "THE THING ITSELF", "A SCRAP", "AN EYE", "A MOUTH", "A NOSE", "SOMEBODY"};
void show_look(Page *pg, const Photo *ph, const Pieces *ps, int found, int tick) {
    backdrop(pg, ph, C_OCHRE, C_PAPER); found = MIN(found, ps->n); char s[48]; int from = MAX(0, found - 14);
    for (int i = from; i < found - 1; i++) dashes(pg, ph, &ps->p[i], 1, tick * 4.f, i > found - 5 ? 3.4f : 2.2f, i > found - 7 ? C_RED : C_PAPER);
    if (found > 0) { const Piece *c = &ps->p[found - 1]; dashes(pg, ph, c, 1, tick * 4.f, 4.6f, C_RED); float x, y, u, v; int k = (tick * 3) % c->n; spot(ph, c->x[k], c->y[k], &x, &y); spot(ph, c->x[(k + 1) % c->n], c->y[(k + 1) % c->n], &u, &v); float a = atan2f(v - y, u - x) + 1.5708f;
        /* the find itself, held up to the light */ static Figure f; memset(&f, 0, sizeof f); Part *p = &f.p[0]; f.n = 1; float bx0 = 1e9, bx1 = -1e9, by0 = 1e9, by1 = -1e9; for (int i = 0; i < c->n; i++) bx0 = MIN(bx0, c->x[i]), bx1 = MAX(bx1, c->x[i]), by0 = MIN(by0, c->y[i]), by1 = MAX(by1, c->y[i]); float z = MIN(330 / (bx1 - bx0 + 1), 330 / (by1 - by0 + 1)), mx = (bx0 + bx1) / 2, my = (by0 + by1) / 2; p->n = c->n; for (int i = 0; i < c->n; i++) p->x[i] = (c->x[i] - mx) * z, p->y[i] = (c->y[i] - my) * z; p->m[0] = p->m[3] = 1 / z; p->m[4] = mx; p->m[5] = my; static const int TI[] = {C_ICE, C_RED, C_OCHRE, C_ICE, C_OCHRE}; p->lo = c->lo; p->hi = c->hi; p->gam = c->gam; p->col = TI[found % 5]; p->edge = C_BLACK; p->ew = 3; p->offx = 5; p->offy = 4; p->sang = .52f; p->screen = S_DOT; press_part1(pg, p, ph, 806 + (found % 3 - 1) * 6, 300 + (found % 2) * 8, 1);
        scissors(pg, x - 128 * sinf(a) * -1, y - 128 * cosf(a) * 1 * -1, a, .16f + .16f * (tick & 1)); snprintf(s, sizeof s, "%s.", KIND[c->kind]); press_text(pg, 0, s, 806, 600, shrink(0, s, 60, 400), C_BLACK, 1); }
    press_text(pg, 0, "LOOKING.", 36, 736, 104, C_BLACK, 0); snprintf(s, sizeof s, "%d", found); float w = press_text(pg, 0, s, 806, 736, 104, C_RED, 1); (void)w;
}
static void person(Page *pg, const Photo *ph, const Figure *f, float cx, float floor, float w, float h, float rot, float dx, float dy, float big) { static Figure g; g = *f; float s = MIN(MIN(w / (f->x1 - f->x0), h / (f->y1 - f->y0)), 1.1f) * big, mx = (f->x0 + f->x1) / 2; if (rot != 0) { float c = cosf(rot), q = sinf(rot); for (int i = 0; i < g.n; i++) { Part *p = &g.p[i]; for (int j = 0; j < p->n; j++) { float u = p->x[j] - mx, v = p->y[j] - f->y1; p->x[j] = mx + u * c - v * q; p->y[j] = f->y1 + u * q + v * c; } float a = p->m[0], b = p->m[1], d = p->m[2], e = p->m[3]; p->m[0] = a * c - d * q; p->m[2] = a * q + d * c; p->m[1] = b * c - e * q; p->m[3] = b * q + e * c; p->m[4] += a * mx + d * f->y1 - p->m[0] * mx - p->m[2] * f->y1; p->m[5] += b * mx + e * f->y1 - p->m[1] * mx - p->m[3] * f->y1; } } press_figure(pg, &g, ph, cx - mx * s + dx, floor - f->y1 * s + dy, s); }
void show_cast(Page *pg, const Photo *ph, const Casting *c, int i, int pose, int tick) {
    int done = i >= CASTING; const Figure *f = done ? &c->best : &c->now; const Verdict *v = &c->vnow; int left = f->bg == C_OCHRE ? C_RED : C_OCHRE; backdrop(pg, ph, left, f->bg); for (int k = 0; k < f->ncut; k++) dashes(pg, ph, &f->cut[k], 1, tick * 4.f, 3.6f, left == C_RED ? C_OCHRE : C_RED);
    float rot = 0, dx = 0, dy = 0, big = 1; if (pose == POSE_IN) rot = i & 1 ? .09f : -.08f, big = 1.08f; if (pose == POSE_OUT) rot = i & 1 ? .9f : -.8f, dx = i & 1 ? 190 : -40, dy = 330; person(pg, ph, f, 802, 700, 370, 620, rot, dx, dy, big);
    int ink = left == C_RED ? C_PAPER : C_BLACK; char s[64]; if (done) { press_text(pg, 0, "THIS ONE.", 36, 736, 132, ink, 0); return; } snprintf(s, sizeof s, "%d OF %d", i + 1, c->of ? c->of : CASTING); press_text(pg, 1, s, 40, 612, 34, ink, 0);
    if (pose == POSE_VERDICT || pose == POSE_OUT) { const char *t = verdict_words(v->why, i + (f->seed >> 6)); press_text(pg, 0, t, 36, 736, shrink(0, t, 118, 520), left == C_RED ? C_PAPER : C_RED, 0); } else press_text(pg, 0, "NEXT.", 36, 736, 118, ink, 0);
}
/* a name in lines that fill the poster */
static int lines(const char *n, char o[4][48]) { int c = 0; char w[48]; o[0][0] = 0; int first = 1; while (*n) { int k = 0; while (*n && *n != ' ') if (k < 47) w[k++] = *n++; else n++; while (*n == ' ') n++; w[k] = 0; int alone = !strcmp(o[c], "THE") || !strcmp(w, "OF") || !strcmp(w, "VON") || !strcmp(w, "THE"); (void)alone; if (first) { strcpy(o[c], w); first = 0; } else if (strcmp(o[c], "THE") && strlen(o[c]) + strlen(w) < 7) { strcat(o[c], " "); strcat(o[c], w); } else if (c < 3) strcpy(o[++c], w); else { if (strlen(o[c]) + strlen(w) < 40) { strcat(o[c], " "); strcat(o[c], w); } } } return c + 1; }
void show_meet(Page *pg, const Photo *ph, const Figure *f, int step, int tick) {
    (void)tick; int right = f->bg == C_PAPER || f->bg == C_BLACK ? C_RED : f->bg, disc = right == C_ICE ? C_OCHRE : C_ICE, hi = right == C_ICE || right == C_OCHRE ? C_BLACK : C_PAPER, lo = right == C_BLUE ? C_ICE : hi == C_BLACK ? (right == C_ICE ? C_RED : C_PAPER) : C_BLACK; { float hd[C_N] = {0}; for (int i = 0; i < f->n; i++) if (f->p[i].grp == G_HEAD || f->p[i].grp == G_BODY) { const Part *p = &f->p[i]; float a = 0; for (int j = 0; j < p->n; j++) { int k = (j + 1) % p->n; a += p->x[j] * p->y[k] - p->x[k] * p->y[j]; } hd[p->col] += fabsf(a); } static const int DC[3] = {C_ICE, C_OCHRE, C_RED}; int bi = -1; for (int i = 0; i < 3; i++) if (DC[i] != right && (bi < 0 || hd[DC[i]] < hd[bi] * .6f)) bi = DC[i]; disc = bi; }
    area(pg, -9, -9, 1033, -9, 1033, 777, -9, 777, C_PAPER); area(pg, 505, -9, 1033, -9, 1033, 777, 555, 777, right);
    float x[30], y[30], tall = (f->y1 - f->y0) * MIN(MIN(460 / (f->x1 - f->x0), 690 / (f->y1 - f->y0)), 1.1f), dy0 = MIN(500, MAX(300, 736 - tall * .62f)); for (int i = 0; i < 30; i++) { float t = i * 6.2832f / 30, r = 214 + 4 * sinf(i * 7.3f); x[i] = 280 + r * cosf(t); y[i] = dy0 + r * sinf(t); } press_block(pg, x, y, 30, disc); person(pg, ph, f, 276, 736, 460, 690, 0, 0, 0, 1);
    char L[4][48]; int n = lines(f->name, L); float sz[4], tot = 0; for (int i = 0; i < n; i++) { int the = !strcmp(L[i], "THE"); sz[i] = shrink(0, L[i], the ? 72 : n > 3 ? 104 : 164, 396); tot += sz[i] * .95f; } float room = 400; if (tot > room) { for (int i = 0; i < n; i++) sz[i] *= room / tot; tot = room; } float Y = 30; for (int i = 0; i < n && i < step; i++) { Y += sz[i] * .95f; press_text(pg, 0, L[i], 592, Y, sz[i], !strcmp(L[i], "THE") ? lo : hi, 0); } if (step < 4) return;
    press_text(pg, 1, f->line, 594, Y + 46, shrink(1, f->line, 32, 400), lo, 0); if (step < 5) return; for (int i = 0; i < 4; i++) { char d[4]; snprintf(d, 4, "%d", f->stat[i]); press_text(pg, 0, d, 594 + i * 103, 606, 100, lo, 0); press_text(pg, 1, STAT_NAME[i], 595 + i * 103, 634, 20, hi, 0); } if (step < 6) return;
    area(pg, 594, 654, 986, 654, 986, 658, 594, 658, lo); press_text(pg, 0, "A  KEEP", 594, 712, 44, hi, 0); press_text(pg, 0, "B  LET GO", 790, 712, 44, lo, 0);
}

/* ---- the same table, photo and tools, lent to scenes.c ---- (nothing here changes how the thinking looks) */
void show_table(Page *pg, int left, int right) { table(pg, left, right); }
void show_photo(Page *pg, const Photo *ph) { photo_paper(pg, ph, 1); }
void show_spot(const Photo *ph, float u, float v, float *x, float *y) { spot(ph, u, v, x, y); }
void show_seg(Page *pg, float ax, float ay, float bx, float by, float w, int col) { seg(pg, ax, ay, bx, by, w, col); }
void show_dashes(Page *pg, const Photo *ph, const Piece *c, int tick, float w, int col) { dashes(pg, ph, c, 1, tick * 4.f, w, col); }
void show_scissors(Page *pg, float tipx, float tipy, float rot, float open) { scissors(pg, tipx - 124 * sinf(rot), tipy + 124 * cosf(rot), rot, open); }
float show_shrink(int font, const char *t, float size, float w) { return shrink(font, t, size, w); }
