/* CUT-UP - somebody with joints (see puppet.h) */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "stage.h"
#include "puppet.h"
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)

/* ---- loose scraps ---- printed on black and on white: what differs is see-through, what's the same is paper */
static Page black, white;
static int sheets(void) {
    if (black.px) return 1;
    uint8_t *p = malloc((size_t)SW * SH * 6); if (!p) return 0;
    memset(p, 0, (size_t)SW * SH * 3); memset(p + SW * SH * 3, 255, (size_t)SW * SH * 3);
    black = (Page){SW, SH, p}; white = (Page){SW, SH, p + SW * SH * 3}; return 1;
}
void puppet_stop(void) { free(black.px); black.px = white.px = 0; }

int scrap_make(Layer *o, DrawFn draw, void *u, int x0, int y0, int x1, int y1) {
    memset(o, 0, sizeof *o); if (!sheets()) return 0;
    x0 = CL(x0, 0, SW); x1 = CL(x1, 0, SW); y0 = CL(y0, 0, SH); y1 = CL(y1, 0, SH); if (x1 <= x0 || y1 <= y0) return 1;
    draw(&black, u); draw(&white, u);
    int w = x1 - x0 + 4, h = y1 - y0 + 4; uint32_t *d = calloc((size_t)w * h, 4);       /* two empty dots all round, so edges stay soft */
    for (int y = y0; y < y1; y++) {
        uint8_t *b = black.px + ((size_t)y * SW + x0) * 3, *q = white.px + ((size_t)y * SW + x0) * 3; uint32_t *z = d ? d + (size_t)(y - y0 + 2) * w + 2 : 0;
        for (int x = x0; x < x1 && d; x++, b += 3, q += 3, z++) {
            int a = 255 - MAX(MAX(q[0] - b[0], q[1] - b[1]), q[2] - b[2]); if (a < 5) continue; if (a > 249) a = 255;
            *z = (uint32_t)a << 24 | (uint32_t)MIN(b[0], a) << 16 | (uint32_t)MIN(b[1], a) << 8 | MIN(b[2], a); }
        memset(black.px + ((size_t)y * SW + x0) * 3, 0, (size_t)(x1 - x0) * 3); memset(white.px + ((size_t)y * SW + x0) * 3, 255, (size_t)(x1 - x0) * 3); }
    if (!d) return 0;
    o->px = d; o->w = w; o->h = h; o->x = x0 - 2; o->y = y0 - 2; return 1;
}
void scrap_free(Layer *l) { free(l->px); memset(l, 0, sizeof *l); }

static inline void over(uint8_t *o, uint32_t s) { int k = 255 - (s >> 24); if (!k) { o[0] = s >> 16; o[1] = s >> 8; o[2] = s; return; } o[0] = ((s >> 16) & 255) + (o[0] * k + 127) / 255; o[1] = ((s >> 8) & 255) + (o[1] * k + 127) / 255; o[2] = (s & 255) + (o[2] * k + 127) / 255; }
/* the part of a row where 0 <= u0 + x du < n */
static void span(float u0, float du, float n, float *a, float *b) { if (fabsf(du) < 1e-7f) { if (u0 < 0 || u0 >= n) *b = *a - 1; return; } float p = -u0 / du, q = (n - u0) / du; if (p > q) { float t = p; p = q; q = t; } *a = MAX(*a, p); *b = MIN(*b, q); }

void scrap_draw(Page *pg, const Layer *l, const Aff *m) {
    if (!l->px) return;
    if (fabsf(m->a - 1) < 2e-4f && fabsf(m->d - 1) < 2e-4f && fabsf(m->b) < 2e-4f && fabsf(m->c) < 2e-4f) {      /* lying straight: dot for dot */
        int X = (int)lroundf(l->x + m->e), Y = (int)lroundf(l->y + m->f), x0 = MAX(0, -X), x1 = MIN(l->w, pg->w - X);
        for (int y = MAX(0, -Y); y < l->h && y + Y < pg->h; y++) { const uint32_t *s = l->px + (size_t)y * l->w; uint8_t *o = pg->px + ((size_t)(y + Y) * pg->w + X + x0) * 3; for (int x = x0; x < x1; x++, o += 3) if (s[x] >> 24) over(o, s[x]); }
        return; }
    float det = m->a * m->d - m->b * m->c; if (!(fabsf(det) > 1e-4f)) return;                                     /* seen edge on, paper isn't there */
    float ia = m->d / det, ib = -m->b / det, ic = -m->c / det, id = m->a / det, y0 = 1e9, y1 = -1e9;
    for (int i = 0; i < 4; i++) { float x = l->x + (i & 1 ? l->w : 0), y = l->y + (i & 2 ? l->h : 0), Y = m->b * x + m->d * y + m->f; y0 = MIN(y0, Y); y1 = MAX(y1, Y); }
    if (!(y1 > 0 && y0 < pg->h)) return;
    for (int Y = MAX(0, (int)y0); Y <= MIN(pg->h - 1, (int)y1); Y++) {
        float px = .5f - m->e, py = Y + .5f - m->f, u = ia * px + ic * py - l->x - .5f, v = ib * px + id * py - l->y - .5f, a = 0, b = pg->w - 1;
        span(u, ia, l->w - 1.01f, &a, &b); span(v, ib, l->h - 1.01f, &a, &b); int xa = (int)ceilf(a), xb = (int)floorf(b); if (xa > xb) continue;
        int U = (int)((u + xa * ia) * 65536), V = (int)((v + xa * ib) * 65536), dU = (int)(ia * 65536), dV = (int)(ib * 65536), mu = (l->w - 1) << 16, mv = (l->h - 1) << 16; uint8_t *o = pg->px + ((size_t)Y * pg->w + xa) * 3;
        for (int X = xa; X <= xb; X++, U += dU, V += dV, o += 3) {
            if ((unsigned)U >= (unsigned)mu || (unsigned)V >= (unsigned)mv) continue;
            const uint32_t *s = l->px + (size_t)(V >> 16) * l->w + (U >> 16), *t = s + l->w; if (!((s[0] | s[1] | t[0] | t[1]) >> 24)) continue;
            if (s[0] == s[1] && s[0] == t[0] && s[0] == t[1]) { over(o, s[0]); continue; }
            uint32_t fu = (U >> 8) & 255, fv = (V >> 8) & 255, k3 = fu * fv >> 8, k1 = fu - k3, k2 = fv - k3, k0 = 256 - fu - k2;
            uint32_t rb = ((s[0] & 0xff00ff) * k0 + (s[1] & 0xff00ff) * k1 + (t[0] & 0xff00ff) * k2 + (t[1] & 0xff00ff) * k3) >> 8 & 0xff00ff, ag = ((s[0] >> 8 & 0xff00ff) * k0 + (s[1] >> 8 & 0xff00ff) * k1 + (t[0] >> 8 & 0xff00ff) * k2 + (t[1] >> 8 & 0xff00ff) * k3) & 0xff00ff00;
            over(o, rb | ag); } }
}
void scrap_at(Page *pg, const Layer *l, float x, float y, float a, float k) { float c = cosf(a) * k, s = sinf(a) * k, mx = l->x + l->w / 2.f, my = l->y + l->h / 2.f; Aff m = {c, s, -s, c, x - c * mx + s * my, y - s * mx - c * my}; scrap_draw(pg, l, &m); }

/* ---- cutting somebody into limbs ---- */
typedef struct { const Figure *f; const Photo *ph; int from, to; float ox, oy, s; const Part *lid; int nlid; } Run;
static void draw_run(Page *pg, void *u) { Run *r = u; if (r->lid) { for (int i = 0; i < r->nlid; i++) press_part1(pg, &r->lid[i], r->ph, r->ox, r->oy, r->s); return; } for (int i = r->from; i < r->to; i++) press_part1(pg, &r->f->p[i], r->ph, r->ox, r->oy, r->s); }
static void grow(const Part *p, float *b) { float e = p->ew + fabsf(p->offx) * .1f + 3; for (int i = 0; i < p->n; i++) b[0] = MIN(b[0], p->x[i] - e), b[1] = MIN(b[1], p->y[i] - e), b[2] = MAX(b[2], p->x[i] + e), b[3] = MAX(b[3], p->y[i] + e); }
static int inside(const Part *p, float x, float y) { int c = 0; for (int i = 0, j = p->n - 1; i < p->n; j = i++) if ((p->y[i] > y) != (p->y[j] > y) && x < (p->x[j] - p->x[i]) * (y - p->y[i]) / (p->y[j] - p->y[i]) + p->x[i]) c = !c; return c; }
static float area_of(const Part *p) { float a = 0; for (int j = 0; j < p->n; j++) { int k = (j + 1) % p->n; a += p->x[j] * p->y[k] - p->x[k] * p->y[j]; } return fabsf(a) / 2; }

/* whose hand is it in? Things that touch belong together, and go with the nearest hand */
static void carried(const Figure *f, uint8_t *g) {
    float hx[2], hy[2], far[2] = {-1, -1};
    for (int i = 0; i < f->n; i++) { int a = f->p[i].grp - G_ARML; if (a < 0 || a > 1) continue; for (int k = 0; k < f->p[i].n; k++) { float d = hypotf(f->p[i].x[k] - f->px[G_ARML + a], f->p[i].y[k] - f->py[G_ARML + a]); if (d > far[a]) far[a] = d, hx[a] = f->p[i].x[k], hy[a] = f->p[i].y[k]; } }
    if (far[0] < 0 && far[1] < 0) return;
    static float b[MAXPART][4]; int own[MAXPART];
    for (int i = 0; i < f->n; i++) { own[i] = -1; if (f->p[i].grp != G_PROP || f->p[i].z < 45) continue; own[i] = i; b[i][0] = b[i][1] = 1e9; b[i][2] = b[i][3] = -1e9; grow(&f->p[i], b[i]); }
    for (int again = 1; again;) { again = 0; for (int i = 0; i < f->n; i++) for (int j = i + 1; own[i] >= 0 && j < f->n; j++) if (own[j] >= 0 && own[i] != own[j] && b[i][0] < b[j][2] && b[j][0] < b[i][2] && b[i][1] < b[j][3] && b[j][1] < b[i][3]) { int m = MIN(own[i], own[j]); own[i] = own[j] = m; again = 1; } }
    for (int c = 0; c < f->n; c++) { if (own[c] != c) continue; float best = 90; int to = -1;
        for (int i = c; i < f->n; i++) if (own[i] == c) for (int a = 0; a < 2; a++) if (far[a] >= 0) for (int k = 0; k < f->p[i].n; k++) { int m = (k + 1) % f->p[i].n; float x = f->p[i].x[k], y = f->p[i].y[k], u = f->p[i].x[m] - x, v = f->p[i].y[m] - y, t = CL(((hx[a] - x) * u + (hy[a] - y) * v) / (u * u + v * v + 1e-3f), 0, 1), d = inside(&f->p[i], hx[a], hy[a]) ? 0 : hypotf(x + u * t - hx[a], y + v * t - hy[a]); if (d < best) best = d, to = a; }
        if (to >= 0) for (int i = c; i < f->n; i++) if (own[i] == c) g[i] = J_PROPL + to; }
}

void puppet_groups(const Figure *f, uint8_t *g) { for (int i = 0; i < f->n; i++) g[i] = f->p[i].grp; carried(f, g); }
void puppet_free(Puppet *o) { for (int i = 0; i < o->n; i++) free(o->l[i].px); memset(o, 0, sizeof *o); }

int puppet_make(Puppet *o, const Figure *f, const Photo *ph, float s) {
    puppet_free(o); if (f->n < 1) return 0;
    uint8_t g[MAXPART]; puppet_groups(f, g); o->s = s; o->fx = (f->x0 + f->x1) / 2 * s; o->fy = f->y1 * s; o->w = (f->x1 - f->x0) * s; o->h = (f->y1 - f->y0) * s;
    /* joints. Some ways to stand leave one out: then it's guessed from the paper */
    float b[J_N][4], all[J_N] = {0}; for (int i = 0; i < J_N; i++) b[i][0] = b[i][1] = 1e9, b[i][2] = b[i][3] = -1e9;
    for (int i = 0; i < f->n; i++) grow(&f->p[i], b[g[i]]), o->has[g[i]] = 1, all[g[i]] += area_of(&f->p[i]);
    for (int j = 0; j < J_N; j++) { if (!o->has[j]) { o->cx[j] = o->fx; o->cy[j] = o->fy - o->h / 2; continue; }
        float mx = (b[j][0] + b[j][2]) / 2, my = (b[j][1] + b[j][3]) / 2, x = j < G_N ? f->px[j] : 0, y = j < G_N ? f->py[j] : 0; const int leg = j == G_LEGL || j == G_LEGR;
        int off = !isfinite(x + y) || (x == 0 && y == 0) || x < b[j][0] - 60 || x > b[j][2] + 60 || y < b[j][1] - 60 || y > b[j][3] + 60;
        if (off) { x = mx; y = leg ? b[j][1] : j == G_PROP || j == G_FACE ? my : b[j][3]; }
        o->px[j] = x * s; o->py[j] = y * s; o->cx[j] = mx * s; o->cy[j] = my * s; o->hh[j] = (b[j][3] - b[j][1]) / 2 * s; }
    /* several legs, or several heads, share one joint: the further they are from it, the less they may turn */
    for (int j = 0; j < J_N; j++) { float reach = 0; const int leg = j == G_LEGL || j == G_LEGR; o->lim[j] = j == G_HAT ? .9f : .55f; if (!leg && j != G_HEAD) continue;
        for (int i = 0; i < f->n; i++) if (g[i] == j) { const Part *p = &f->p[i]; float e = leg ? 1e9 : -1e9, ex = 0; for (int k = 0; k < p->n; k++) if (leg ? p->y[k] < e : p->y[k] > e) e = p->y[k], ex = p->x[k]; if (leg ? e < o->py[j] / s + 60 : e > o->py[j] / s - 60) reach = MAX(reach, fabsf(ex * s - o->px[j]) / s); }
        o->lim[j] = MIN(leg ? .5f : .42f, 42 / (reach + 1)); }
    if (!o->has[G_HEAD]) { int j = o->has[G_FACE] ? G_FACE : G_BODY; o->px[G_HEAD] = o->cx[G_HEAD] = o->cx[j]; o->py[G_HEAD] = o->cy[G_HEAD] = o->cy[j]; o->lim[G_HEAD] = .1f; }      /* a face right on the body */
    if (!o->has[G_BODY]) { o->px[G_BODY] = o->fx; o->py[G_BODY] = o->fy - o->h * .2f; }
    if (!o->has[G_FACE]) { o->cx[G_FACE] = o->cx[G_HEAD]; o->cy[G_FACE] = o->cy[G_HEAD]; }
    o->onhead = all[G_BODY] < all[G_HEAD] * .45f;
    /* the pile, run by run. Printed where there's room for all of it on one sheet */
    Run r = {f, ph, 0, 0, 20 - f->x0 * s, 20 - f->y0 * s, s, 0, 0};
    for (int i = 0; i < f->n;) { int j = i + 1; if (o->n < MAXLAYER - 2) while (j < f->n && g[j] == g[i]) j++; else j = f->n;
        float q[4] = {1e9, 1e9, -1e9, -1e9}; for (int k = i; k < j; k++) grow(&f->p[k], q);
        Layer *l = &o->l[o->n]; r.from = i; r.to = j;
        if (!scrap_make(l, draw_run, &r, (int)floorf(r.ox + q[0] * s) - 2, (int)floorf(r.oy + q[1] * s) - 2, (int)ceilf(r.ox + q[2] * s) + 3, (int)ceilf(r.oy + q[3] * s) + 3)) { puppet_free(o); return 0; }
        l->x -= r.ox; l->y -= r.oy; l->grp = g[i]; o->n++; i = j; }
    /* eyelids, for the eyes that can be seen */
    static Part lid[48]; int nl = 0; float q[4] = {1e9, 1e9, -1e9, -1e9};
    for (int e = 0; e < f->neye && nl < 46; e++) { float x = f->eye[e].x, y = f->eye[e].y, R = f->eye[e].r; int top = -1, under = -1; if (!f->eye[e].open || !(R > 4 && R < 400)) continue;
        for (int i = 0; i < f->n; i++) if (inside(&f->p[i], x, y)) { top = i; if (g[i] != G_FACE) under = i; }
        if (top < 0 || g[top] != G_FACE) continue;
        int col = under >= 0 ? f->p[under].col : C_PAPER; if (col == C_BLACK) col = C_OCHRE;
        Part *p = &lid[nl++]; memset(p, 0, sizeof *p); p->cut = -1; p->col = col; p->edge = C_BLACK; p->ew = MAX(R * .07f, 2); p->n = 16; for (int i = 0; i < 16; i++) p->x[i] = x + R * 1.16f * cosf(i * .3927f), p->y[i] = y + R * 1.12f * sinf(i * .3927f);
        grow(p, q); p = &lid[nl++]; memset(p, 0, sizeof *p); p->cut = -1; p->col = C_BLACK; p->edge = C_NONE; p->n = 8; float t = MAX(R * .1f, 3.5f); for (int i = 0; i < 4; i++) { float u = (i - 1.5f) / 1.5f; p->x[i] = x + u * R * .86f; p->y[i] = y + R * .3f - u * u * R * .16f; p->x[7 - i] = p->x[i]; p->y[7 - i] = p->y[i] + t; } }
    if (nl) { r.lid = lid; r.nlid = nl; Layer *l = &o->l[o->n]; if (scrap_make(l, draw_run, &r, (int)floorf(r.ox + q[0] * s) - 2, (int)floorf(r.oy + q[1] * s) - 2, (int)ceilf(r.ox + q[2] * s) + 3, (int)ceilf(r.oy + q[3] * s) + 3)) { l->x -= r.ox; l->y -= r.oy; l->grp = G_FACE; l->lid = 1; o->n++; o->lids = nl / 2; } }
    return 1;
}

/* ---- moving them ---- */
void pose_rest(Pose *p, float x, float y) { memset(p, 0, sizeof *p); p->x = x; p->y = y; p->sx = p->sy = 1; for (int i = 0; i < J_N; i++) p->j[i].k = 1; }
static Aff mul(Aff m, Aff n) { return (Aff){m.a * n.a + m.c * n.b, m.b * n.a + m.d * n.b, m.a * n.c + m.c * n.d, m.b * n.c + m.d * n.d, m.a * n.e + m.c * n.f + m.e, m.b * n.e + m.d * n.f + m.f}; }
static Aff about(float x, float y, float a, float k, float dx, float dy) { float c = a ? cosf(a) * k : k, s = a ? sinf(a) * k : 0; return (Aff){c, s, -s, c, x + dx - c * x + s * y, y + dy - s * x - c * y}; }
void puppet_joint(const Puppet *p, const Pose *q, int g, Aff *o) {
    static const int UP[J_N] = {-1, G_BODY, G_HEAD, G_HEAD, G_BODY, G_BODY, -1, -1, G_BODY, G_ARML, G_ARMR};
    float c = q->a ? cosf(q->a) : 1, s = q->a ? sinf(q->a) : 0; Aff root = {c * q->sx, s * q->sx, -s * q->sy, c * q->sy, 0, 0}; root.e = q->x - root.a * p->fx - root.c * p->fy; root.f = q->y - root.b * p->fx - root.d * p->fy;
    Aff m = {1, 0, 0, 1, 0, 0}; if (g == G_FACE) m.e = q->look, m.f = q->looky;
    for (int i = g; i >= 0; i = UP[i]) { const Joint *j = &q->j[i]; m = mul(about(p->px[i], p->py[i], j->a, j->k, j->dx, j->dy), m); }
    *o = mul(root, m);
}
void puppet_point(const Puppet *p, const Pose *q, int g, float *x, float *y) { Aff m; puppet_joint(p, q, g, &m); *x = m.a * p->cx[g] + m.c * p->cy[g] + m.e; *y = m.b * p->cx[g] + m.d * p->cy[g] + m.f; }
void puppet_draw(Page *pg, const Puppet *p, const Pose *q, const Puppet *hats) {
    Aff m[J_N]; for (int i = 0; i < J_N; i++) puppet_joint(p, q, i, &m[i]);
    for (int i = 0; i < p->n; i++) { const Layer *l = &p->l[i]; if ((l->lid && !q->shut) || (hats && l->grp == G_HAT)) continue; scrap_draw(pg, l, &m[l->grp]); }
    if (hats) { Aff h = mul(m[G_HAT], (Aff){1, 0, 0, 1, p->px[G_HAT] - hats->px[G_HAT], p->py[G_HAT] - hats->py[G_HAT]}); for (int i = 0; i < hats->n; i++) if (hats->l[i].grp == G_HAT) scrap_draw(pg, &hats->l[i], &h); }
}
