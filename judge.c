/* CUT-UP - the auditions. Many are built, one is kept. The judge doesn't care about beauty, only whether somebody is there:
 * do they hold together, can you find the face, is there any photo in them, have we met before? Also the norns' small picture. */
#include "cut.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)
static const char *YES[] = {"MAYBE.", "INTERESTING.", "WAIT OVER THERE.", "GOOD POSTURE.", "LEAVE A NUMBER.", "NICE SHOES.", "WE'LL CALL YOU.", "ALMOST.", "NOT TODAY.", "CLOSER.", "HM.", "TOO CHEERFUL.", "WHO SENT YOU?", "TRY AGAIN IN MARCH.", "LOVELY. NO.", "KEEP THE HAT.", "IS IT CONTAGIOUS?", "MY MOTHER WOULD LIKE YOU.", "THANK YOU. NEXT.", "SO CLOSE.", "TELL ME MORE. NO, DON'T."};
static const char *VERDICT[V_N][5] = {{"MAYBE.", "INTERESTING.", "WAIT OVER THERE.", "GOOD POSTURE.", "LEAVE A NUMBER."}, {"FELL APART.", "PULL YOURSELF TOGETHER.", "LOST SOMETHING.", "IN TWO MINDS.", "NOT ALL THERE."}, {"NO FACE TO SPEAK OF.", "WHO SAID THAT?", "TURN AROUND, PLEASE.", "FORGOT THE FACE.", "NOBODY HOME."},
    {"EAT SOMETHING.", "TOO THIN.", "BARELY HERE.", "IS THAT ALL?", "A STICK."}, {"A LUMP.", "THAT IS A CUSHION.", "SIT DOWN. OH.", "NO EDGES.", "FURNITURE."}, {"WRONG PHOTO.", "NEVER SEEN THE PLACE.", "ALL PAPER.", "NO RESEMBLANCE.", "AN IMPOSTOR."},
    {"BLENDS IN.", "WHERE DID THEY GO?", "WALLPAPER.", "HIDING.", "SAME AS THE WALL."}, {"ONE AT A TIME.", "TOO MUCH.", "A CROWD.", "TAKE SOMETHING OFF.", "BUSY."}, {"SEEN IT.", "WE HAVE ONE.", "HAVEN'T WE MET?", "AGAIN?", "SAME COAT."}};
const char *verdict_words(int why, int i) { return why == V_YES ? YES[(unsigned)(i * 8) % (sizeof YES / sizeof *YES)] : VERDICT[why][(unsigned)i % 5]; }
enum { D = 96 };
static float unit(float a, float b, float x) { return CL((x - a) / (b - a), 0, 1); }
static int lumps(const int16_t *id, int pets, int *big) { static uint8_t seen[D * D]; static int st[D * D]; int all = 0; *big = 0; memset(seen, 0, sizeof seen); for (int i = 0; i < D * D; i++) { if (id[i] < 0 || seen[i] || (id[i] & 0x4000 && !pets)) continue; int sp = 0, n = 0; st[sp++] = i; seen[i] = 1; while (sp) { int q = st[--sp], x = q % D, y = q / D; n++; for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) { int X = x + k, Y = y + j, z = Y * D + X; if (X < 0 || Y < 0 || X >= D || Y >= D || seen[z] || id[z] < 0) continue; seen[z] = 1; st[sp++] = z; } } all += n; *big = MAX(*big, n); } return all; }

float sig_alike(const Sig *a, const Sig *b) { int i = 0, u = 0; for (int k = 0; k < 4; k++) i += __builtin_popcountll(a->mask[k] & b->mask[k]), u += __builtin_popcountll(a->mask[k] | b->mask[k]); return .62f * (u ? (float)i / u : 1) + .18f * (a->plan == b->plan) + .08f * (a->bg == b->bg) + .06f * (a->hue[0] == b->hue[0]) + .06f * (a->hue[1] == b->hue[1]); }

Verdict judge(const Figure *f, const Photo *ph, const Sig *known, int nk) {
    (void)ph; Verdict v; memset(&v, 0, sizeof v); static int16_t id[D * D]; for (int i = 0; i < D * D; i++) id[i] = -1; static uint8_t m[D * D]; float w = f->x1 - f->x0, h = f->y1 - f->y0, s = (D - 4) / MAX(w, h), ox = D / 2.f - (f->x0 + f->x1) / 2 * s, oy = D / 2.f - (f->y0 + f->y1) / 2 * s; static int drawn[MAXPART], seen[MAXPART]; memset(drawn, 0, sizeof drawn); memset(seen, 0, sizeof seen);
    for (int i = 0; i < f->n; i++) { const Part *p = &f->p[i]; float x[MAXPT], y[MAXPT]; for (int j = 0; j < p->n; j++) x[j] = ox + p->x[j] * s, y[j] = oy + p->y[j] * s; press_cover(m, D, D, x, y, p->n); press_rim(m, D, D, x, y, p->n, .45f); int pet = p->grp == G_PROP || p->z >= 78; for (int j = 0; j < D * D; j++) if (m[j] > 110) id[j] = i | (pet ? 0x4000 : 0), drawn[i]++; }
    int tot = 0, photo = 0, gone = 0, face = 0, facev = 0, frag = 0, hue[C_N] = {0}; for (int j = 0; j < D * D; j++) if (id[j] >= 0) seen[id[j] & 0xfff]++, tot++;
    for (int i = 0; i < f->n; i++) { const Part *p = &f->p[i]; if (p->cut >= 0) photo += seen[i]; else if (p->col == f->bg && p->grp != G_FACE) gone += seen[i]; if (p->grp == G_FACE) face += drawn[i], facev += seen[i]; if (seen[i] && seen[i] < 7 && p->grp != G_FACE) frag++; if (seen[i] && p->col != C_BLACK) hue[p->col] += seen[i]; }
    int big, all = lumps(id, 0, &big); float whole = all ? (float)big / all : 0, fill = tot / (w * s * h * s + 1), asp = w / h; int run = 0, edges = 0; for (int y = 0; y < D; y++) for (int x = 1; x < D; x++) edges += (id[y * D + x] < 0) != (id[y * D + x - 1] < 0); (void)run;
    float q[V_N]; for (int i = 0; i < V_N; i++) q[i] = 1;
    q[V_APART] = unit(.80f, .95f, whole); q[V_FACELESS] = f->plan == 17 || face ? unit(.0015f, .012f, (float)facev / tot) * unit(.12f, .34f, facev / (face + 1.f)) : 0; if (!f->eyes) q[V_FACELESS] *= .62f;
    q[V_THIN] = unit(.07f, .17f, fill) * unit(.16f, .30f, asp) * unit(4.2f, 2.9f, asp); q[V_LUMP] = unit(.93f, .80f, fill) * unit(100, 190, edges * 96.f / (h * s)); q[V_NOPHOTO] = unit(.05f, .2f, (float)photo / tot); q[V_INVISIBLE] = unit(.42f, .18f, (float)gone / tot); q[V_CROWDED] = unit(26, 13, frag) * unit(112, 84, f->n);
    int a = 0, b = 1; for (int i = 0; i < C_N; i++) if (hue[i] > hue[a]) a = i; if (a == b) b = 0; for (int i = 0; i < C_N; i++) if (i != a && hue[i] > hue[b]) b = i; v.sig.plan = f->plan; v.sig.bg = f->bg; v.sig.hue[0] = a; v.sig.hue[1] = b; for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { int n = 0; for (int j = 0; j < 6; j++) for (int i = 0; i < 6; i++) n += id[(y * 6 + j) * D + x * 6 + i] >= 0; if (n >= 14) v.sig.mask[y / 4] |= 1ull << ((y % 4) * 16 + x); }
    float al = 0; for (int i = 0; i < nk; i++) al = MAX(al, sig_alike(&v.sig, &known[i])); q[V_SEEN] = unit(.84f, .66f, al);
    v.score = 1; float lo = 2; for (int i = 1; i < V_N; i++) { v.score *= q[i]; if (q[i] < lo) lo = q[i], v.why = i; } if (v.score > .55f) v.why = V_YES; v.photo = tot ? (float)photo / tot : 0; return v;
}
/* everyone good enough is equally good; then chance decides, not taste */
void cast_one(Casting *c, int i, const Photo *ph, const Pieces *ps, uint32_t seed, const Sig *known, int nk) {
    if (!i) c->vbest.score = -1, c->nbest = -1; figure_make(&c->now, ph, ps, seed * 64u + i); c->vnow = judge(&c->now, ph, known, nk); Rng r; rng_seed(&r, ((uint64_t)seed << 20) + i * 7 + 1); float s = MIN(c->vnow.score, .8f) + .12f * unit(.2f, .55f, c->vnow.photo) + rng_f(&r, 0, .22f) * (c->vnow.score > .5f); if (s > c->vbest.score) { c->best = c->now; c->vbest = c->vnow; c->vbest.score = s; c->nbest = i; }
}

static void dot(Small *o, int x, int y, int v) { if (x >= 0 && y >= 0 && x < 64 && y < 64 && o->v[y * 64 + x] != 255) o->v[y * 64 + x] = v; }
#define PUT(X, Y, V) dot(o, X, Y, V)

/* ---- for the norns ---- every ink has its grey; edges get a dark line; eyes are put in by hand */
void small_figure(Small *o, const Figure *f, const Photo *ph, int H) {
    enum { Q = 6, N = 64 * Q }; static uint8_t m[N * N], lv[N * N], al[N * N], gr[N * N]; static const uint8_t GREY[C_N] = {250, 10, 120, 176, 208, 84}; memset(al, 0, sizeof al); memset(o->v, 255, sizeof o->v); memset(o->grp, 255, sizeof o->grp); float fw = f->x1 - f->x0, fh = f->y1 - f->y0, s = MIN(H / fh, 63 / fw) * Q, ox = 32 * Q - (f->x0 + f->x1) / 2 * s, oy = 63 * Q - f->y1 * s;
    for (int i = 0; i < f->n; i++) { const Part *p = &f->p[i]; float x[MAXPT], y[MAXPT], x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; for (int j = 0; j < p->n; j++) { x[j] = ox + p->x[j] * s; y[j] = oy + p->y[j] * s; x0 = MIN(x0, x[j]); x1 = MAX(x1, x[j]); y0 = MIN(y0, y[j]); y1 = MAX(y1, y[j]); }
        int X0 = CL((int)x0 - 4, 0, N - 1), Y0 = CL((int)y0 - 4, 0, N - 1), X1 = CL((int)x1 + 5, 0, N), Y1 = CL((int)y1 + 5, 0, N), w = X1 - X0, h = Y1 - Y0; if (w <= 0 || h <= 0) continue; for (int j = 0; j < p->n; j++) x[j] -= X0, y[j] -= Y0; int dark = p->col == C_BLACK && p->cut < 0; press_cover(m, w, h, x, y, p->n);
        float is = 1 / s, rg = 1 / (p->hi - p->lo + 1e-3f); const uint8_t *g = ph->g[3]; int gw = ph->mw[3], gh = ph->mh[3]; if (p->cut >= 0 || p->z < 55) { static uint8_t e[N * N]; memcpy(e, m, w * h); press_rim(e, w, h, x, y, p->n, dark ? 1.6f : 2.6f); for (int Y = 0; Y < h; Y++) for (int X = 0; X < w; X++) if (e[Y * w + X] > 127) { int z = (Y + Y0) * N + X + X0; if (al[z] || !dark) lv[z] = dark ? 190 : 6; else lv[z] = 10; al[z] = 1; gr[z] = p->grp; } }
        for (int Y = 0; Y < h; Y++) for (int X = 0; X < w; X++) if (m[Y * w + X] > 127) { int z = (Y + Y0) * N + X + X0, l = GREY[p->col]; if (p->cut >= 0) { float fx = (X + X0 + .5f - ox) * is, fy = (Y + Y0 + .5f - oy) * is, u = CL((p->m[0] * fx + p->m[2] * fy + p->m[4]) / 8, 0, gw - 1), v = CL((p->m[1] * fx + p->m[3] * fy + p->m[5]) / 8, 0, gh - 1), t = powf(CL((g[(int)v * gw + (int)u] / 255.f - p->lo) * rg, 0, 1), p->gam); t = CL((t - .5f) * 1.35f + .55f, 0, 1); l = (int)(l * (.22f + .85f * t)); l = MIN(l, 250); } lv[z] = l; al[z] = 1; gr[z] = p->grp; } }
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { int a = 0, l = 0, gc[G_N] = {0}; for (int j = 0; j < Q; j++) for (int i = 0; i < Q; i++) { int z = (y * Q + j) * N + x * Q + i; if (al[z]) a++, l += lv[z], gc[gr[z]]++; } if (a * 100 < Q * Q * 38) continue; int b = 0; for (int i = 0; i < G_N; i++) if (gc[i] > gc[b]) b = i; o->v[y * 64 + x] = MIN(15, (l / a * 15 + 127) / 255); o->grp[y * 64 + x] = b; }
    for (int i = 0; i < f->neye; i++) { float ex = (ox + f->eye[i].x * s) / Q, ey = (oy + f->eye[i].y * s) / Q, r = f->eye[i].r * s / Q; int X = (int)floorf(ex), Y = (int)floorf(ey); if (X < 0 || Y < 0 || X > 63 || Y > 63 || (o->grp[Y * 64 + X] != G_FACE && o->grp[Y * 64 + X] != G_BODY && o->grp[Y * 64 + X] != G_HEAD)) continue; if (!f->eye[i].open) { for (int q = -1; q <= 1; q++) PUT(X + q, Y, 0), PUT(X + q, Y + 1, 13); continue; }
        if (r < 1.15f) { PUT(X - 1, Y, 0); PUT(X + 1, Y, 0); PUT(X, Y - 1, 0); PUT(X, Y + 1, 0); PUT(X, Y, 15); } else if (r < 2.6f) { for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) PUT(X + a, Y + b, 15); PUT(X, Y, 0); if (r > 1.9f) { for (int a = -1; a <= 1; a++) PUT(X + a, Y - 2, 0), PUT(X + a, Y + 2, 0), PUT(X - 2, Y + a, 0), PUT(X + 2, Y + a, 0); } } else { for (int b = 0; b < 2; b++) for (int a = 0; a < 2; a++) PUT(X + a, Y + b, 0); PUT(X + 1, Y - 1, 15); } }
    o->w = o->h = 64;
}
