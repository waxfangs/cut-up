/* CUT-UP - CUT OUT (see cutout.h) */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "alive.h"
#include "cutout.h"
#include "log.h"
#include "png.h"
#include "puppet.h"
#include "qr.h"
#include "send.h"
#include "sound.h"
#include "stage.h"
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)
#define Q 4                                 /* dots to a cell: shapes are worked out in cells of a third of a millimetre */
#define MM (300 / 25.4f / Q)                /* cells to a millimetre */
#define BORDER (2.4f * MM)                  /* paper left round everything */
#define SOFT   (1.9f * MM)                  /* notches narrower than twice this are filled */
#define TAB    (3.7f * MM)                  /* radius of the ink round a joint; the border comes on top */
#define HOLE   (2.1f * MM)                  /* radius: a small brass fastener goes through */
#define APART  (11.f * MM)                  /* joints nearer than this would weaken the paper */
#define TALL   (8 * 300.f / Q)              /* 8 inches */
#define CW (SHEET_W / Q)
#define CH (SHEET_H / Q)

/* ---- shapes ---- */
/* distance to the nearest 1, in cells (Felzenszwalb) */
static int far1(float *f, int n, int st, float *d, int *v, float *z) {
    int k = 0; for (int i = 0; i < n; i++) d[i] = f[i * st];
    v[0] = 0; z[0] = -1e20f; z[1] = 1e20f;
    for (int q = 1; q < n; q++) { float s; while ((s = ((d[q] + q * (float)q) - (d[v[k]] + v[k] * (float)v[k])) / (2 * q - 2 * v[k])) <= z[k]) k--; k++; v[k] = q; z[k] = s; z[k + 1] = 1e20f; }
    k = 0; for (int q = 0; q < n; q++) { while (z[k + 1] < q) k++; f[q * st] = (q - v[k]) * (float)(q - v[k]) + d[v[k]]; }
    return 1;
}
static float *distance(const uint8_t *m, int w, int h, int of) {
    int n = MAX(w, h) + 2; float *f = malloc((size_t)w * h * sizeof *f), *t = malloc((size_t)n * 2 * sizeof *t); int *v = malloc((size_t)n * sizeof *v); if (!f || !t || !v) { free(f); free(t); free(v); return 0; }
    for (int i = 0; i < w * h; i++) f[i] = (m[i] != 0) == of ? 0 : 1e9f;
    for (int x = 0; x < w; x++) far1(f + x, h, w, t, v, t + n);
    for (int y = 0; y < h; y++) far1(f + (size_t)y * w, w, 1, t, v, t + n);
    for (int i = 0; i < w * h; i++) f[i] = sqrtf(f[i]);
    free(t); free(v); return f;
}
static void paint(uint8_t *m, int w, int h, const Part *p, float s, float ox, float oy) {
    float x[MAXPT], y[MAXPT], x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9, ew = p->edge == C_NONE ? 0 : p->ew * s; for (int i = 0; i < p->n; i++) x[i] = p->x[i] * s + ox, y[i] = p->y[i] * s + oy, x0 = MIN(x0, x[i]), x1 = MAX(x1, x[i]), y0 = MIN(y0, y[i]), y1 = MAX(y1, y[i]);
    int X = MAX(0, (int)(x0 - ew) - 2), Y = MAX(0, (int)(y0 - ew) - 2), bw = MIN(w, (int)(x1 + ew) + 3) - X, bh = MIN(h, (int)(y1 + ew) + 3) - Y; if (bw < 1 || bh < 1) return;
    uint8_t *b = calloc((size_t)bw, bh); if (!b) return; for (int i = 0; i < p->n; i++) x[i] -= X, y[i] -= Y;
    press_cover(b, bw, bh, x, y, p->n); press_rim(b, bw, bh, x, y, p->n, MAX(ew, .4f)); for (int j = 0; j < bh; j++) for (int i = 0; i < bw; i++) if (b[j * bw + i] > 110) m[(j + Y) * w + i + X] = 1;
    free(b);
}
static void stick(uint8_t *m, int w, int h, float ax, float ay, float bx, float by, float r) {
    float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy + 1e-6f; for (int y = MAX(0, (int)(MIN(ay, by) - r - 1)); y <= MIN(h - 1, (int)(MAX(ay, by) + r + 1)); y++) for (int x = MAX(0, (int)(MIN(ax, bx) - r - 1)); x <= MIN(w - 1, (int)(MAX(ax, bx) + r + 1)); x++) { float t = CL(((x - ax) * dx + (y - ay) * dy) / l, 0, 1), u = x - ax - t * dx, v = y - ay - t * dy; if (u * u + v * v <= r * r) m[y * w + x] = 1; }
}
/* numbers every island 1, 2 ... ; how many. area: up to max of them */
static int islands(const uint8_t *m, int w, int h, int *id, int *st, int *area, int max) {
    int n = 0; memset(id, 0, (size_t)w * h * sizeof *id);
    for (int i = 0; i < w * h; i++) { if (!m[i] || id[i]) continue; int sp = 0, a = 0; n++; st[sp++] = i; id[i] = n; while (sp) { int q = st[--sp], x = q % w, y = q / w; a++; if (x && m[q - 1] && !id[q - 1]) id[q - 1] = n, st[sp++] = q - 1; if (x < w - 1 && m[q + 1] && !id[q + 1]) id[q + 1] = n, st[sp++] = q + 1; if (y && m[q - w] && !id[q - w]) id[q - w] = n, st[sp++] = q - w; if (y < h - 1 && m[q + w] && !id[q + w]) id[q + w] = n, st[sp++] = q + w; } if (n <= max) area[n - 1] = a; }
    return n;
}
static int nearest(const uint8_t *m, int w, int h, float x, float y, int *nx, int *ny) { float b = 1e18f; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (m[j * w + i]) { float d = (i - x) * (i - x) + (j - y) * (j - y); if (d < b) b = d, *nx = i, *ny = j; } return b < 1e17f; }

/* the outline the machine will cut: the ink, its tabs, a border, no slits, no loose islands, no holes but the ones for fasteners */
static int shape(Limb *l, const Sheet *S, const Figure *f, float s) {
    float x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; const int base = l == S->l, joints = S->stickers ? 0 : S->n;
    for (int i = 0; i < f->n; i++) if (l->mine[i]) { const Part *p = &f->p[i]; for (int k = 0; k < p->n; k++) x0 = MIN(x0, p->x[k] - p->ew), x1 = MAX(x1, p->x[k] + p->ew), y0 = MIN(y0, p->y[k] - p->ew), y1 = MAX(y1, p->y[k] + p->ew); }
    for (int i = 1; i < joints; i++) if (base || l == &S->l[i]) x0 = MIN(x0, S->l[i].jx), x1 = MAX(x1, S->l[i].jx), y0 = MIN(y0, S->l[i].jy), y1 = MAX(y1, S->l[i].jy);
    const float pad = TAB + BORDER + SOFT + 4; int w = (int)((x1 - x0) * s + 2 * pad) + 1, h = (int)((y1 - y0) * s + 2 * pad) + 1; if (w < 4 || h < 4 || w > 4000 || h > 4000) return 0;
    free(l->f); l->f = 0; l->s = s; l->w = w; l->h = h; l->ox = pad - x0 * s; l->oy = pad - y0 * s; size_t n = (size_t)w * h; uint8_t *m = calloc(n, 2), *g = m + n; int *id = malloc(n * sizeof *id), *st = malloc(n * sizeof *st), ok = 0; float *d = 0; if (!m || !id || !st) goto out;
    for (int i = 0; i < f->n; i++) if (l->mine[i]) paint(m, w, h, &f->p[i], s, l->ox, l->oy);
    memcpy(g, m, n);
    for (int i = 1; i < joints; i++) if (base || l == &S->l[i]) { float x = S->l[i].jx * s + l->ox, y = S->l[i].jy * s + l->oy; int a = 0, b = 0; if (nearest(m, w, h, x, y, &a, &b)) stick(g, w, h, x, y, a, b, 2.6f * MM); stick(g, w, h, x, y, x, y, TAB); }
    memcpy(m, g, n);
    for (int turn = 0;; turn++) {           /* islands: crumbs are dropped, the rest gets a bridge */
        if (!(d = distance(m, w, h, 1))) goto out;
        for (size_t i = 0; i < n; i++) g[i] = d[i] <= BORDER;
        int area[64], k = islands(g, w, h, id, st, area, 64); if (k < 2 || turn > 24) break;
        k = MIN(k, 64); int big = 0, odd = -1; for (int i = 1; i < k; i++) if (area[i] > area[big]) big = i;
        for (int i = 0; i < k; i++) if (i != big && (odd < 0 || area[i] > area[odd])) odd = i;
        for (size_t i = 0; i < n; i++) g[i] = m[i] && id[i] == big + 1;
        free(d); if (!(d = distance(g, w, h, 1))) goto out;
        float b = 1e9; int at = -1; for (size_t i = 0; i < n; i++) if (m[i] && id[i] == odd + 1 && d[i] < b) b = d[i], at = (int)i;
        if (at < 0 || area[odd] < 26 * MM * MM) { for (size_t i = 0; i < n; i++) if (id[i] == odd + 1) m[i] = 0; } else { int a = 0, c = 0; nearest(g, w, h, at % w, at / w, &a, &c); stick(m, w, h, at % w, at / w, a, c, 1.6f * MM); }
        free(d); d = 0; }
    for (size_t i = 0; i < n; i++) g[i] = d[i] < BORDER + SOFT;
    free(d); if (!(d = distance(g, w, h, 0))) goto out;
    for (size_t i = 0; i < n; i++) d[i] -= SOFT, g[i] = d[i] <= 0;
    { int area[1]; islands(g, w, h, id, st, area, 1); for (size_t i = 0; i < n; i++) if (g[i] && id[i] != 1) d[i] = SOFT; }      /* the outside is island 1, because the corner is empty */
    l->f = d; d = 0; ok = 1;
out: free(d); free(m); free(id); free(st); return ok;
}

/* ---- who turns where ---- */
#define PLAN 240                            /* the longest side, in rough cells, for choosing the joints */
static int add_limb(Sheet *o, const Figure *f, const uint8_t *g, int grp, int isl, const int *id, int W, int H, float s, float X, float Y, uint8_t *base, uint8_t *mine) {
    memset(mine, 0, (size_t)W * H); uint8_t take[MAXPART] = {0}; int any = 0; float mean = 0;
    for (int i = 0; i < f->n; i++) { if (g[i] != grp) continue; const Part *p = &f->p[i]; if (isl) { int hit = 0; for (int k = 0; k < p->n && !hit; k++) { int x = CL((int)(p->x[k] * s + X), 0, W - 1), y = CL((int)(p->y[k] * s + Y), 0, H - 1); hit = id[y * W + x] == isl; } if (!hit) continue; } take[i] = 1; any++; mean += i; paint(mine, W, H, p, s, X, Y); }
    if (!any) return 0;
    int area = 0; for (int i = 0; i < W * H; i++) area += mine[i];
    const float mm = s * (MAX(f->x1 - f->x0, f->y1 - f->y0)) / (8 * 25.4f); float px = f->px[grp] * s + X, py = f->py[grp] * s + Y, best = 1e9; int bx = -1, by = 0, seen = isfinite(px + py) && (f->px[grp] != 0 || f->py[grp] != 0), here = 0;
    if (!seen) { int x0 = W, x1 = 0, y0 = H, y1 = 0; for (int i = 0; i < W * H; i++) if (mine[i]) x0 = MIN(x0, i % W), x1 = MAX(x1, i % W), y0 = MIN(y0, i / W), y1 = MAX(y1, i / W); px = (x0 + x1) / 2.f; py = grp == G_HEAD ? y1 : y0; seen = 1; }
    if (seen) { int x = 0, y = 0; here = nearest(mine, W, H, px, py, &x, &y) && hypotf(x - px, y - py) < 12 * mm; }
    float *a = 0, *b = 0, *c = 0, *d = 0; if (o->n < MAXLIMB && area > 45 * mm * mm && (a = distance(mine, W, H, 1)) && (b = distance(base, W, H, 1)) && (c = distance(mine, W, H, 0)) && (d = distance(base, W, H, 0)))
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { int i = y * W + x; if (a[i] > 7 * mm || b[i] > 6 * mm) continue; int near = 0; for (int k = 1; k < o->n && !near; k++) near = hypotf(o->l[k].jx * s + X - x, o->l[k].jy * s + Y - y) < APART / MM * mm; if (near) continue;
            float v = 3 * (a[i] + b[i]) - 1.2f * MIN(c[i], 5 * mm) - 1.2f * MIN(d[i], 6 * mm) + (here ? 1.6f * hypotf(x - px, y - py) : 0); if (v < best) best = v, bx = x, by = y; }
    free(a); free(b); free(c); free(d);
    if (bx < 0) { for (int i = 0; i < f->n; i++) if (take[i]) o->l[0].mine[i] = 1; for (int i = 0; i < W * H; i++) base[i] |= mine[i]; return 0; }       /* nowhere to turn: it stays part of the body */
    Limb *l = &o->l[o->n++]; memcpy(l->mine, take, sizeof take); l->grp = grp; l->jx = (bx + .5f - X) / s; l->jy = (by + .5f - Y) / s; float body = 0; int nb = 0; for (int i = 0; i < f->n; i++) if (o->l[0].mine[i] && (f->p[i].grp == G_BODY || f->p[i].grp == G_HEAD)) body += i, nb++;
    l->front = mean / any > (nb ? body / nb : 0); return 1;
}
static const char *CALL[G_N] = {"BODY", "HEAD", "FACE", "HAT", "ARM", "ARM", "LEG", "LEG", "THING"};

/* everything on one sheet: biggest first, each at the first free spot. In cells of 1 mm or so */
#define BIN 3
#define BW (CW / BIN)
#define BH (CH / BIN)
static int lay_out(Sheet *o) {
    static uint64_t full[BH][3], it[2][BH + 4][3]; memset(full, 0, sizeof full); int done[MAXLIMB] = {0};
    for (int t = 0; t < o->n; t++) {
        int k = -1; for (int i = 0; i < o->n; i++) if (!done[i] && (k < 0 || o->l[i].w * o->l[i].h > o->l[k].w * o->l[k].h)) k = i;
        Limb *l = &o->l[k]; done[k] = 1; int found = 0, bw = l->w / BIN + 1, bh = l->h / BIN + 1;
        for (int r = 0; r < 2 && !found; r++) {
            int w = r ? bh : bw, h = r ? bw : bh, x0 = w, x1 = -1, y0 = h, y1 = -1; uint8_t *b = calloc((size_t)w * h, 1); if (!b) return 0;
            for (int y = 0; y < l->h; y++) for (int x = 0; x < l->w; x++) if (l->f[y * l->w + x] > 0) { int X = r ? bh - 1 - y / BIN : x / BIN, Y = r ? x / BIN : y / BIN; b[Y * w + X] = 1; x0 = MIN(x0, X); x1 = MAX(x1, X); y0 = MIN(y0, Y); y1 = MAX(y1, Y); }
            int iw = x1 - x0 + 1, ih = y1 - y0 + 1; if (iw > BW || ih > BH) { free(b); continue; }
            memset(it[0], 0, sizeof it[0]); memset(it[1], 0, sizeof it[1]);         /* 0: as it is, to test with; 1: with a margin, to fill in */
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (b[y * w + x]) { int X = x - x0, Y = y - y0; it[0][Y][X >> 6] |= 1ull << (X & 63); for (int j = 0; j < 5; j++) for (int i = 0; i < 5; i++) if (X + i < 192) it[1][Y + j][(X + i) >> 6] |= 1ull << ((X + i) & 63); }
            free(b);
            for (int y = 0; y + ih <= BH && !found; y++) for (int x = 0; x + iw <= BW && !found; x++) { int a = x >> 6, c = x & 63, hit = 0; for (int j = 0; j < ih && !hit; j++) for (int z = 0; z < 3 && !hit; z++) { uint64_t v = z >= a ? it[0][j][z - a] << c : 0; if (c && z > a) v |= it[0][j][z - a - 1] >> (64 - c); hit = (v & full[y + j][z]) != 0; }
                if (hit) continue;
                found = 1; l->turned = r; l->px = (x - x0) * BIN; l->py = (y - y0) * BIN;
                for (int j = 0; j < ih + 4; j++) { int Y = y + j - 2; if (Y < 0 || Y >= BH) continue; for (int i = 0; i < iw + 4; i++) if (i < 192 && it[1][j][i >> 6] >> (i & 63) & 1) { int X = x + i - 2; if (X >= 0 && X < BW) full[Y][X >> 6] |= 1ull << (X & 63); } } } }
        if (!found) return 0; }
    return 1;
}

void sheet_free(Sheet *o) { for (int i = 0; i < MAXLIMB; i++) free(o->l[i].f); free(o->rgba); memset(o, 0, sizeof *o); }
int sheet_plan(Sheet *o, const Figure *f, int stickers) {
    static const float SIZE[] = {4.4f, 3, 3, 2, 2, 2, 1.5f, 1.5f};      /* inches, the long way */
    sheet_free(o); if (f->n < 1) return 0; const float side = MAX(f->x1 - f->x0, f->y1 - f->y0); uint8_t g[MAXPART]; o->n = 1;
    o->stickers = stickers; if (stickers) { o->n = (int)(sizeof SIZE / sizeof *SIZE); for (int i = 0; i < o->n; i++) memset(o->l[i].mine, 1, (size_t)f->n); }
    else {
        puppet_groups(f, g); int has[J_N] = {0}; for (int i = 0; i < f->n; i++) has[g[i]] = 1;
        const int root = has[G_BODY] ? G_BODY : has[G_HEAD] ? G_HEAD : g[0]; o->l[0].grp = root;
        for (int i = 0; i < f->n; i++) { if (g[i] == J_PROPL) g[i] = G_ARML; if (g[i] == J_PROPR) g[i] = G_ARMR; if (g[i] == G_FACE || g[i] == G_HAT) g[i] = has[G_HEAD] ? G_HEAD : root; if (g[i] == G_PROP) g[i] = root; if (g[i] == root) o->l[0].mine[i] = 1; }
        const float s = PLAN / side; const int W = (int)((f->x1 - f->x0) * s) + 24, H = (int)((f->y1 - f->y0) * s) + 24; const float X = 12 - f->x0 * s, Y = 12 - f->y0 * s; size_t n = (size_t)W * H; uint8_t *base = calloc(n, 3), *mine = base + n, *m = mine + n; int *id = malloc(n * sizeof *id), *st = malloc(n * sizeof *st);
        if (!base || !id || !st) { free(base); free(id); free(st); return 0; }
        for (int i = 0; i < f->n; i++) if (g[i] == root) paint(base, W, H, &f->p[i], s, X, Y);
        static const int IN[5] = {G_HEAD, G_ARML, G_ARMR, G_LEGL, G_LEGR};
        for (int k = 0; k < 5; k++) { int q = IN[k], area[12]; if (q == root) continue; if (q == G_HEAD) { add_limb(o, f, g, q, 0, 0, W, H, s, X, Y, base, mine); continue; }
            memset(m, 0, n); for (int i = 0; i < f->n; i++) if (g[i] == q) paint(m, W, H, &f->p[i], s, X, Y);       /* two legs under one name are two legs */
            int c = islands(m, W, H, id, st, area, 12); for (int i = 1; i <= MIN(c, 12); i++) add_limb(o, f, g, q, i, id, W, H, s, X, Y, base, mine); }
        for (int i = 0; i < f->n; i++) { int taken = 0; for (int k = 0; k < o->n; k++) { if (taken) o->l[k].mine[i] = 0; taken |= o->l[k].mine[i]; } if (!taken) o->l[0].mine[i] = 1; }        /* everything belongs somewhere, once */
        free(base); free(id); free(st); }
    for (o->s = TALL / side; o->s > .02f; o->s *= .95f) { int ok = 1; for (int i = 0; i < o->n && ok; i++) ok = shape(&o->l[i], o, f, stickers ? o->s * SIZE[i] / 8 : o->s); if (!ok) return 0; if (lay_out(o)) break; }
    if (o->s <= .02f || !(o->rgba = calloc((size_t)SHEET_W * SHEET_H, 4))) return 0;
    int back[G_N] = {0}, fore[G_N] = {0}; for (int i = 1; i < o->n; i++) (o->l[i].front ? fore : back)[o->l[i].grp]++;
    char *q = o->note, *e = q + sizeof o->note; if (stickers) snprintf(q, e - q, "%d stickers, the biggest %.1f inches.", o->n, SIZE[0] * o->s / (TALL / side)); else if (o->n == 1) snprintf(q, e - q, "One piece, no fasteners.");
    else { q += snprintf(q, e - q, "%d pieces, %d small brass fastener%s.", o->n, o->n - 1, o->n == 2 ? "" : "s"); for (int z = 0; z < 2; z++) { const int *w = z ? back : fore, a = w[G_ARML] + w[G_ARMR], l = w[G_LEGL] + w[G_LEGR]; const char *N[3]; int c = 0; if (w[G_HEAD]) N[c++] = "head"; if (a) N[c++] = a > 1 ? "arms" : "arm"; if (l) N[c++] = l > 1 ? "legs" : "leg"; if (c) q += snprintf(q, e - q, z ? " Behind the body: " : " In front of the body: "); for (int i = 0; i < c && q < e; i++) q += snprintf(q, e - q, "%s%s", N[i], i == c - 1 ? "." : i == c - 2 ? " and " : ", "); } }
    return 1;
}

/* ---- the printing ---- */
static float field(const Limb *l, float x, float y) { x = CL(x, 0, l->w - 1.001f); y = CL(y, 0, l->h - 1.001f); int i = (int)x, j = (int)y; const float *f = l->f + (size_t)j * l->w + i; x -= i; y -= j; return (1 - y) * ((1 - x) * f[0] + x * f[1]) + y * ((1 - x) * f[l->w] + x * f[l->w + 1]); }
static int ink_at(const Limb *l, const Figure *f, float x, float y) { float b = 1e18f; int c = C_PAPER; for (int i = 0; i < f->n; i++) if (l->mine[i]) { const Part *p = &f->p[i]; for (int k = 0; k < p->n; k++) { int m = (k + 1) % p->n; float u = p->x[m] - p->x[k], v = p->y[m] - p->y[k], t = CL(((x - p->x[k]) * u + (y - p->y[k]) * v) / (u * u + v * v + 1e-3f), 0, 1), d = hypotf(p->x[k] + t * u - x, p->y[k] + t * v - y); if (d <= b) b = d, c = p->col; } } return c; }
int sheet_print(Sheet *o, const Figure *f, const Photo *ph, int at) {
    Limb *l = &o->l[at]; const int w = l->w * Q, h = l->h * Q; const float s = l->s * Q; const int joints = o->stickers ? 0 : o->n; Page b = {w, h, calloc((size_t)w * h, 3)}, v = {w, h, malloc((size_t)w * h * 3)}; if (!b.px || !v.px) { free(b.px); free(v.px); return 0; } memset(v.px, 255, (size_t)w * h * 3);
    press_grain = o->stickers ? at ? 1.15f : 1.5f : 2.1f; for (int i = 0; i < f->n; i++) if (l->mine[i]) press_part1(&b, &f->p[i], ph, l->ox * Q, l->oy * Q, s), press_part1(&v, &f->p[i], ph, l->ox * Q, l->oy * Q, s); press_grain = 1;
    float jx[MAXLIMB], jy[MAXLIMB]; int jc[MAXLIMB], nj = 0; for (int i = 1; i < joints; i++) if (!at || at == i) jx[nj] = (o->l[i].jx * o->s + l->ox) * Q, jy[nj] = (o->l[i].jy * o->s + l->oy) * Q, jc[nj++] = ink_at(l, f, o->l[i].jx, o->l[i].jy);
    uint8_t white[3][256]; for (int k = 0; k < 3; k++) for (int i = 0; i < 256; i++) white[k][i] = (uint8_t)MIN(255, (i * 255 + INK[C_PAPER][k] / 2) / INK[C_PAPER][k]);       /* the paper is the real paper: nothing is printed where it's bare */
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        float d = field(l, (x + .5f) / Q - .5f, (y + .5f) / Q - .5f) * Q + .5f; if (d <= 0) continue;
        const uint8_t *under = INK[C_PAPER]; float mix = 0; for (int k = 0; k < nj; k++) { float r = hypotf(x + .5f - jx[k], y + .5f - jy[k]); d = MIN(d, r - HOLE * Q + .5f); if (r < TAB * Q + .5f) mix = CL(TAB * Q + .5f - r, 0, 1), under = INK[jc[k]]; }
        if (d <= 0) continue;
        int X = l->px * Q + (l->turned ? h - 1 - y : x) + (l->turned ? (l->h / BIN + 1) * BIN * Q - h : 0), Y = l->py * Q + (l->turned ? x : y); if (X < 0 || Y < 0 || X >= SHEET_W || Y >= SHEET_H) continue;
        const uint8_t *p = b.px + ((size_t)y * w + x) * 3, *q = v.px + ((size_t)y * w + x) * 3; int a = MAX(MAX(q[0] - p[0], q[1] - p[1]), q[2] - p[2]); uint8_t *z = o->rgba + ((size_t)Y * SHEET_W + X) * 4;
        for (int k = 0; k < 3; k++) { int c = (int)(INK[C_PAPER][k] + (under[k] - INK[C_PAPER][k]) * mix); c = p[k] + c * a / 255; c = white[k][MIN(c, 255)] & 0xf8; z[k] = (uint8_t)(c | c >> 5); }
        z[3] = d >= 1 ? 255 : (uint8_t)(d * 255); }
    free(b.px); free(v.px); return 1;
}
void sheet_trim(Sheet *o) { int x0 = SHEET_W, x1 = -1, y0 = SHEET_H, y1 = -1; for (int y = 0; y < SHEET_H; y++) for (int x = 0; x < SHEET_W; x++) if (o->rgba[((size_t)y * SHEET_W + x) * 4 + 3]) x0 = MIN(x0, x), x1 = MAX(x1, x), y0 = MIN(y0, y), y1 = MAX(y1, y); o->x0 = o->y0 = o->w = o->h = 0; if (x1 >= 0) o->x0 = x0, o->y0 = y0, o->w = x1 - x0 + 1, o->h = y1 - y0 + 1; }

/* ---- the screen ---- on the left the sheet, on the right the puppet, what it takes and where to get it */
enum { MX = 30, MY = 22, MW = 460, MH = 630 };          /* the sheet on the screen: 4.4 dots of it to one of the screen's */
static const float V = (float)SHEET_W / MW;
static struct { int x, y; } *edge; static int nedge, room, first[MAXLIMB + 1];
static int right, hi, lo;
static void quad(Page *pg, float a, float b, float c, float d, int col) { float x[4] = {a, c, c, a}, y[4] = {b, b, d, d}; press_block(pg, x, y, 4, col); }
static void disc(Page *pg, float cx, float cy, float r, int col) { Part p; memset(&p, 0, sizeof p); p.cut = -1; p.n = 24; p.col = col; p.edge = C_NONE; for (int i = 0; i < 24; i++) p.x[i] = cx + r * cosf(i * .2618f), p.y[i] = cy + r * sinf(i * .2618f); press_part1(pg, &p, 0, 0, 0, 1); }
/* the part of the sheet limb i covers, as a small picture, and its outline */
static void show_sheet(Page *pg, const Sheet *o, int dy, int upto) {
    for (int k = 0; k < upto; k++) { const Limb *l = &o->l[k]; int lw = l->turned ? (l->h / BIN + 1) * BIN : l->w, lh = l->turned ? l->w : l->h, d = k == upto - 1 ? dy : 0; int x0 = MAX(0, (int)(l->px * Q / V)), y0 = MAX(0, (int)(l->py * Q / V)), x1 = MIN(MW, (int)((l->px + lw) * Q / V) + 1), y1 = MIN(MH, (int)((l->py + lh) * Q / V) + 1);
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { if (MY + y + d < 0) continue; int r = 0, g = 0, b = 0, a = 0, n = 0; for (int j = (int)(y * V); j < (int)((y + 1) * V) && j < SHEET_H; j += 2) for (int i = (int)(x * V); i < (int)((x + 1) * V) && i < SHEET_W; i += 2) { const uint8_t *q = o->rgba + ((size_t)j * SHEET_W + i) * 4; r += q[0] * q[3]; g += q[1] * q[3]; b += q[2] * q[3]; a += q[3]; n++; }
            if (!a) continue; uint8_t *z = pg->px + ((size_t)(MY + y + d) * SW + MX + x) * 3; float t = a / (255.f * n); z[0] += (r / (float)a - z[0]) * t; z[1] += (g / (float)a - z[1]) * t; z[2] += (b / (float)a - z[2]) * t; } }
}
static void outline(const Sheet *o, int k) {        /* dots along the cut, in order round the edge */
    const Limb *l = &o->l[k]; first[k] = nedge; const float c = V / Q; int w = (int)(l->w / c) + 2, h = (int)(l->h / c) + 2; uint8_t *in = calloc((size_t)(w + 2) * (h + 2), 1); if (!in) return; const int W = w + 2;
    #define AT(x, y) in[((y) + 1) * W + (x) + 1]
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float u = x * c, v = y * c, d = u < l->w && v < l->h ? field(l, u, v) : -1; for (int i = 1; i < (o->stickers ? 0 : o->n); i++) if (!k || k == i) d = MIN(d, hypotf(o->l[i].jx * o->s + l->ox - u, o->l[i].jy * o->s + l->oy - v) - HOLE); AT(x, y) = d > 0; }
    static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { if (AT(x, y) != 1 || AT(x - 1, y)) continue;      /* walk round each edge once */
        int a = x, b = y, dir = 6; for (int n = 0; n < 6000; n++) { AT(a, b) = 2; if (nedge == room) { int r = room ? room * 2 : 4096; void *t = realloc(edge, (size_t)r * sizeof *edge); if (!t) { free(in); return; } edge = t; room = r; } float u = a * c, v = b * c; if (l->turned) { float t = u; u = (l->h / BIN + 1) * BIN - v; v = t; } edge[nedge].x = MX + (int)((l->px + u) * Q / V); edge[nedge++].y = MY + (int)((l->py + v) * Q / V);
            int t; for (t = 0; t < 8; t++) { int e = (dir + 6 + t) & 7; if (AT(a + DX[e], b + DY[e])) { a += DX[e]; b += DY[e]; dir = e; break; } } if (t == 8 || (a == x && b == y)) break; } }
    free(in);
}
static void show_line(Page *pg, int from, int to, int tick) { for (int i = from; i < to; i++) { const uint8_t *c = INK[((i - tick) % 11 + 11) % 11 < 7 ? C_RED : C_PAPER]; for (int k = 0; k < 4; k++) { int x = edge[i].x + (k & 1), y = edge[i].y + (k >> 1); if (x >= 0 && y >= 0 && x < SW && y < SH) memcpy(pg->px + ((size_t)y * SW + x) * 3, c, 3); } } }
static void grid(Page *pg, const Figure *f) {       /* the mat, the paper, and whoever's colour on the right */
    memcpy(pg->px, clean.px, SW * SH * 3); right = f->bg == C_PAPER || f->bg == C_BLACK ? C_RED : f->bg; hi = right == C_ICE || right == C_OCHRE ? C_BLACK : C_PAPER; lo = right == C_BLUE ? C_ICE : hi == C_BLACK ? (right == C_ICE ? C_RED : C_PAPER) : C_BLACK;
    quad(pg, -9, -9, 1033, 777, right); int mat = right == C_ICE ? C_OCHRE : C_ICE; quad(pg, -9, -9, 520, 777, mat); for (int i = 1; i < 11; i++) show_seg(pg, i * 47.3f, 0, i * 47.3f, 704, 1.4f, C_PAPER); for (int i = 1; i < 15; i++) show_seg(pg, 0, i * 47.3f, 520, i * 47.3f, 1.4f, C_PAPER);
    quad(pg, 0, 703, 1033, 777, C_PAPER);
}
static void stop_hint(Page *pg) { press_text(pg, 0, "B  STOP", 1000, 754, 32, C_RED, 2); }
static void say(Page *pg, const char *t, const char *name) { press_text(pg, 0, t, 548, 92, show_shrink(0, t, 88, 440), hi, 0); press_text(pg, 0, name, 550, 136, show_shrink(0, name, 36, 440), lo, 0); }
typedef struct { Page *pg, *base; const char *name; } Saving;
static int saving(float p, void *u) { Saving *s = u; if (hurried()) return 1; memcpy(s->pg->px, s->base->px, SW * SH * 3); say(s->pg, "SAVING IT.", s->name); quad(s->pg, 550, 164, 550 + 430 * MAX(p, .02f), 176, lo); return put(s->pg, 1); }
/* 0: left the app; 1: B; 2: the other way, please */
static int one(Page *pg, Page *base, Page *still, const Figure *f, const Photo *ph, int id, int stickers) {
    static Sheet S; static Puppet P; int back = 1, ok; char file[64], path[80], b[120]; Saving sv = {pg, base, f->name}; double t0 = clock();
    #define SHOW(n) do { if (put(pg, n)) { back = 0; goto out; } } while (0)
    grid(base, f); memcpy(pg->px, base->px, SW * SH * 3); say(pg, "CUTTING.", f->name); stop_hint(pg); ev(S_WHOOSH, 0); SHOW(1);
    nedge = 0; ok = sheet_plan(&S, f, stickers); if (!ok) { nlog("  cut: no memory for a sheet"); banner(pg, "NO ROOM TO CUT."); ev(S_THUD, 0); SHOW(24); goto out; }
    for (int k = 0; k < S.n; k++) { if (alive_pressed() == DO_LEAVE) goto out;
        if (!sheet_print(&S, f, ph, k)) { nlog("  cut: no memory for a limb"); banner(pg, "NO ROOM TO CUT."); ev(S_THUD, 0); SHOW(24); goto out; }
        outline(&S, k); first[k + 1] = nedge; snprintf(b, sizeof b, "%d OF %d", k + 1, S.n);
        memcpy(still->px, base->px, SW * SH * 3); say(still, "CUTTING.", f->name); stop_hint(still); press_text(still, 0, b, 548, 300, 120, hi, 0); press_text(still, 0, stickers ? "STICKER" : k ? CALL[S.l[k].grp] : "BODY", 548, 380, 64, lo, 0);
        memcpy(pg->px, still->px, SW * SH * 3); show_sheet(pg, &S, -26, k + 1); show_line(pg, 0, first[k], 0); ev(S_SLAP, k); SHOW(1);
        show_sheet(still, &S, 0, k + 1); show_line(still, 0, first[k], 0);
        for (int j = 1; j <= 5; j++) { memcpy(pg->px, still->px, SW * SH * 3); int to = first[k] + (nedge - first[k]) * j / 5; show_line(pg, first[k], to, 0); if (j < 5 && to > first[k] + 9 && to < nedge) show_scissors(pg, edge[to].x, edge[to].y, atan2f(edge[to].y - edge[to - 8].y, edge[to].x - edge[to - 8].x) + 1.5708f, j & 1 ? .3f : .08f); ev(S_SNIP, j); SHOW(1); } }
    sheet_trim(&S); show_sheet(base, &S, 0, S.n); show_line(base, 0, nedge, 0);
    { char slug[48]; int n = 0; for (const char *c = f->name; *c && n < 40; c++) { if (isalnum((unsigned char)*c)) slug[n++] = (char)tolower((unsigned char)*c); else if (n && slug[n - 1] != '-') slug[n++] = '-'; } while (n && slug[n - 1] == '-') n--; slug[n] = 0; snprintf(file, sizeof file, "%04d-%s%s.png", id, slug, stickers ? "-stickers" : ""); snprintf(path, sizeof path, "CUT/%s", file); }
    mkdir("CUT", 0755); ev(S_ROLL, 0); ok = png_write(path, S.rgba + ((size_t)S.y0 * SHEET_W + S.x0) * 4, S.w, S.h, SHEET_W * 4, S.note, saving, &sv); if (hurried()) { back = 0; goto out; }
    const float side_ = MAX(f->x1 - f->x0, f->y1 - f->y0); float wide = S.w / 300.f, high = S.h / 300.f, longway = f->x1 - f->x0 > f->y1 - f->y0, tall = (longway ? f->x1 - f->x0 : f->y1 - f->y0) * S.s * Q / 300; nlog("  %s: %s, %d pieces, %.2f x %.2f in, %.1f in the long way, %.1f s of work", ok ? "cut out" : "NOT saved", path, S.n, wide, high, tall, (clock() - t0) / CLOCKS_PER_SEC); free(S.rgba); S.rgba = 0;

    /* everything there is to know, once; after that only the puppet and the code change */
    float x0 = MX + S.x0 / V, x1 = MX + (S.x0 + S.w) / V; int dim = right == C_ICE ? C_BLACK : C_BLUE; snprintf(b, sizeof b, "%.2f IN WIDE", wide); float w = press_text(0, 0, b, 0, 0, 34, -1, 0), mid = (x0 + x1) / 2; mid = CL(mid, w / 2 + 14, 506 - w / 2);
    show_seg(base, x0, 666, x0, 692, 3, dim); show_seg(base, x1, 666, x1, 692, 3, dim); show_seg(base, x0, 679, x1, 679, 3, dim); quad(base, mid - w / 2 - 9, 660, mid + w / 2 + 9, 699, right == C_ICE ? C_OCHRE : C_ICE); press_text(base, 0, b, mid, 692, 34, dim, 1);
    if (stickers) tall = 4.4f * S.s * side_ / TALL; say(base, ok ? stickers ? "STICKERS." : "PUPPET." : "THE CARD IS FULL?", f->name); char num[3][12]; const char *what[3] = {stickers ? "STICKERS" : S.n == 1 ? "PIECE" : "PIECES", S.n == 2 ? "FASTENER" : "FASTENERS", longway ? "IN LONG" : "IN TALL"}; snprintf(num[0], 12, "%d", S.n); snprintf(num[1], 12, "%d", S.n - 1); snprintf(num[2], 12, "%.0f", tall); if (tall < 7.95f) snprintf(num[2], 12, "%.1f", tall);
    for (int i = 0, y = 232; i < 3; i++) { if (i == 1 && (S.n == 1 || stickers)) continue; float q = press_text(base, 0, num[i], 824, y, 70, hi, 0); press_text(base, 1, what[i], 824 + q + 10, y - 3, show_shrink(1, what[i], 21, 1012 - 834 - q), lo, 0); y += 76; }
    { char t[200]; if (stickers) snprintf(t, sizeof t, "Down to %.1f inches. For matte white sticker paper.", 1.5f * S.s * side_ / TALL); else snprintf(t, sizeof t, "%s", strstr(S.note, ". ") ? strstr(S.note, ". ") + 2 : ""); char *q = strstr(t, "Behind"); if (q && q > t) q[-1] = 0; if (t[0]) press_text(base, 1, t, 550, 462, show_shrink(1, t, 21, 440), hi, 0); if (q && q > t) press_text(base, 1, q, 550, 488, show_shrink(1, q, 21, 440), hi, 0); }
    press_text(base, 0, "B  THE POSTER", 1000, 754, 32, C_RED, 2); press_text(base, 0, stickers ? "LEFT / RIGHT  PUPPET" : "LEFT / RIGHT  STICKERS", 18, 754, 32, C_RED, 0);
    if (!ok) { ev(S_THUD, 0); quad(base, 550, 512, 990, 690, C_PAPER); press_text(base, 1, "This sheet couldn't be saved.", 570, 566, 26, C_BLACK, 0); press_text(base, 1, "Make some room on the SD card,", 570, 604, 26, C_BLACK, 0); press_text(base, 1, "then try again.", 570, 638, 26, C_BLACK, 0); }
    else ev(S_STAMP, 0);
    int page = ok && send_start(), had = -1; char was[64] = "?"; if (page) send_show(file);
    float ps = MIN(240 / (f->x1 - f->x0), 270 / (f->y1 - f->y0)); if (!puppet_make(&P, f, ph, ps)) nlog("  cut: no memory for the little one"); disc(base, 682, 300, 132, right == C_OCHRE ? C_ICE : C_OCHRE);
    for (int tick = 0;; tick++) {
        int d = alive_pressed(); if (d == DO_LEAVE) break;
        if (d == DO_FLIP) { back = 2; break; }
        if (tick % 12 == 0 && ok) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); const char *url = page ? send_url(ts.tv_sec + ts.tv_nsec * 1e-9) : ""; int got = send_count(); if (strcmp(url, was) || got != had) { if (had >= 0 && got > had) ev(S_NUM, 0); had = got; snprintf(was, sizeof was, "%s", url); uint8_t m[QR_N][QR_N];
            quad(base, 550, 506, 990, 692, C_PAPER); if (url[0] && qr_make(url, m)) { const int c = 5; for (int y = 0; y < QR_N; y++) for (int x = 0; x < QR_N; x++) if (m[y][x]) for (int j = 0; j < c; j++) for (int i = 0; i < c; i++) memcpy(base->px + ((size_t)(526 + y * c + j) * SW + 570 + x * c + i) * 3, INK[C_BLACK], 3);
                char h[64]; snprintf(h, sizeof h, "%s", url + 7); char *s = strchr(h, '/'); press_text(base, 0, got ? "ON ITS WAY." : "GET THE SHEET", 734, 554, 32, got ? C_RED : C_BLACK, 0); press_text(base, 1, "Scan this, or type:", 734, 582, 20, C_BLACK, 0); if (s) { *s = 0; press_text(base, 1, h, 734, 612, show_shrink(1, h, 24, 244), C_RED, 0); *s = '/'; press_text(base, 1, s, 734, 638, 24, C_RED, 0); } press_text(base, 1, "Same Wi-Fi as the Brick.", 734, 668, 20, C_BLACK, 0); }
            else { press_text(base, 0, "SAVED ON THE CARD.", 570, 560, 38, C_BLACK, 0); press_text(base, 1, "It's in Apps/CUTUP/CUT", 570, 598, 25, C_BLACK, 0); press_text(base, 1, "Turn on Wi-Fi to send it from here.", 570, 634, show_shrink(1, "Turn on Wi-Fi to send it from here.", 25, 404), C_RED, 0); } } }
        memcpy(pg->px, base->px, SW * SH * 3); show_line(pg, 0, nedge, tick);
        if (P.n) { Pose q; pose_rest(&q, 682, 432); float t = tick / 12.f * 2.1f, a = S.n > 1 && !stickers ? .55f + .45f * sinf(t * .23f) : 0; if (S.n > 1 && !stickers) { for (int i = 1; i < S.n; i++) { int g = S.l[i].grp; q.j[g].a = a * (g == G_HEAD ? P.lim[g] * .7f * sinf(t) : g == G_ARML || g == G_ARMR ? .7f * sinf(t + (g == G_ARML ? 0 : 1.2f)) : P.lim[g] * .7f * sinf(t + (g == G_LEGL ? 0 : 3.1f))); } if (tick % 46 < 2) q.shut = 1; } puppet_draw(pg, &P, &q, 0);
            for (int i = 1; i < (stickers ? 0 : S.n); i++) { Aff m; puppet_joint(&P, &q, G_BODY, &m); float u = S.l[i].jx * ps, v = S.l[i].jy * ps, x = m.a * u + m.c * v + m.e, y = m.b * u + m.d * v + m.f; disc(pg, x, y, 6.5f, C_BLACK); disc(pg, x, y, 4.6f, C_OCHRE); disc(pg, x - 1.5f, y - 1.5f, 1.5f, C_PAPER); } }
        SHOW(2); }
out: press_grain = 1; sheet_free(&S); puppet_free(&P); return back;
}
int cutout_run(Page *pg, const Figure *f, const Photo *ph, int id) {
    Page base = {SW, SH, malloc(SW * SH * 3)}, still = {SW, SH, malloc(SW * SH * 3)}; int r = 1; if (base.px && still.px) { while (alive_pressed()) ; r = 2; static int st; /* the same kind as last time */ while ((r = one(pg, &base, &still, f, ph, id, st)) == 2) st = !st; send_stop(); r = 1; } else r = 0;
    free(base.px); free(still.px); free(edge); edge = 0; nedge = room = 0; return r;
}
