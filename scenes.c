/* CUT-UP - the pictures around the thinking: the finder, the cutting, kept, let go, and the wall */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "stage.h"
#include "keep.h"
#include "sound.h"
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)
#define BYTES (SW * SH * 3)
static Page table, base, tmp;       /* table: paper, photo, holes. base: with whoever stands there so far. tmp: turned words */
static Page tile_pg;

static void quad(Page *pg, float a, float b, float c, float d, float e, float f, float g, float h, int col) { float x[4] = {a, c, e, g}, y[4] = {b, d, f, h}; press_block(pg, x, y, 4, col); }
static void scrap(Page *pg, const float *x, const float *y, int n, int col, int edge, float ew) { Part p; memset(&p, 0, sizeof p); p.cut = -1; p.n = MIN(n, MAXPT); p.col = col; p.edge = edge; p.ew = ew; memcpy(p.x, x, p.n * sizeof(float)); memcpy(p.y, y, p.n * sizeof(float)); press_part1(pg, &p, 0, 0, 0, 1); }
int scene_start(void) {
    Page *p[3] = {&table, &base, &tmp}; for (int i = 0; i < 3; i++) { *p[i] = (Page){SW, SH, malloc(BYTES)}; if (!p[i]->px) return 0; }
    tile_pg = (Page){TW, TH, malloc(TW * TH * 3)}; return tile_pg.px != 0;
}
/* words at an angle: printed straight on another sheet, then turned. x, y: where they begin */
static void turned_text(Page *pg, const char *t, float x, float y, float size, float a, int col, float grow) {
    float w = press_text(0, 0, t, 0, 0, size, -1, 0); if (w > SW - 20) size *= (SW - 20) / w, w = SW - 20;
    const uint8_t *in = INK[C_PAPER], *bk = INK[C_BLACK]; for (int i = 0; i < SW * SH; i++) memcpy(tmp.px + i * 3, bk, 3);
    press_text(&tmp, 0, t, 8, 500, size, C_PAPER, 0); float c = cosf(a) / grow, s = sinf(a) / grow, r = hypotf(w, size) * grow + 8;
    for (int Y = MAX(0, (int)(y - r)); Y < MIN(pg->h, (int)(y + r)); Y++) for (int X = MAX(0, (int)(x - r)); X < MIN(pg->w, (int)(x + r)); X++) {
        float dx = X - x, dy = Y - y, u = 8 + dx * c + dy * s, v = 500 - dx * s + dy * c; int iu = (int)floorf(u), iv = (int)floorf(v); if (iu < 0 || iv < 0 || iu >= SW - 1 || iv >= SH - 1) continue; u -= iu; v -= iv;
        const uint8_t *q = tmp.px + ((size_t)iv * SW + iu) * 3; float k = ((1 - v) * ((1 - u) * q[0] + u * q[3]) + v * ((1 - u) * q[SW * 3] + u * q[SW * 3 + 3]) - bk[0]) / (float)(in[0] - bk[0]); if (k <= .01f) continue; k = MIN(k, 1);
        uint8_t *o = pg->px + ((size_t)Y * pg->w + X) * 3; for (int z = 0; z < 3; z++) o[z] += (INK[col][z] - o[z]) * k; }
}
void banner(Page *pg, const char *t) { float w = press_text(0, 0, t, 0, 0, 64, -1, 0), x = SW / 2.f, h = w / 2 + 44; const float X[4] = {x - h, x + h, x + h - 9, x - h + 5}, Y[4] = {330, 322, 436, 430}; scrap(pg, X, Y, 4, C_BLACK, C_PAPER, 6); press_text(pg, 0, t, x, 402, 64, C_PAPER, 1); }

/* ---- cutting ---- the chosen one's own pieces, out of the photo and onto the pile */
typedef struct { int cut, again, n, part[MAXPART]; } Beat;
#define MAXBEAT 64
static Beat beat[MAXBEAT]; static int nbeat;
static void plan_beats(const Figure *f) {
    static const int ORDER[G_N] = {G_BODY, G_LEGL, G_LEGR, G_HEAD, G_HAT, G_ARML, G_ARMR, G_PROP, G_FACE}; int seen[MAXCUT] = {0}, taken[MAXPART] = {0}; nbeat = 0;
    for (int o = 0; o < G_N; o++) for (int pass = 0; pass < 2; pass++) for (int i = 0; i < f->n && nbeat < MAXBEAT; i++) {
        const Part *p = &f->p[i]; if (taken[i] || p->grp != ORDER[o] || (p->cut >= 0 && p->cut < f->ncut) != (pass == 0)) continue;
        Beat *b = &beat[nbeat++]; b->n = 0; b->cut = pass ? -1 : p->cut; b->again = pass ? 0 : seen[p->cut]++; int most = pass && ORDER[o] == G_FACE ? 5 : MAXPART;
        for (int j = i; j < f->n && b->n < most; j++) if (!taken[j] && f->p[j].grp == ORDER[o] && (pass ? f->p[j].cut < 0 || f->p[j].cut >= f->ncut : f->p[j].cut == p->cut)) b->part[b->n++] = j, taken[j] = 1; }
}
static float ease(float t) { t = 1 - t; return 1 - t * t * t; }
/* one scrap on its way: t 0 lies in the photo, t 1 lies where it belongs. Mirrored ones turn over in the air */
static void flying(Page *pg, const Photo *ph, const Part *p, float ox, float oy, float s, float t) {
    static Part q; q = *p; float e = ease(CL(t, 0, 1)), ax, ay, bx, by, cx, cy, X = 0, Y = 0; for (int i = 0; i < p->n; i++) X += p->x[i] / p->n, Y += p->y[i] / p->n;
    show_spot(ph, 0, 0, &ax, &ay); show_spot(ph, 1, 0, &bx, &by); show_spot(ph, 0, 1, &cx, &cy); const float *m = p->m; float ux = bx - ax, uy = by - ay, vx = cx - ax, vy = cy - ay;
    float a = ux * m[0] + vx * m[1], b = uy * m[0] + vy * m[1], c = ux * m[2] + vx * m[3], d = uy * m[2] + vy * m[3], an = atan2f(b, a), k = hypotf(a, b), sq = cosf(an) * c + sinf(an) * d, r = -sinf(an) * c + cosf(an) * d;
    float lift = 1 + .18f * sinf(3.14159f * e), th = an * (1 - e); k = (k + (s - k) * e) * lift; sq *= (1 - e) * lift; r = (r + (s - r) * e) * lift; if (fabsf(r) < .1f * s) r = r < 0 ? -.1f * s : .1f * s;
    if (k < .02f * s) k = .02f * s;
    float C = cosf(th), S = sinf(th), A0 = C * k, A1 = S * k, A2 = C * sq - S * r, A3 = S * sq + C * r, px, py; show_spot(ph, m[0] * X + m[2] * Y + m[4], m[1] * X + m[3] * Y + m[5], &px, &py);
    px = CL(px, -100, 700); py = CL(py, -100, 800); px += (ox + X * s - px) * e; py += (oy + Y * s - py) * e; py -= 90 * sinf(3.14159f * e);
    for (int i = 0; i < p->n; i++) { float x = p->x[i] - X, y = p->y[i] - Y; q.x[i] = px + A0 * x + A2 * y; q.y[i] = py + A1 * x + A3 * y; }
    float det = A0 * A3 - A1 * A2, i0 = A3 / det, i1 = -A1 / det, i2 = -A2 / det, i3 = A0 / det;
    q.m[0] = m[0] * i0 + m[2] * i1; q.m[2] = m[0] * i2 + m[2] * i3; q.m[1] = m[1] * i0 + m[3] * i1; q.m[3] = m[1] * i2 + m[3] * i3; float fx = X - i0 * px - i2 * py, fy = Y - i1 * px - i3 * py; q.m[4] = m[0] * fx + m[2] * fy + m[4]; q.m[5] = m[1] * fx + m[3] * fy + m[5];
    q.ew *= s * lift; q.offx *= s; q.offy *= s; press_part1(pg, &q, ph, 0, 0, 1);
}
static void standing(Page *pg, const Photo *ph, const Figure *f, const uint8_t *on, float ox, float oy, float s) { for (int i = 0; i < f->n; i++) if (on[i]) press_part1(pg, &f->p[i], ph, ox, oy, s); }
static void counter(Page *pg, int k, int n, int ink, int num) { char s[24]; float x = 36 + press_text(pg, 0, "CUT ", 36, 736, 104, ink, 0); snprintf(s, sizeof s, "%d", k); x += press_text(pg, 0, s, x, 736, 104, num, 0); snprintf(s, sizeof s, " OF %d", n); press_text(pg, 0, s, x, 736, 104, ink, 0); }

int scene_cut(Page *pg, const Photo *ph, const Figure *f) {
    plan_beats(f); int total = 0, nth = 0, tick = 0, note = 0; for (int i = 0; i < nbeat; i++) total += beat[i].cut >= 0 && !beat[i].again;
    int left = f->bg == C_OCHRE ? C_RED : C_OCHRE, ink = left == C_RED ? C_PAPER : C_BLACK, num = left == C_RED ? C_BLACK : C_RED, line = left == C_RED ? C_OCHRE : C_RED; uint8_t on[MAXPART] = {0};
    float s = MIN(MIN(370 / (f->x1 - f->x0), 620 / (f->y1 - f->y0)), 1.1f), ox = 802 - (f->x0 + f->x1) / 2 * s, oy = 700 - f->y1 * s;      /* exactly where they stood in the audition */
    memcpy(table.px, clean.px, BYTES); show_table(&table, left, f->bg); show_photo(&table, ph);
    #define BASE(dy) do { memcpy(base.px, table.px, BYTES); standing(&base, ph, f, on, ox, oy + (dy), s); if (total) counter(&base, MAX(nth, 1), total, ink, num); } while (0)
    #define SHOW(n) do { if (put(pg, n)) return 1; } while (0)
    BASE(0); memcpy(pg->px, base.px, BYTES); ev(S_WHOOSH, 0); SHOW(5);
    for (int i = 0; i < nbeat && !hurried(); i++) {
        const Beat *b = &beat[i];
        if (b->cut >= 0) {
            const Piece *c = &f->cut[b->cut]; float X[MAXPT + 1], Y[MAXPT + 1], len = 0; int n = CL(c->n, 0, MAXPT); if (n < 3) goto land; for (int j = 0; j <= n; j++) { show_spot(ph, c->x[j % n], c->y[j % n], &X[j], &Y[j]); if (j) len += hypotf(X[j] - X[j - 1], Y[j] - Y[j - 1]); }
            if (!b->again) {        /* the scissors walk all the way round */
                nth++; BASE(0); int steps = MAX(6, 15 - nth);
                for (int k = 1; k <= steps && !hurried(); k++) {
                    memcpy(pg->px, base.px, BYTES); show_dashes(pg, ph, c, tick++, 3.6f, line); float go = len * k / steps, tx = X[0], ty = Y[0], a = 0;
                    for (int lay = 0; lay < 2; lay++) { float at = 0; for (int j = 0; j < n; j++) { float l = hypotf(X[j + 1] - X[j], Y[j + 1] - Y[j]); if (at >= go) break; if (l > .01f) { float e = MIN(1, (go - at) / l); tx = X[j] + (X[j + 1] - X[j]) * e; ty = Y[j] + (Y[j + 1] - Y[j]) * e; a = atan2f(Y[j + 1] - Y[j], X[j + 1] - X[j]) + 1.5708f; show_seg(pg, X[j], Y[j], tx, ty, lay ? 2.2f : 6, lay ? C_BLACK : C_PAPER); } at += l; } }
                    show_scissors(pg, tx, ty, a, k & 1 ? .30f : .08f); if (k & 1) ev(S_SNIP, k); SHOW(1); }
                scrap(&table, X, Y, n, f->p[b->part[0]].grp == G_HEAD ? line : C_BLACK, C_NONE, 0); }
            int air = nth < 5 && !b->again ? 7 : 4; ev(S_WHOOSH, i); BASE(0);
            for (int k = 0; k < air && !hurried(); k++) { memcpy(pg->px, base.px, BYTES); for (int j = 0; j < b->n; j++) flying(pg, ph, &f->p[b->part[j]], ox, oy, s, (float)k / air); SHOW(1); }
        } else if (!hurried()) {    /* coloured paper comes from off the page */
            memcpy(pg->px, base.px, BYTES); for (int j = 0; j < b->n; j++) press_part1(pg, &f->p[b->part[j]], ph, ox + (i & 1 ? 26 : -26), oy - 58, s); SHOW(1); }
    land:
        for (int j = 0; j < b->n; j++) on[b->part[j]] = 1;
        if (b->cut >= 0) ev(S_LAND, note++); else ev(f->p[b->part[0]].grp == G_FACE ? S_POP : S_TICK, i);
        if (b->cut >= 0) { BASE(6); memcpy(pg->px, base.px, BYTES); SHOW(1); }
        BASE(0); memcpy(pg->px, base.px, BYTES); SHOW(b->cut >= 0 ? 3 : 2);
    }
    if (!hurried()) { memset(on, 1, sizeof on); BASE(0); memcpy(pg->px, base.px, BYTES); ev(S_BLINK, 0); SHOW(14); }
    return 0;
}

/* ---- meeting them again, keeping them, letting them go ---- */
static void poster_inks(const Figure *f, int *right, int *hi, int *lo) { int r = f->bg == C_PAPER || f->bg == C_BLACK ? C_RED : f->bg; *right = r; *hi = r == C_ICE || r == C_OCHRE ? C_BLACK : C_PAPER; *lo = r == C_BLUE ? C_ICE : *hi == C_BLACK ? (r == C_ICE ? C_RED : C_PAPER) : C_BLACK; }   /* the same as in show_meet */
void scene_view(Page *pg, const Photo *ph, const Figure *f, int sure) { int r, hi, lo; poster_inks(f, &r, &hi, &lo); show_meet(pg, ph, f, 5, 0); quad(pg, 594, 654, 986, 654, 986, 658, 594, 658, lo); if (sure) { press_text(pg, 0, "B  STAY", 594, 712, 44, hi, 0); press_text(pg, 0, "X  REALLY?", 790, 712, 44, lo, 0); return; } { static const char *T[4] = {"A  PLAY", "Y  CUT OUT", "B  BACK", "X  LET GO"}; for (int i = 0; i < 4; i++) press_text(pg, 0, T[i], i & 1 ? 780 : 594, i < 2 ? 702 : 746, 36, i == 3 ? lo : hi, 0); } }
int scene_kept(Page *pg, int full) {
    float a = -.2f, c = cosf(a), s = sinf(a), w = full ? 236 : 226, h = 100, cx = 286, cy = 470; memcpy(base.px, pg->px, BYTES);
    for (int k = 0; k < 3; k++) { float z = 1 + .35f * (2 - k); float X[4], Y[4]; static const float U[4] = {-1, 1, .985f, -.99f}, V[4] = {-1, -.96f, 1, .97f}; memcpy(pg->px, base.px, BYTES); for (int i = 0; i < 4; i++) { float u = U[i] * w * z, v = V[i] * h * z; X[i] = cx + u * c - v * s; Y[i] = cy + u * s + v * c; } scrap(pg, X, Y, 4, full ? C_RED : C_BLACK, C_PAPER, 7);
        const char *t = full ? "CARD FULL?" : "KEPT."; float sz = show_shrink(0, t, 190, 2 * w - 60) , tw = press_text(0, 0, t, 0, 0, sz, -1, 0), u = -tw / 2 * z, v = sz * .43f * z; turned_text(pg, t, cx + u * c - v * s, cy + u * s + v * c, sz, a, C_PAPER, z); if (k == 2) ev(S_STAMP, 0); if (put(pg, k == 2 ? (full ? 30 : 20) : 1)) return 1; }
    if (full) { memcpy(pg->px, base.px, BYTES); put(pg, 1); } return 0;
}
int scene_gone(Page *pg, const Photo *ph, const Figure *f, uint32_t seed) {
    static const char *BYE[] = {"SO LONG.", "NO HARD FEELINGS.", "MIND THE STEP.", "TAKE THE SCRAPS.", "WE WERE NEVER HERE.", "GOODBYE, THEN.", "THE DOOR IS PAPER TOO.", "BACK TO PIECES."};
    Rng r; rng_seed(&r, seed); const char *t = BYE[rng_i(&r, 8)]; int right, hi, lo; poster_inks(f, &right, &hi, &lo); memcpy(base.px, clean.px, BYTES); show_table(&base, C_PAPER, C_PAPER); quad(&base, 505, -9, 1033, -9, 1033, 777, 555, 777, right);
    char w[4][24]; int n = 0; const char *q = t; while (*q && n < 4) { int k = 0; while (*q && *q != ' ' && k < 23) w[n][k++] = *q++; w[n++][k] = 0; while (*q == ' ') q++; if (n == 3 && *q) { snprintf(w[3], 24, "%s", q); n = 4; break; } } float y = 60; for (int i = 0; i < n; i++) { float z = show_shrink(0, w[i], 160, 396); y += z * .98f; press_text(&base, 0, w[i], 592, y, z, i & 1 ? lo : hi, 0); }
    float s = MIN(MIN(460 / (f->x1 - f->x0), 690 / (f->y1 - f->y0)), 1.1f), ox = 276 - (f->x0 + f->x1) / 2 * s, oy = 736 - f->y1 * s; static float vx[MAXPART], vy[MAXPART], vr[MAXPART]; for (int i = 0; i < f->n; i++) vx[i] = rng_f(&r, -13, 13), vy[i] = rng_f(&r, -26, -4), vr[i] = rng_f(&r, -.13f, .13f);
    for (int k = 0; k < 15; k++) {      /* they come apart at every seam */
        memcpy(pg->px, base.px, BYTES); int left = 0; for (int i = 0; i < f->n; i++) { float t2 = MAX(0, k - 2), dx = vx[i] * t2, dy = vy[i] * t2 + 5.2f * t2 * t2, a = vr[i] * t2, c = cosf(a), z = sinf(a), X = 0, Y = 0; if (dy > 900) continue; left++; static Part p; p = f->p[i]; for (int j = 0; j < p.n; j++) X += p.x[j] / p.n, Y += p.y[j] / p.n; for (int j = 0; j < p.n; j++) { float u = p.x[j] - X, v = p.y[j] - Y; p.x[j] = X + u * c - v * z; p.y[j] = Y + u * z + v * c; }
            const float *m = f->p[i].m; p.m[0] = m[0] * c - m[2] * z; p.m[2] = m[0] * z + m[2] * c; p.m[1] = m[1] * c - m[3] * z; p.m[3] = m[1] * z + m[3] * c; p.m[4] = m[4] + (m[0] - p.m[0]) * X + (m[2] - p.m[2]) * Y; p.m[5] = m[5] + (m[1] - p.m[1]) * X + (m[3] - p.m[3]) * Y; press_part1(pg, &p, ph, ox + dx, oy + dy, s); }
        if (k == 2) ev(S_SNIP, 0), ev(S_WHOOSH, 0);
        if (k == 12) ev(S_THUD, 2);
        if (put(pg, k ? 1 : 3)) return 1;
        if (!left && k > 12) break; }
    memcpy(pg->px, base.px, BYTES); return put(pg, 14);
}

/* ---- the finder ---- */
static const float QX[4] = {210, 982, 992, 218}, QY[4] = {42, 31, 603, 618};
static uint8_t *hole;       /* where the live picture shows, 0..255 */
void finder_still(Page *pg, int live, int number, int kept, uint32_t seed, const char *big, const char *small) {
    static const char *DRY[] = {"NOTHING TO SEE.", "NOTHING TO SEE.", "LOOKS HARMLESS.", "AN ORDINARY THING.", "NOBODY HERE YET.", "PERFECTLY STILL.", "PROBABLY NOBODY.", "SEEMS FINE.", "HOLD IT THERE.", "THIS WILL DO."};
    memcpy(pg->px, clean.px, BYTES); quad(pg, -9, -9, 1033, -9, 1033, 777, -9, 777, C_BLACK); quad(pg, 938, 380, 1033, 366, 1033, 678, 886, 662, C_OCHRE); for (int i = 0; i < 24; i++) show_seg(pg, 872, 402 + i * 13.f, 1040, 330 + i * 13.f, 5, C_BLACK);
    quad(pg, -9, -9, 187, -9, 172, 777, -9, 777, C_RED); quad(pg, 163, 650, 1033, 631, 1033, 777, 158, 777, C_PAPER);
    turned_text(pg, "CUT-UP", 154, 744, 164, -1.5708f, C_PAPER, 1);
    scrap(pg, QX, QY, 4, C_BLACK, C_PAPER, 7);
    if (!live) { press_text(pg, 0, big, 602, 340, show_shrink(0, big, 128, 660), C_PAPER, 1); press_text(pg, 1, small, 602, 396, show_shrink(1, small, 32, 660), C_OCHRE, 1); }
    char s[40]; Rng r; rng_seed(&r, seed); const char *dry = live ? DRY[rng_i(&r, 10)] : "NOTHING AT ALL."; press_text(pg, 0, dry, 215, 728, show_shrink(0, dry, 62, 385), C_BLACK, 0);
    snprintf(s, sizeof s, "No. %04d", number); press_text(pg, 1, s, 950, 692, 26, C_BLACK, 2); if (live) press_text(pg, 1, "A  TAKE IT", 950, 728, 26, C_RED, 2);
    if (kept) snprintf(s, sizeof s, "%d kept", kept); else snprintf(s, sizeof s, "Nobody kept yet"); press_text(pg, 1, s, 798, 692, 26, C_BLACK, 2); press_text(pg, 1, "Y  THE WALL", 798, 728, 26, C_RED, 2);
}
void finder_hold(Page *pg) { const float X[4] = {196, 612, 612, 194}, Y[4] = {664, 656, 748, 748}; scrap(pg, X, Y, 4, C_PAPER, C_NONE, 0); press_text(pg, 0, "HOLD STILL.", 215, 728, 62, C_RED, 0); }
void finder_live(Page *pg, const uint8_t *rgba, int w, int h) {
    if (!hole) { hole = malloc(SW * SH); if (!hole) return; press_cover(hole, SW, SH, QX, QY, 4); }
    const float k = w / 778.f, a = -.0142f; const int c = (int)(cosf(a) * k * 65536), s = (int)(sinf(a) * k * 65536); (void)h;
    for (int Y = 30; Y < 620; Y++) { uint8_t *o = pg->px + ((size_t)Y * SW + 208) * 3; const uint8_t *m = hole + Y * SW + 208; int64_t u0 = ((int64_t)w << 15) + (int64_t)(208 - 600.5f) * c + (int64_t)(Y - 323.5f) * s, v0 = ((int64_t)h << 15) - (int64_t)(208 - 600.5f) * s + (int64_t)(Y - 323.5f) * c; int u = (int)u0, v = (int)v0;
        for (int X = 208; X < 994; X++, o += 3, m++, u += c, v -= s) { if (!*m) continue; int iu = u >> 16, iv = v >> 16; iu = CL(iu, 0, w - 2); iv = CL(iv, 0, h - 2); int fu = (u >> 12) & 15, fv = (v >> 12) & 15; const uint8_t *q = rgba + ((size_t)iv * w + iu) * 4, *z = q + w * 4; int k0 = (16 - fu) * (16 - fv), k1 = fu * (16 - fv), k2 = (16 - fu) * fv, k3 = fu * fv;
            for (int i = 0; i < 3; i++) { int p = (q[i] * k0 + q[i + 4] * k1 + z[i] * k2 + z[i + 4] * k3) >> 8; o[i] = *m == 255 ? p : o[i] + (p - o[i]) * *m / 255; } } }
}

/* ---- the wall ---- */
void scene_tile(uint8_t *out, const Photo *ph, const Figure *f) {       /* the same layout as tools/sheet.c */
    Page *t = &tile_pg; const int W = TW, H = TH; for (int y = 0; y < H; y++) memcpy(t->px + y * W * 3, clean.px + y * SW * 3, W * 3);
    quad(t, -9, -9, W + 9, -9, W + 9, H + 9, -9, H + 9, f->bg); float foot = H * .165f, s = MIN(MIN((H - foot - H * .055f) / (f->y1 - f->y0), W * .9f / (f->x1 - f->x0)), H / 780.f); press_figure(t, f, ph, W / 2.f - (f->x0 + f->x1) / 2 * s, H - foot - f->y1 * s - (H - foot - H * .055f - (f->y1 - f->y0) * s) * .4f, s);
    press_text(t, 0, f->name, 17, H - 18, show_shrink(0, f->name, 34, W - 34), f->bg == C_BLACK || f->bg == C_RED || f->bg == C_BLUE ? C_PAPER : C_BLACK, 0); memcpy(out, t->px, W * H * 3);
}
void wall_strip(Page *pg, int sel, int count, int back) { quad(pg, -9, 703, 1033, 703, 1033, 777, -9, 777, C_PAPER); press_text(pg, 0, "THE WALL.", 18, 755, 50, C_BLACK, 0); char s[40]; if (count) { snprintf(s, sizeof s, "%d of %d", sel + 1, count); press_text(pg, 1, s, 230, 754, 28, C_BLACK, 0); } float x = 1000; const char *t[] = {count ? "A  POSTER" : "", count ? "Y  PLAY" : "", back ? "X  BRING BACK" : "", "B  CAMERA"}; for (int i = 0; i < 4; i++) if (*t[i]) x -= press_text(pg, 1, t[i], x, 754, 28, C_RED, 2) + 30; }
void wall_mark(Page *pg, int slot, int tick) {
    float x0 = slot % 3 * TW + 6, y0 = slot / 3 * TH + 6, x1 = x0 + TW - 12, y1 = y0 + TH - 12, X[5] = {x0, x1, x1, x0, x0}, Y[5] = {y0, y0, y1, y1, y0}, at = -(float)(tick * 4 % 32);
    for (int i = 0; i < 4; i++) { show_seg(pg, X[i] - (i == 0 ? 5 : i == 2 ? -5 : 0), Y[i] - (i == 1 ? 5 : i == 3 ? -5 : 0), X[i + 1] + (i == 0 ? 5 : i == 2 ? -5 : 0), Y[i + 1] + (i == 1 ? 5 : i == 3 ? -5 : 0), 10, C_BLACK); }
    for (int i = 0; i < 4; i++) { float l = i & 1 ? y1 - y0 : x1 - x0; for (float a = at; a < l; a += 32) { float s = MAX(a, 0) / l, e = MIN(a + 19, l) / l; if (e > s) show_seg(pg, X[i] + (X[i + 1] - X[i]) * s, Y[i] + (Y[i + 1] - Y[i]) * s, X[i] + (X[i + 1] - X[i]) * e, Y[i] + (Y[i + 1] - Y[i]) * e, 6, C_PAPER); } at = -(float)(tick * 4 % 32); }
}
void wall_empty(Page *pg) { memcpy(pg->px, clean.px, BYTES); quad(pg, -9, -9, 1033, -9, 1033, 712, -9, 712, C_ICE); quad(pg, -9, -9, 690, -9, 610, 712, -9, 712, C_OCHRE); press_text(pg, 0, "NOBODY", 56, 330, 250, C_BLACK, 0); press_text(pg, 0, "YET.", 56, 560, 250, C_PAPER, 0); press_text(pg, 1, "Take a photo and keep somebody.", 60, 620, 32, C_BLACK, 0); }
