/* CUT-UP - out of the poster and onto the stage (see alive.h) */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "stage.h"
#include "alive.h"
#include "puppet.h"
#include "keep.h"
#include "life.h"
#include "song.h"
#include "sound.h"
#include "log.h"
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)
#define PI 3.14159265f
#define FLOOR 676.f
#define COUNT(a) ((int)(sizeof (a) / sizeof *(a)))

/* ---- buttons ---- */
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static int line[8], nline; static atomic_int parked;
void alive_press(int w) { pthread_mutex_lock(&mu); if (w == DO_LEAVE) nline = 0; if (w == DO_HUNGRY) parked = 0; if (nline < 8) line[nline++] = w; pthread_mutex_unlock(&mu); }
static int pressed(int only) { pthread_mutex_lock(&mu); int w = nline && (!only || line[0] == only) ? line[0] : 0; if (w) memmove(line, line + 1, --nline * sizeof *line); pthread_mutex_unlock(&mu); return w; }
int alive_pressed(void) { return pressed(0); }
int alive_parked(void) { return parked; }

/* ---- temper ---- how each mood stands about */
static const struct { float sag, sway, rate, jit, gap; } ST[NMOOD] = {
    {.20f, .02f, .16f, .3f, 6}, {-.08f, .03f, .3f, .3f, 5}, {0, .012f, 1.5f, 2.2f, 2.5f}, {-.10f, .02f, .3f, .2f, 5}, {.08f, .012f, .25f, .4f, 3}, {.04f, .02f, .4f, .3f, 5}, {.24f, .035f, .14f, .2f, 4},
    {-.12f, .035f, .55f, .6f, 4}, {.12f, .015f, 1.2f, 1.8f, 3}, {-.16f, .05f, .18f, .3f, 7}, {.24f, .012f, .4f, .9f, 4}, {.12f, .045f, .32f, .4f, 6}, {.02f, .006f, .12f, .1f, 7}, {0, .045f, .12f, .1f, 9}};

enum { A_NONE, A_ARRIVE,
    A_LOOK, A_TAP, A_SCRATCH, A_HATSLIP, A_YAWN, A_NOD, A_SNEEZE, A_SHUFFLE,                /* standing about */
    A_LENS, A_BOW, A_OFFSTAGE, A_HEADLIFT, A_WAVE, A_PIROUETTE, A_ONHEAD, A_REPILE,         /* habits, picked up over time */
    A_FLINCH, A_SULK, A_TIPHAT, A_ARMOFF, A_SPINHEAD, A_POKEBACK, A_GIGGLE, A_FALL, A_PILE, A_STORM, A_IGNORE,
    A_EAT, A_JOY, A_WAKE, A_EXIT, A_POINT, A_TALK, A_CROSS, A_HUG };
typedef struct {
    int on, id, slot, mood, own, stat[4], side; char name[48]; uint32_t h; Puppet p; Life life; const Puppet *hat;
    float x, to; int act, k, arg; float next, wink, glance, look, looky; int shut; float swing;
    int dance; double beat, beat0; int slips, stuck, fresh; float danced; uint32_t luck; int asleep; Pose q;
} Actor;
static Actor A[2]; static Rng R; static int T_;       /* T_: poses so far */
#define NOW (T_ / 12.f)
#define PICK(a) (a)[rng_i(&R, COUNT(a))]
/* words: not the ones that were just used */
static uint32_t used[24]; static int nused;
static uint32_t wsum(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static int said_it(const char *s) { uint32_t h = wsum(s); for (int i = 0; i < 24; i++) if (used[i] == h) return 1; return 0; }
static const char *words(const char *const *a, int n) { const char *s = a[rng_i(&R, n)]; for (int i = 0; i < 12 && said_it(s); i++) s = a[rng_i(&R, n)]; return s; }
#define SAYS(a) words(a, COUNT(a))

/* ---- the stage itself ---- flat paper: a wall in their own ink, a floor, a spot of light */
static Page set[3]; static int strip_for = -1, set_wall;
static void quad(Page *pg, float a, float b, float c, float d, float e, float f, float g, float h, int col) { float x[4] = {a, c, e, g}, y[4] = {b, d, f, h}; press_block(pg, x, y, 4, col); }
static void disc(Page *pg, float cx, float cy, float r, int col) { float x[32], y[32]; for (int i = 0; i < 32; i++) { float t = i * .19635f, q = r + r * .018f * sinf(i * 7.3f); x[i] = cx + q * cosf(t); y[i] = cy + q * sinf(t); } press_block(pg, x, y, 32, col); }
static int make_set(const Figure *f) {
    for (int i = 0; i < 3; i++) if (!set[i].px) { set[i] = (Page){SW, SH, malloc(SW * SH * 3)}; if (!set[i].px) return 0; }
    static const int FL[C_N] = {C_OCHRE, C_RED, C_BLACK, C_BLACK, C_BLACK, C_BLACK}; float used[C_N] = {0};
    for (int i = 0; i < f->n; i++) { const Part *p = &f->p[i]; if (p->grp != G_HEAD && p->grp != G_BODY) continue; float a = 0; for (int j = 0; j < p->n; j++) { int k = (j + 1) % p->n; a += p->x[j] * p->y[k] - p->x[k] * p->y[j]; } used[p->col] += fabsf(a); }
    static const int DC[4] = {C_ICE, C_OCHRE, C_RED, C_PAPER}; int a = -1, b = -1; for (int i = 0; i < 4; i++) { int c = DC[i]; if (c == f->bg) continue; if (a < 0 || used[c] < used[a] * .6f) b = a, a = c; else if (b < 0 || used[c] < used[b]) b = c; }
    for (int i = 0; i < 3; i++) { Page *p = &set[i]; memcpy(p->px, clean.px, SW * SH * 3); quad(p, -9, -9, 1033, -9, 1033, 777, -9, 777, f->bg);
        if (i == 2) { quad(p, 560, -9, 1033, -9, 1033, 777, 470, 777, b); disc(p, 512, 372, 258, f->bg == C_BLACK ? C_PAPER : C_BLACK); disc(p, 512, 372, 238, a); }
        else { disc(p, 512, 372, i ? 290 : 262, i ? b : a); if (i) disc(p, 512, 372, 214, f->bg); }
        quad(p, -9, 626, 1033, 612, 1033, 777, -9, 777, FL[f->bg]); }
    strip_for = -1; set_wall = f->bg; return 1;
}
static void strip(void) {       /* the name and the buttons */
    int k = A[0].dance | (A[1].on && A[1].act != A_EXIT) << 1; if (k == strip_for) return; strip_for = k;
    for (int i = 0; i < 3; i++) { Page *p = &set[i]; quad(p, -9, 703, 1033, 703, 1033, 777, -9, 777, C_PAPER);
        const char *h = k & 2 ? "A  POKE    Y  DANCE    X  FEED    RIGHT  NEXT    LEFT  BYE    B  WALL" : "A  POKE     Y  DANCE     X  FEED     RIGHT  VISITOR     B  WALL"; if (k & 1) h = "A  POKE     Y  ENOUGH     UP / DOWN  THE TAPE     B  THE WALL";
        float w = press_text(p, 1, h, 0, 0, 25, -1, 0); press_text(p, 1, h, 1002, 750, 25, C_RED, 2); press_text(p, 0, A[0].name, 18, 755, show_shrink(0, A[0].name, 46, 1002 - w - 48), C_BLACK, 0); }
}

/* ---- remarks ---- a strip of paper with words on it */
static Layer cap; static float cap_x, cap_y, cap_a, cap_end; static int cap_age; static Layer zed;
typedef struct { const char *t; float size, w; } Say;
static void draw_cap(Page *pg, void *u) { Say *s = u; float x = SW / 2.f, h = s->w / 2 + 30; Part p; memset(&p, 0, sizeof p); p.cut = -1; p.n = 4; p.col = C_BLACK; p.edge = C_PAPER; p.ew = 5; const float X[4] = {x - h, x + h, x + h - 8, x - h + 5}, Y[4] = {300 - s->size * .66f, 293 - s->size * .66f, 300 + s->size * .60f, 296 + s->size * .60f}; memcpy(p.x, X, sizeof X); memcpy(p.y, Y, sizeof Y); press_part1(pg, &p, 0, 0, 0, 1); press_text(pg, 0, s->t, x, 300 + s->size * .36f, s->size, C_PAPER, 1); }
static void draw_zed(Page *pg, void *u) { (void)u; for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) if (abs(i) + abs(j) == 3) press_text(pg, 0, "Z", 100 + i * 1.6f, 160 + j * 1.6f, 70, C_PAPER, 1); press_text(pg, 0, "Z", 100, 160, 70, C_BLACK, 1); }
static void caption(int who, const char *t, float secs) {      /* who: 0, 1 on their side, 2 in the middle */
    used[nused++ % 24] = wsum(t); int two = A[1].on && who < 2; Say s = {t, 0, 0}; s.size = show_shrink(0, t, 58, two ? 470 : 900); s.w = press_text(0, 0, t, 0, 0, s.size, -1, 0);
    scrap_free(&cap); if (!scrap_make(&cap, draw_cap, &s, (int)(SW / 2 - s.w / 2 - 44), 230, (int)(SW / 2 + s.w / 2 + 44), 360)) return;
    cap_x = two ? who ? 752 : 272 : 512; cap_y = two && who ? 96 : 70; cap_a = rng_f(&R, -.035f, .035f); cap_end = NOW + secs; cap_age = 0; ev(S_SLAP, 0);
}
static void captionf(int who, float secs, const char *f, const char *a) { char b[120]; snprintf(b, sizeof b, f, a); caption(who, b, secs); }

/* ---- dancing ---- */
#define STEPS 11            /* everybody knows these; five more are learned */
static float bump(float u) { return fabsf(sinf(PI * u)); }
static uint32_t mix(uint32_t a, uint32_t b) { a ^= b * 2654435761u; a ^= a >> 15; a *= 2246822519u; return a ^ a >> 13; }
/* turn a limb round its own middle instead of its joint */
static void spin(const Puppet *p, Pose *q, int g, float t) { float x = p->cx[g] - p->px[g], y = p->cy[g] - p->py[g], c = cosf(t), s = sinf(t); q->j[g].a += t; q->j[g].dx += x - (c * x - s * y); q->j[g].dy += y - (s * x + c * y); }
static void step(const Actor *a, Pose *q, int m, float b) {
    const Puppet *p = &a->p; const float e = .75f + .05f * a->stat[1], light = 1 - .065f * a->stat[3], hop = 74 * light, u = b - floorf(b), bo = bump(b), hl = p->lim[G_HEAD], s1 = sinf(PI * b), s2 = sinf(PI * b / 2); const int i = (int)floorf(b), odd = i & 1; Joint *j = q->j;
    #define LEG(L, d, v) j[L].a += (d) * p->lim[L] * (v)
    switch (m) {
    case 0: q->sy *= 1 - .13f * (1 - bo) * e; q->sx *= 1 + .05f * (1 - bo); j[G_HEAD].a += (odd ? 1 : -1) * hl * .5f * bo; j[G_ARML].a += .3f * bo; j[G_ARMR].a -= .3f * bo; break;
    case 1: LEG(odd ? G_LEGL : G_LEGR, odd ? 1 : -1, bo); q->a += (odd ? 1 : -1) * .07f * bo * e; q->y -= 8 * bo * light; j[G_HEAD].a -= (odd ? 1 : -1) * hl * .35f * bo; j[G_ARML].a += odd ? .5f * bo : 0; j[G_ARMR].a -= odd ? 0 : .5f * bo; break;
    case 2: j[G_ARML].a += .85f * s1 * e; j[G_ARMR].a += .85f * s1 * e; j[G_BODY].a += .06f * s1; j[G_HEAD].a -= hl * .4f * s1; q->x += 16 * s1; break;
    case 3: j[G_ARML].a += 1.6f + .35f * sinf(2 * PI * b); j[G_ARMR].a -= 1.6f - .35f * sinf(2 * PI * b); q->y -= hop * .4f * bo; j[G_HEAD].a += hl * .5f * s1; break;
    case 4: q->sx *= (odd ? -1 : 1) * (u < .14f ? .35f : 1); q->sy *= 1 - .06f * (1 - bo); j[G_ARML].a += .5f * bo; j[G_ARMR].a -= .5f * bo; break;
    case 5: { float d = (1 - u) * (1 - u); j[G_HEAD].a += hl * (1.3f * d - .3f); j[G_HEAD].dy += 12 * d; j[G_BODY].a += .07f * d; j[G_HAT].dy -= 26 * bump(u) * light; j[G_ARML].a += .2f * d; j[G_ARMR].a -= .2f * d; break; }
    case 6: q->x += 105 * s2 * light; LEG(G_LEGL, 1, .8f * MAX(0, sinf(2 * PI * b))); LEG(G_LEGR, -1, .8f * MAX(0, -sinf(2 * PI * b))); q->a += .05f * cosf(PI * b / 2); j[G_HEAD].a += hl * .3f * s1; break;
    case 7: { float up = 4 * u * (1 - u); q->y -= hop * 1.5f * up; float land = u < .16f ? 1 - u / .16f : u > .9f ? (u - .9f) * 6 : 0; q->sy *= 1 - .17f * land; q->sx *= 1 + .08f * land; j[G_ARML].a += 1.1f * up; j[G_ARMR].a -= 1.1f * up; LEG(G_LEGL, 1, .7f * up); LEG(G_LEGR, -1, .7f * up); j[G_HAT].dy -= 34 * up * (u > .5f); break; }
    case 8: q->a += .2f * s2 * e; j[G_HEAD].a -= hl * .9f * s2; j[G_ARML].a += .35f * s2; j[G_ARMR].a += .35f * s2; break;
    case 9: if (p->has[G_HAT] || a->hat) { j[G_HAT].dy -= 62 * bo * light; j[G_HAT].a += .3f * s1; } else { j[G_HEAD].dy -= 20 * bo; j[G_FACE].dy -= 8 * bo; } j[G_HEAD].a += hl * .35f * s1; j[G_ARMR].a -= 1.3f * bo; q->sy *= 1 - .05f * (1 - bo); break;
    case 10: { float w = 2 * PI * b / 2; q->a += .07f * sinf(w); j[G_BODY].a += .1f * sinf(w - .7f); j[G_HEAD].a += hl * .9f * sinf(w - 1.5f); j[G_HAT].a += .25f * sinf(w - 2.3f); j[G_ARML].a += .8f * sinf(w - 1.1f); j[G_ARMR].a += .8f * sinf(w - 1.6f); q->x += 22 * sinf(w); break; }
    case 11: q->sx *= cosf(PI * b); q->y -= 14 * bo; j[G_ARML].a += .9f; j[G_ARMR].a -= .9f; break;                                      /* paper, turning round */
    case 12: { float v = bump(b / 4); j[G_HEAD].dy -= 74 * v; spin(p, q, G_HEAD, b / 4 * 2 * PI); j[G_ARML].a += 1.5f * v; j[G_ARMR].a -= 1.5f * v; break; }     /* the head goes for a walk */
    case 13: { float t = fmodf(b, 4), v = t < .5f ? t * 2 : t > 3.5f ? (4 - t) * 2 : 1; q->a += PI * v; q->y -= p->h * v; LEG(G_LEGL, 1, sinf(PI * b)); LEG(G_LEGR, 1, sinf(PI * b)); j[G_HAT].dy += 0; break; }
    case 14: { uint32_t z = mix(a->luck, (uint32_t)floorf(b * 2)); for (int k = 0; k < G_LEGL; k++) { float v = (float)(mix(z, k) & 255) / 127.5f - 1; j[k].a += v * (k == G_HEAD ? hl : k == G_ARML || k == G_ARMR ? 1.4f : .08f); } j[G_FACE].a = 0; q->x += ((z >> 9 & 7) - 3.5f) * 7; break; }     /* very much a machine */
    default: { float v = bo * bo; j[G_ARML].dx -= 62 * v; j[G_ARMR].dx += 62 * v; j[G_HEAD].dy -= 48 * v; j[G_HAT].dy -= 44 * v; j[G_LEGL].dx -= 30 * v; j[G_LEGR].dx += 30 * v; j[G_FACE].dy -= 10 * v; q->y -= 12 * v; } }     /* comes apart on the beat, politely */
}
static int which_step(const Actor *a, int phrase) {
    int know = STEPS + CL(a->life.learned, 0, 5); if (a->fresh && phrase == 0) return know - 1;                                             /* showing off the new one */
    uint32_t own = mix(a->h, 40 + phrase % 4), now = mix(a->luck, phrase); return (now % 9 < 2 ? now >> 8 : own) % know;                      /* four steps of their own, and now and then something else */
}
static void dancing(Actor *a, Pose *q) {
    double b; int s, run = song_beat(a->slot, &b, &s); static float own[2]; if (run) { double d = b - a->beat; if (a->beat0 < 0 || d < 0 || d > 1) d = song_bpm(&(Tune){{0}, a->mood, {0}, 0, 0}) / 720; a->beat0 = a->beat0 < 0 ? 0 : a->beat0 + d; a->beat = b; } else { a->beat0 = a->beat0 < 0 ? 0 : a->beat0 + own[a->slot]; own[a->slot] = 70 / 720.f; s = a->slips; }
    if (s != a->slips) { a->slips = s; a->stuck = 4; a->swing = rng_f(&R, -.1f, .1f); }                                                       /* the tape slipped, and so do they */
    float t = (float)a->beat0; if (a->stuck) { a->stuck--; t -= a->stuck * .12f; q->a += a->swing * a->stuck * .25f; q->x += (a->stuck & 1 ? 5 : -5); }
    if (t < 0) t = 0;
    int ph = (int)(t / 4); step(a, q, which_step(a, ph), fmodf(t, 4)); a->danced += 1 / 12.f;
}

/* ---- the things they do ---- k counts poses. 1: finished */
static float in_out(int k, int n, int edge) { float a = MIN(k, n - k) / (float)edge; return CL(a, 0, 1); }
static float fall(int k) { return k <= 0 ? 0 : k * k * 6.5f; }
static void walk(const Actor *a, Pose *q, int k) { const Puppet *p = &a->p; float s = sinf(k * 1.25f); q->y -= 11 * fabsf(s); q->a += .045f * s; q->j[G_LEGL].a += p->lim[G_LEGL] * .8f * MAX(0, s); q->j[G_LEGR].a -= p->lim[G_LEGR] * .8f * MAX(0, -s); q->j[G_ARML].a += .25f * s; q->j[G_ARMR].a += .25f * s; if (k % 5 == 0) ev(S_TICK, k); }
static int hats(const Actor *a) { return a->p.has[G_HAT] || a->hat; }
/* everything on the floor (v = 1) or where it belongs (v = 0) */
static void heap(const Actor *a, Pose *q, float v) { const Puppet *p = &a->p; float base = p->h * .30f; Joint *j = q->j;
    if (!p->onhead) { j[G_BODY].dy += v * p->h * .12f; j[G_BODY].a += v * .35f; } j[G_HEAD].dy += v * (p->onhead ? p->h * .2f : base); j[G_HEAD].dx += v * p->w * .28f; j[G_HEAD].a += v * 1.1f; j[G_HAT].dx -= v * p->w * .3f; j[G_HAT].dy += v * base * .4f; j[G_HAT].a -= v * .9f; j[G_ARML].dy += v * base * .6f; j[G_ARML].a -= v * 1.2f; j[G_ARMR].dy += v * base * .6f; j[G_ARMR].a += v * 1.3f; j[G_LEGL].a += v * .9f; j[G_LEGL].dx -= v * 40; j[G_LEGR].a -= v * .8f; j[G_LEGR].dx += v * 40; }
static int act(Actor *a, Pose *q) {
    const int k = a->k++; const Puppet *p = &a->p; Joint *j = q->j; const float hl = p->lim[G_HEAD], d = a->side; float v;
    switch (a->act) {
    case A_ARRIVE: { static const struct { int g, k, s; } IN[] = {{G_BODY, 2, S_THUD}, {G_LEGL, 5, S_TICK}, {G_LEGR, 7, S_TICK}, {G_HEAD, 10, S_LAND}, {G_ARML, 13, S_SLAP}, {G_ARMR, 15, S_SLAP}, {G_PROP, 17, S_TICK}, {G_HAT, 19, S_LAND}, {G_FACE, 23, S_POP}};      /* dropped onto the stage, piece by piece */
        for (int i = 0; i < COUNT(IN); i++) { int g = IN[i].g, z = k - IN[i].k; if (z < 0) j[g].dy -= 1500; else if (z == 0) { j[g].dy -= g == G_FACE ? 30 : 60; j[g].a += .12f * (i & 1 ? 1 : -1); } else if (z == 1) { if (p->has[g] || g == G_BODY) ev(IN[i].s, i); j[g].dy += 5; } }
        if (k == 26) q->shut = 1; if (k == 27) ev(S_BLINK, 0), q->shut = 1; return k > 30; }
    case A_LOOK: v = in_out(k, 22, 3); q->look += (a->arg ? 12 : -12) * v; j[G_HEAD].a += (a->arg ? .3f : -.3f) * hl * v; return k > 22;
    case A_TAP: if (k % 4 == 0) ev(S_TICK, k); j[a->arg ? G_LEGL : G_LEGR].a += (a->arg ? 1 : -1) * p->lim[G_LEGL] * .3f * (k % 4 < 2); return k > 24;
    case A_SCRATCH: v = in_out(k, 20, 4); j[a->arg ? G_ARML : G_ARMR].a += (a->arg ? 1 : -1) * (1.5f * v + .16f * (k & 1)); j[G_HEAD].a += (a->arg ? -1 : 1) * hl * .5f * v; if (k > 4 && k < 16 && k & 1) ev(S_TICK, k); return k > 20;
    case A_HATSLIP: if (!hats(a)) { j[G_HEAD].a += hl * .8f * in_out(k, 18, 5); return k > 18; } v = k < 10 ? k / 10.f : k < 16 ? 1 : 0; j[G_HAT].dx += 38 * v; j[G_HAT].dy += 14 * v * v; j[G_HAT].a += .5f * v; if (k == 16) ev(S_SLAP, 1), q->shut = 1; return k > 18;
    case A_YAWN: v = sinf(PI * CL(k / 26.f, 0, 1)); q->sy *= 1 + .07f * v; j[G_HEAD].a -= hl * .6f * v; j[G_ARML].a += 1.3f * v; j[G_ARMR].a -= 1.3f * v; if (k > 5 && k < 20) q->shut = 1; if (k == 7) song_say(a->slot, 1); return k > 26;
    case A_NOD: j[G_HEAD].a += hl * .55f * bump(k / 7.f); return k > 13;
    case A_SNEEZE: if (k < 12) { v = k / 12.f; j[G_HEAD].a -= hl * .9f * v; q->shut = 1; q->x += k & 1 ? 2 : -2; } else { v = MAX(0, 1 - (k - 12) / 8.f); if (k == 12) ev(S_WHOOSH, 0), ev(S_THUD, 1), song_hiccup(a->slot); j[G_HEAD].a += hl * 1.3f * v; q->x += 24 * v; if (hats(a)) { int z = k - 12; if (z < 12) j[G_HAT].dy -= 300 * bump(z / 12.f), j[G_HAT].a += z * .52f; if (z == 12) ev(S_LAND, 2); } } return k > 28;
    case A_SHUFFLE: v = in_out(k, 24, 8); q->x += (a->arg ? 46 : -46) * v; if (v < 1) walk(a, q, k); return k > 24;
    case A_LENS: v = in_out(k, 34, 5); q->sx *= 1 + .42f * v; q->sy *= 1 + .42f * v; q->y += 90 * v; if (k > 14 && k < 17) q->shut = 1; if (k == 14) ev(S_BLINK, 0); return k > 34;        /* comes close and looks at you */
    case A_BOW: v = in_out(k, 22, 5); q->a += .3f * d * v; j[G_HEAD].a += d * hl * v; j[G_ARMR].a -= .9f * v; if (hats(a)) j[G_HAT].dy -= 30 * v; return k > 22;
    case A_OFFSTAGE: { const int go = 16, away = 26; float far = 700 * (a->arg ? 1 : -1); if (k < go) { q->x += far * k / go; walk(a, q, k); } else if (k < go + away) { q->x += far; if (k == go + 14) ev(S_THUD, 0); } else { int z = k - go - away; q->x += far * MAX(0, 1 - z / (float)go); q->sx *= -1; if (z < go) walk(a, q, z); return z > go; } return 0; }      /* practises leaving */
    case A_HEADLIFT: v = in_out(k, 36, 6); j[G_HEAD].dy -= (p->onhead ? 50 : 96) * v; j[G_HEAD].a += .5f * sinf(k * .35f) * v; j[G_ARML].a += 1.5f * v; j[G_ARMR].a -= 1.5f * v; if (k == 3) ev(S_POP, 0); if (k == 36) ev(S_LAND, 3); return k > 37;
    case A_WAVE: v = in_out(k, 26, 4); j[G_ARMR].a -= v * (1.7f + .4f * sinf(k * 1.1f)); j[G_HEAD].a += hl * .4f * v; if (!p->has[G_ARMR]) j[G_ARML].a += v * (1.7f + .4f * sinf(k * 1.1f)); return k > 26;
    case A_PIROUETTE: q->sx *= cosf(2 * PI * CL(k / 14.f, 0, 2) / 1); q->y -= 20 * bump(k / 28.f); if (k % 14 == 0) ev(S_WHOOSH, 0); return k >= 28;
    case A_ONHEAD: v = CL(MIN(k / 6.f, (52 - k) / 6.f), 0, 1); q->a += PI * v; q->y -= p->h * v; if (k == 6) ev(S_THUD, 1); if (v == 1) { j[G_LEGL].a += p->lim[G_LEGL] * sinf(k * .5f); j[G_LEGR].a += p->lim[G_LEGR] * sinf(k * .5f + 1); } if (k == 51) ev(S_THUD, 0); return k > 52;
    case A_FLINCH: v = MAX(0, 1 - k / 10.f); if (!k) ev(S_POP, 0); q->y -= k < 6 ? 66 * bump(k / 6.f) : 0; j[G_ARML].a += 1.3f * v; j[G_ARMR].a -= 1.3f * v; j[G_HAT].dy -= 44 * v; j[G_HEAD].dy -= 12 * v; if (k == 6) ev(S_THUD, 1); return k > 14;
    case A_SULK: v = in_out(k, 60, 4); if (k > 2 && k < 58) q->sx *= -1; if (k == 3 || k == 58) q->sx *= .3f; j[G_HEAD].a += hl * .9f * v; j[G_FACE].dx += 14 * v; q->sy *= 1 - .05f * v; if (k == 30) song_say(a->slot, 1); return k > 60;
    case A_TIPHAT: v = in_out(k, 22, 4); if (hats(a)) { j[G_HAT].dy -= 70 * v; j[G_HAT].a -= .35f * v; j[G_ARML].a += 1.5f * v; } else q->a += .16f * v * d; j[G_HEAD].a += hl * .5f * v; if (k == 4) ev(S_TICK, 0); if (k == 21) ev(S_SLAP, 0); return k > 22;
    case A_ARMOFF: { int g = p->has[a->arg ? G_ARML : G_ARMR] ? a->arg ? G_ARML : G_ARMR : p->has[G_ARML] ? G_ARML : p->has[G_ARMR] ? G_ARMR : G_HEAD; const int arm = g != G_HEAD; float deep = MAX(16, arm ? p->fy - p->py[g] - 22 : p->fy - p->cy[g] - p->hh[g] * .85f), lie = 0; if (arm) { float now = atan2f(p->cy[g] - p->py[g], p->cx[g] - p->px[g]); lie = (g == G_ARML ? (now < 0 ? -PI : PI) : 0) - now; } else lie = .8f;     /* an arm lies flat when it's down */
        if (k < 34) { float y = MIN(fall(k), deep); j[g].dy += y; j[g].a += MIN(y / deep, 1) * lie; if (k && y >= deep && fall(k - 1) < deep) ev(S_THUD, 2); if (k > 14) { q->looky += 8; if (arm) j[G_HEAD].a += (g == G_ARML ? -1 : 1) * hl * .7f; } } else if (k < 40) { v = 1 - (k - 34) / 6.f; j[g].dy += deep * v; j[g].a += lie * v; } else if (k == 40) { ev(S_LAND, 1); j[g].a += .2f; } return k > 44; }
    case A_SPINHEAD: spin(p, q, G_HEAD, 2 * PI * (1 - powf(1 - CL(k / 26.f, 0, 1), 2.2f)) * (a->arg ? 2 : -2)); if (k < 20 && k % 3 == 0) ev(S_TICK, k); return k >= 26;
    case A_POKEBACK: v = k < 8 ? 0 : k < 11 ? (k - 7) / 3.f : in_out(k - 10, 16, 6); if (k < 8) q->sx *= 1 - .1f * k / 8, q->sy *= 1 - .06f * k / 8; else { q->sx *= 1 + .55f * v; q->sy *= 1 + .55f * v; q->y += 130 * v; q->x += (k & 1 ? 4 : -4) * v; } if (k == 10) ev(S_THUD, 0), ev(S_SLAP, 0); return k > 26;
    case A_GIGGLE: v = in_out(k, 24, 5); q->x += (k & 1 ? 6 : -6) * v; q->sy *= 1 - .05f * (k & 1) * v; j[G_HEAD].a += hl * .5f * v; j[G_FACE].dy += (k & 1 ? -5 : 2) * v; if (k > 2) q->shut = 1; if (k == 2) song_say(a->slot, 6); return k > 24;
    case A_FALL: v = k < 7 ? (k * k) / 49.f : k < 34 ? 1 : MAX(0, 1 - (k - 34) / 7.f); q->a += d * 1.5f * v; q->y -= MIN(p->w * .42f, 170) * v; if (k == 7) ev(S_THUD, 0), ev(S_SLAP, 1); if (k > 9 && k < 30) q->shut = 1; if (k == 41) ev(S_TICK, 0); return k > 42;
    case A_PILE: case A_REPILE: v = k < 6 ? (k * k) / 36.f : k < 32 ? 1 : MAX(0, 1 - (k - 32) / 9.f); heap(a, q, v); if (k == 2) ev(S_WHOOSH, 0); if (k == 6) ev(S_THUD, 0), ev(S_SLAP, 2); if (k > 32 && k < 41 && k & 1) ev(S_SNIP, k); if (k == 41) ev(S_LAND, 4); if (k > 8 && k < 13) q->shut = 1; return k > 42;
    case A_STORM: { const int go = 14, away = 44; if (k < go) { q->x += 760.f * k / go; walk(a, q, k); } else if (k < go + away) { q->x += 760; if (k == go + 3) ev(S_THUD, 0), ev(S_SLAP, 0); } else { int z = k - go - away; q->sx *= -1; q->x += 760 * MAX(0, 1 - z / 26.f); if (z < 26) walk(a, q, z); return z > 27; } return 0; }
    case A_IGNORE: if (k == 8 || k == 9) q->shut = 1; if (k == 8) ev(S_BLINK, 0); return k > 16;
    case A_JOY: v = bump(k / 8.f); q->y -= 82 * v; j[G_ARML].a += 1.5f * v; j[G_ARMR].a -= 1.5f * v; if (k % 8 == 0 && k) ev(S_LAND, k); if (k == 1) song_say(a->slot, 5); return k >= 24;
    case A_WAKE: v = MAX(0, 1 - k / 12.f); q->sy *= 1 - .08f * v; q->shut = k < 3; q->y -= k > 3 && k < 9 ? 40 * bump((k - 3) / 6.f) : 0; if (k == 3) ev(S_POP, 0); return k > 14;
    case A_EXIT: q->sx *= 1; if (k < 22) { q->x += 640.f * k / 22; walk(a, q, k); return 0; } q->x += 2000; return 1;
    case A_POINT: v = in_out(k, 26, 4); { int g = d > 0 ? G_ARMR : G_ARML; j[g].a += (d > 0 ? -1 : 1) * 1.1f * v; q->a += .05f * d * v; } return k > 26;
    case A_TALK: v = in_out(k, 30, 4); if (!k) song_say(a->slot, 5 + rng_i(&R, 4)); j[G_HEAD].a += hl * .4f * sinf(k * 1.3f) * v; j[G_FACE].dy += (k & 1 ? 4 : -2) * v; j[d > 0 ? G_ARMR : G_ARML].a += (d > 0 ? -1 : 1) * (.5f + .3f * sinf(k * .9f)) * v; q->x += 24 * d * v; return k > 30;
    case A_CROSS: v = in_out(k, 26, 3); if (k == 1) song_say(a->slot, 7), ev(S_SLAP, 1); q->x += (46 * d + (k & 1 ? 5 : -5)) * v; q->a += .1f * d * v; j[G_ARML].a += (1.2f + .4f * (k & 1)) * v; j[G_ARMR].a -= (1.2f + .4f * (k & 1)) * v; j[G_HAT].dy -= 16 * v * (k & 1); return k > 26;
    case A_HUG: v = in_out(k, 34, 7); q->x += 118 * d * v; q->a += .06f * d * v; j[d > 0 ? G_ARMR : G_ARML].a += (d > 0 ? -1 : 1) * .7f * v; j[G_HEAD].a += d * hl * .6f * v; if (k > 8 && k < 26) q->shut = 1; if (k == 8) ev(S_LAND, 2); return k > 34;
    }
    return 1;
}
static void start(Actor *a, int what) { a->act = what; a->k = 0; a->arg = rng_i(&R, 2); }

/* standing about */
static void about(Actor *a, Pose *q) {
    const float t = ((T_ & ~1) / 12.f) * 2 * PI, w = ST[a->mood].rate, hl = a->p.lim[G_HEAD] / .42f, h = (a->h & 255) / 40.f; Joint *j = q->j;
    float s = sinf(t * w + h); q->sy *= 1 + .007f * sinf(t * (.16f + w * .12f) + h); j[G_BODY].a += ST[a->mood].sway * .5f * s; j[G_HEAD].a += (ST[a->mood].sag * (a->h & 256 ? 1 : -1) + ST[a->mood].sway * sinf(t * w * .7f + h * 2)) * hl; j[G_ARML].a += .05f * s; j[G_ARMR].a += .05f * s;
    if (!(T_ & 1) || a->act) { float J = ST[a->mood].jit; q->x += lroundf(rng_f(&R, -J, J)); }
    q->look += a->look; q->looky += a->looky; if (a->shut) q->shut = 1;
}
static void clockwork(Actor *a) {       /* blinking, glancing, getting ideas */
    if (a->shut) a->shut--; if (NOW > a->wink) { a->shut = 2; a->wink = NOW + rng_f(&R, 1.8f, 6.5f) * (a->mood == 2 ? .4f : 1); }
    if (NOW > a->glance) { a->glance = NOW + rng_f(&R, .8f, 4.5f); a->look = rng_i(&R, 3) ? lroundf(rng_f(&R, -9, 9)) : 0; a->looky = lroundf(rng_f(&R, -4, 5)); if (A[1].on && rng_p(&R, .5f)) a->look = 9 * a->side; }
    if (a->act || a->dance || a->to != a->x || NOW < a->next) return;
    a->next = NOW + ST[a->mood].gap * rng_f(&R, .7f, 1.8f); int habits = CL(a->life.outings / 2, 1, 8); static const int IDLE[] = {A_LOOK, A_LOOK, A_TAP, A_SCRATCH, A_HATSLIP, A_YAWN, A_NOD, A_SNEEZE, A_SHUFFLE};
    int w = rng_p(&R, .28f) && !A[1].on ? A_LENS + (int)((a->h >> 4) + rng_i(&R, habits)) % 8 : PICK(IDLE); if (w == A_SHUFFLE && A[1].on) w = A_NOD; start(a, w);
}

/* in their own voice */
static void speak(int who, int kind, float secs) { Actor *a = &A[who]; const char *o[4]; char room[80]; for (int t = 0; t < 5; t++) { int n = they_say(o, room, sizeof room, kind, a->name, a->mood, a->stat, &R); for (int i = 0; i < n; i++) if (!said_it(o[i]) || t == 4) { caption(who, o[i], secs); song_say(who, 3 + rng_i(&R, 3)); return; } } }

/* ---- being poked ---- */
static float poked[6]; static int npoke;
static void poke(void) {
    Actor *a = &A[0]; a->life.pokes++; npoke = (npoke + 1) % 6; int often = NOW - poked[npoke] < 9 && poked[npoke] > 0; poked[npoke] = NOW; ev(S_TICK, npoke); if (a->act == A_EAT || a->act == A_STORM || a->act == A_ARRIVE) return;
    if (often) { static const char *GO[] = {"THAT'S ENOUGH OF THAT.", "I'M GOING FOR A WALK.", "I'LL BE IN THE HALL.", "CALL ME WHEN YOU'RE DONE.", "BACK WHEN YOU BEHAVE."}; memset(poked, 0, sizeof poked); a->life.fond = MAX(-20, a->life.fond - 1); start(a, A[1].on ? A_FALL : A_STORM); caption(0, SAYS(GO), 4); song_hiccup(0); return; }
    static const int BY[NMOOD][5] = {{A_IGNORE, A_FALL, A_PILE, A_SULK, A_ARMOFF}, {A_IGNORE, A_TIPHAT, A_POKEBACK, A_SPINHEAD, A_GIGGLE}, {A_FLINCH, A_FLINCH, A_PILE, A_ARMOFF, A_FALL}, {A_POKEBACK, A_TIPHAT, A_IGNORE, A_SPINHEAD, A_SULK}, {A_FLINCH, A_SULK, A_POKEBACK, A_SPINHEAD, A_IGNORE}, {A_TIPHAT, A_TIPHAT, A_FLINCH, A_GIGGLE, A_ARMOFF}, {A_IGNORE, A_IGNORE, A_FALL, A_ARMOFF, A_PILE},
        {A_GIGGLE, A_FLINCH, A_TIPHAT, A_SPINHEAD, A_ARMOFF}, {A_POKEBACK, A_POKEBACK, A_SULK, A_SPINHEAD, A_FLINCH}, {A_IGNORE, A_SPINHEAD, A_FLINCH, A_PILE, A_GIGGLE}, {A_FLINCH, A_SULK, A_ARMOFF, A_PILE, A_FALL}, {A_GIGGLE, A_TIPHAT, A_ARMOFF, A_FLINCH, A_FALL}, {A_IGNORE, A_SULK, A_POKEBACK, A_ARMOFF, A_IGNORE}, {A_IGNORE, A_GIGGLE, A_TIPHAT, A_FALL, A_SPINHEAD}};
    static int last; int w = last; for (int i = 0; i < 5 && w == last; i++) w = rng_p(&R, .8f) ? BY[a->mood][rng_i(&R, 5)] : A_FLINCH + rng_i(&R, 9); last = w; start(a, w); if (rng_p(&R, .35f)) song_hiccup(0); else song_say(0, 1 + rng_i(&R, 3));
    static const char *L_FLINCH[] = {"WARN A PERSON.", "THAT WAS A RIB.", "RIGHT IN THE COLLAGE.", "BOTH FEET LEFT THE FLOOR."}, *L_SULK[] = {"NOT LOOKING AT YOU.", "TALK TO THE BACK.", "THE WALL NEVER POKES ME.", "WAS HAVING A NICE TIME."}, *L_HAT[] = {"HOW DO YOU DO.", "AND GOOD DAY TO YOU.", "CHARMED, MOSTLY.", "WE'VE BEEN INTRODUCED."}, *L_ARM[] = {"THAT ONE'S ONLY GLUED ON.", "OH. IT CAME OFF AGAIN.", "NOBODY SAW THAT.", "HAND ME THAT, WOULD YOU?"}, *L_HEAD[] = {"SAW THE WHOLE ROOM. TWICE.", "NOW EVERYTHING IS TURNING.", "WHICH WAY WAS FRONT?", "THAT USED TO SQUEAK."}, *L_BACK[] = {"HOW DO YOU LIKE IT?", "THERE. NOW WE'RE EVEN.", "I CAN POKE TOO.", "YOUR TURN."}, *L_GIG[] = {"STOP. DON'T STOP.", "THAT'S THE TICKLISH BIT.", "THIS IS UNDIGNIFIED.", "HEE. NO. HEE."}, *L_FALL[] = {"I'LL JUST STAY DOWN HERE.", "THE FLOOR IS NICE.", "TIMBER.", "WHO PUT THE GROUND THERE?"}, *L_PILE[] = {"ONE MOMENT. SORTING.", "NOW WHERE DOES THIS GO?", "THAT'S ALL OF ME, I THINK.", "THERE'S A PIECE LEFT OVER."}, *L_IGN[] = {"NOTED.", "WAS THAT SUPPOSED TO HURT?", "...", "TRY THE OTHER BUTTON.", "NOBODY HOME."};
    float how = rng_f(&R, 0, 1); if (how < .42f) speak(0, 1, 3); else if (how < .85f) caption(0, w == A_FLINCH ? SAYS(L_FLINCH) : w == A_SULK ? SAYS(L_SULK) : w == A_TIPHAT ? SAYS(L_HAT) : w == A_ARMOFF ? SAYS(L_ARM) : w == A_SPINHEAD ? SAYS(L_HEAD) : w == A_POKEBACK ? SAYS(L_BACK) : w == A_GIGGLE ? SAYS(L_GIG) : w == A_FALL ? SAYS(L_FALL) : w == A_PILE ? SAYS(L_PILE) : SAYS(L_IGN), 2.6f);
}

/* ---- dinner ---- the photo is printed on a card, cut up, and eaten */
enum { M_DARK, M_BRIGHT, M_WARM, M_COLD, M_BUSY, M_PLAIN, M_LEFT };
static struct { int on, k, n, kind, taste; Layer bit[6]; float x, y, dx[6], dy[6], ex, ey; } meal;       /* taste: 1 loved, 0 fine, -1 no */
typedef struct { Part p; const Photo *ph; } Bit;
static void draw_bit(Page *pg, void *u) { Bit *b = u; press_part1(pg, &b->p, b->ph, 0, 0, 1); }
static void clear_meal(void) { for (int i = 0; i < 6; i++) scrap_free(&meal.bit[i]); memset(&meal, 0, sizeof meal); }
static void serve(const Photo *m, int leftovers) {
    Actor *a = &A[0]; clear_meal(); float W = 300, H = W * m->h / m->w; H = CL(H, 120, 420); float k = m->w / W, X[4][3], Y[4][3];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 3; j++) X[i][j] = 100 + W * i / 3 + (i % 3 ? rng_f(&R, -18, 18) : 0), Y[i][j] = 100 + H * j / 2 + (j == 1 ? rng_f(&R, -18, 18) : 0);
    int tint = m->chroma < .1f ? C_PAPER : m->warm > .62f ? C_RED : m->warm > .47f ? C_OCHRE : C_ICE; if (tint == set_wall) tint = tint == C_ICE ? C_PAPER : C_ICE;
    for (int i = 0; i < 6; i++) { int c = i % 3, r = i / 3; static Bit b; memset(&b, 0, sizeof b); b.ph = m; Part *p = &b.p; p->n = 4; p->x[0] = X[c][r]; p->y[0] = Y[c][r]; p->x[1] = X[c + 1][r]; p->y[1] = Y[c + 1][r]; p->x[2] = X[c + 1][r + 1]; p->y[2] = Y[c + 1][r + 1]; p->x[3] = X[c][r + 1]; p->y[3] = Y[c][r + 1]; p->m[0] = p->m[3] = k; p->m[4] = p->m[5] = -100 * k; p->lo = 0; p->hi = 1; p->gam = .72f; p->col = tint; p->edge = C_PAPER; p->ew = 4; p->screen = S_DOT; p->sang = .52f; p->offx = 2; p->offy = 2;
        if (!scrap_make(&meal.bit[i], draw_bit, &b, (int)X[c][r] - 30, (int)Y[c][r] - 30, (int)X[c + 1][r + 1] + 30, (int)Y[c + 1][r + 1] + 30)) { clear_meal(); return; } meal.dx[i] = (c - 1) * 26 + rng_f(&R, -8, 8); meal.dy[i] = (r - .5f) * 40 + rng_f(&R, -8, 8); }
    float s[6] = {(.42f - m->light) * 2.6f, (m->light - .56f) * 2.6f, m->chroma * (m->warm - .5f) * 5, m->chroma * (.5f - m->warm) * 5, (m->grain - .5f) * 1.6f, (.28f - m->grain) * 2.2f}; int b = 0; for (int i = 1; i < 6; i++) if (s[i] > s[b]) b = i;
    meal.kind = leftovers ? M_LEFT : b; int fav = (int)(a->h >> 7) % 6, no = (fav + 3) % 6; meal.taste = leftovers ? 0 : b == fav ? 1 : b == no ? -1 : 0;
    meal.x = A[1].on ? 512 : 818; meal.y = 400; meal.n = 6; meal.on = 1; start(a, A_EAT); a->side = 1; a->life.meals++; a->life.last_meal = meal.kind + 1;
}
#define FIRST 22
#define EACH 7
static void taste(void) {
    Actor *a = &A[0]; static const int MOOD[7][2] = {{0, 4}, {7, 3}, {8, 11}, {13, 9}, {2, 1}, {6, 5}, {10, 12}};
    static const char *S[7][4] = {{"TASTES LIKE A BASEMENT.", "DARK, WITH A HINT OF CUPBOARD.", "WHO TURNED THE LIGHTS OFF IN THIS?", "RICH. A LITTLE GLOOMY."}, {"TASTES LIKE AN OPEN WINDOW.", "SO BRIGHT IT SQUEAKED.", "MOSTLY SKY. VERY LIGHT.", "CRISP. NEEDS SUNGLASSES."}, {"WARM. A BIT SPICY.", "THE RED PARTS BITE BACK.", "TASTES LIKE A SMALL ARGUMENT.", "STILL HOT IN THE MIDDLE."}, {"LIKE LICKING A LAKE.", "COLD. MY TEETH ARE BLUE.", "REFRESHING, IN A SAD WAY.", "NEEDS A BLANKET."}, {"TOO MANY FLAVORS TALKING.", "CHEWY. LOTS OF CORNERS.", "THERE WAS A LOT GOING ON IN THAT.", "STILL FINDING BITS OF IT."}, {"NEEDED SALT.", "VERY PLAIN. VERY POLITE.", "LIKE EATING AN ENVELOPE.", "WAS THAT THE PLATE?"}, {"LEFTOVERS. TASTES FAMILIAR.", "THAT WAS MY OWN BACKGROUND.", "I KNEW SOMEBODY IN THAT.", "COLD, BUT IT'S FAMILY."}};
    static const char *LOVE[] = {"MY FAVORITE. HOW DID YOU KNOW?", "SECONDS, PLEASE.", "FINALLY, A PROPER COOK.", "I'LL THINK ABOUT THIS FOR YEARS."}, *HATE[] = {"NO. NOT THAT KIND.", "I CAN'T EAT THESE.", "SEND IT BACK.", "THE DOG CAN HAVE IT."};
    if (meal.taste > 0) { caption(0, SAYS(LOVE), 4); start(a, A_JOY); a->life.fond = MIN(20, a->life.fond + 2); a->mood = rng_p(&R, .5f) ? 7 : 11; } else if (meal.taste < 0) { caption(0, SAYS(HATE), 3.5f); start(a, A_SULK); a->mood = 12; } else { caption(0, words(S[meal.kind], 4), 4); a->mood = MOOD[meal.kind][rng_i(&R, 2)]; a->life.fond = MIN(20, a->life.fond + 1); start(a, A_NOD); }
    if (a->mood == a->own) a->mood = (a->mood + 7) % NMOOD;
    Tune t; memset(&t, 0, sizeof t); snprintf(t.name, sizeof t.name, "%s", a->name); t.mood = a->mood; memcpy(t.stat, a->stat, sizeof t.stat); song_enter(0, &t); nlog("  ate a photo (%d, %+d): now %s", meal.kind, meal.taste, MOOD_NAME[a->mood]);
}
static void eating(Actor *a, Pose *q) {      /* moves the eater; the scraps are drawn afterwards */
    int k = meal.k, end = FIRST + meal.n * EACH; Joint *j = q->j; q->look = 11; q->looky = 0; if (k < FIRST) { j[G_HEAD].a += a->p.lim[G_HEAD] * .3f; if (k > 6) j[G_ARMR].a -= .3f * (k / 3 & 1); return; }
    if (k < end) { int z = (k - FIRST) % EACH; j[G_HEAD].a -= a->p.lim[G_HEAD] * .4f * (z < 4); if (z == 4) { q->sy *= .95f; j[G_FACE].dy += 5; ev(S_SNIP, k); } if (z == 5) { q->sy *= 1.02f; j[G_FACE].dy -= 3; ev(S_TICK, k); } return; }
    int z = k - end; q->look = q->looky = 0; if (z < 10) { q->sy *= 1 + .06f * sinf(z * .7f); q->shut = z > 2; if (z == 3) song_say(0, 1); } if (meal.taste < 0 && z > 9 && z < 14) { q->sx *= 1.12f; j[G_HEAD].a += .2f; q->x -= 14; }
}
static void draw_meal(Page *pg) {
    int k = meal.k++, end = FIRST + meal.n * EACH; float mx, my; Actor *a = &A[0]; puppet_point(&a->p, &a->q, G_FACE, &mx, &my); my += 22; if (k == 5) ev(S_SLAP, 0); if (k >= 9 && k < 19 && k % 2) ev(S_SNIP, k);
    float drop = k < 5 ? -(5 - k) * (5 - k) * 34.f : 0, open = CL((k - 8) / 11.f, 0, 1), cw = 0, chh = 0; for (int i = 0; i < 6; i++) { float x = meal.bit[i].x + meal.bit[i].w / 2.f, y = meal.bit[i].y + meal.bit[i].h / 2.f; cw += x / 6; chh += y / 6; }
    for (int i = 0; i < meal.n; i++) { const Layer *l = &meal.bit[i]; float x = meal.x + l->x + l->w / 2.f - cw + meal.dx[i] * open, y = meal.y + drop + l->y + l->h / 2.f - chh + meal.dy[i] * open; int z = k - FIRST - i * EACH;
        if (z < 0) { scrap_at(pg, l, x, y, open > .5f ? (i & 1 ? .05f : -.06f) : 0, 1); continue; } if (z < 4) { float t = (z + 1) / 4.5f; scrap_at(pg, l, x + (mx - x) * t, y + (my - y) * t - 60 * sinf(PI * t), t * 2.4f, 1 - .72f * t); continue; }
        int o = k - end - 10; if (meal.taste < 0 && o >= 0) { float u = o * 1.f, vx = 18 + i * 9, vy = -26 - (i * 7 % 13); if (!o && !i) ev(S_WHOOSH, 0), ev(S_THUD, 1); y = my + vy * u + 2.6f * u * u; if (y < 900) scrap_at(pg, l, mx + vx * u, y, u * .5f, MIN(1, .4f + u * .08f)); } }
    if (k == end + 9) taste(); if (k > end + (meal.taste < 0 ? 30 : 10)) clear_meal();
}

/* ---- visitors ---- */
enum { V_NONE, V_DUET, V_ROW, V_IGNORE, V_SWAP, V_BOW, V_STARE, V_WHISPER, V_HUG };
static struct { int what, k, last, swapped, seen; float next, leave; } v; static Figure guest_f; static Photo guest_ph;
static void tune_of(const Actor *a, Tune *t, float bpm) { memset(t, 0, sizeof *t); snprintf(t->name, sizeof t->name, "%s", a->name); t->mood = a->mood; memcpy(t->stat, a->stat, sizeof t->stat); t->bpm = bpm; }
static int cast(Actor *a, int slot, const Figure *f, const Photo *ph, int id) {
    puppet_free(&a->p); memset(a, 0, sizeof *a); float s = MIN(MIN(450 / (f->x1 - f->x0), 500 / (f->y1 - f->y0)), .85f); if (!puppet_make(&a->p, f, ph, s)) return 0;
    a->on = 1; a->id = id; a->slot = slot; a->mood = a->own = CL(f->mood, 0, NMOOD - 1); memcpy(a->stat, f->stat, sizeof a->stat); for (int i = 0; i < 4; i++) a->stat[i] = CL(a->stat[i], 0, 9);
    snprintf(a->name, sizeof a->name, "%s", f->name); a->h = 2166136261u; for (const char *c = a->name; *c; c++) a->h = (a->h ^ (uint8_t)*c) * 16777619u; a->side = slot ? -1 : 1; a->beat0 = -1; a->luck = rng_u(&R); a->wink = NOW + 3; a->next = NOW + 4; life_load(id, &a->life); return 1;
}
static void send_off(const char *say) { Actor *g = &A[1]; if (!g->on || g->act == A_EXIT) return; g->dance = 0; g->hat = 0; A[0].hat = 0; g->to = g->x; start(g, A_EXIT); song_leave(1); if (say) caption(1, say, 2.6f); A[0].to = 512; v.what = V_NONE; life_save(&g->life); }
static void gone(void) { puppet_free(&A[1].p); A[1].on = 0; A[1].act = 0; }
static int invite(void) {
    Actor *h = &A[0], *g = &A[1]; int n = keep_count(), pick = 0; if (n < 2 || (n == 2 && keep_place(h->id) < 0)) { static const char *NO[] = {"NOBODY TO INVITE. KEEP ONE MORE.", "NOBODY ELSE ON THE WALL YET."}; caption(2, SAYS(NO), 3); return 0; }
    if (g->on) gone(); song_leave(1); h->hat = 0; float best = -99; for (int i = 0; i < n; i++) { const Who *w = keep_who(i); if (!w || w->id == h->id) continue; float s = rng_f(&R, 0, 4) + .35f * life_feel(&h->life, w->id) - (w->id == v.seen ? 6 : 0); if (s > best) best = s, pick = w->id; }
    memset(&guest_ph, 0, sizeof guest_ph); int ok = pick && keep_load(pick, &guest_f, &guest_ph) && cast(g, 1, &guest_f, &guest_ph, pick); photo_free(&guest_ph); v.seen = pick; if (!ok) { nlog("  visitor %d couldn't come", pick); g->on = 0; caption(2, "THE VISITOR COULDN'T BE READ.", 3); return 0; }
    nlog("  %s comes by (they feel %+d)", g->name, life_feel(&h->life, pick)); g->x = 1290; g->to = 752; h->to = 272; h->dance = 0; h->act = A_NONE; h->life.visits++; g->life.outings++; if (!g->life.first) g->life.first = time(0); v.swapped = 0; v.next = NOW + 5; v.leave = NOW + 95 + rng_i(&R, 40);
    Tune t; tune_of(g, &t, song_bpm(&(Tune){{0}, h->mood, {0}, 0, 0})); Tune ht; tune_of(h, &ht, 0); t.bpm = song_bpm(&ht); song_enter(1, &t); song_tape(0, TAPE_IDLE);
    int feel = life_feel(&h->life, pick); if (feel >= 3) captionf(1, 3.4f, "OH GOOD. %s.", g->name); else if (feel <= -3) captionf(1, 3.4f, "OH. %s.", g->name); else captionf(1, 3.4f, "%s, VISITING.", g->name); return 1;
}
static int friendly(void) { int a = A[0].own, b = A[1].own, f = life_feel(&A[0].life, A[1].id); f += (A[0].stat[2] + A[1].stat[2] - 9) / 3 + (int)(mix(A[0].h ^ A[1].h, 5) % 5) - 2 - (a == 8) - (b == 8) + (a == 11) + (b == 11); return f; }
static void feel(int by) { life_meet(&A[0].life, A[1].id, by); life_meet(&A[1].life, A[0].id, by); }
static void begin(int what) { v.what = what; v.k = 0; v.last = what; }
static void scene(void) {       /* the two of them. k counts poses */
    Actor *h = &A[0], *g = &A[1]; if (!g->on || g->act == A_EXIT) return; if (h->act == A_EAT || h->to != h->x || g->to != g->x) return;
    if (!v.what) { if (NOW > v.leave && !g->dance) { static const char *BYE[] = {"I LEFT THE OVEN ON.", "WELL. THIS WAS SOMETHING.", "THAT'S MY TRAIN.", "I SHOULD FOLD MYSELF UP.", "SAME TIME NEXT WEEK?"}; send_off(SAYS(BYE)); return; }
        if (NOW < v.next || h->dance || h->act || g->act) return; int f = friendly(), what = v.last, i; for (i = 0; i < 6 && what == v.last; i++) { static const int NICE[] = {V_BOW, V_SWAP, V_HUG, V_WHISPER, V_DUET, V_STARE, V_SWAP}, COLD[] = {V_ROW, V_IGNORE, V_STARE, V_ROW, V_WHISPER}, SO_SO[] = {V_BOW, V_IGNORE, V_STARE, V_WHISPER, V_SWAP, V_ROW, V_DUET}; what = f > 2 ? PICK(NICE) : f < -1 ? PICK(COLD) : PICK(SO_SO); } begin(what); }
    int k = v.k++, done = 0; char b[100];
    switch (v.what) {
    case V_DUET: if (!k) { h->dance = g->dance = 1; h->beat0 = g->beat0 = -1; song_tape(0, TAPE_DANCE); song_tape(1, TAPE_DANCE); caption(2, "OH, THIS ONE.", 2.4f); } if (k > 190 && h->dance) { h->dance = g->dance = 0; song_tape(0, TAPE_IDLE); song_tape(1, TAPE_IDLE); start(h, A_BOW); start(g, A_BOW); } done = k > 215 || !h->dance; if (done) feel(1); break;
    case V_ROW: {      /* four lines that belong together, by turns */
        static const char *TALK[][4] = {{"THAT'S MY SPOT.", "I DON'T SEE A NAME ON IT.", "IT'S ON THE BACK.", "THAT SAYS 'MADE IN'."}, {"YOU STILL OWE ME A HAT.", "YOU GAVE ME THAT HAT.", "I LENT IT.", "IN A BOX? WITH A BOW?"}, {"YOU SAID EIGHT.", "I SAID ABOUT EIGHT.", "IT'S THURSDAY.", "ABOUT THURSDAY."}, {"IS THAT MY ELBOW?", "I FOUND IT.", "ON MY ARM?", "NEAR YOUR ARM."}, {"YOU SNORE.", "PAPER DOESN'T SNORE.", "IT RUSTLES.", "THEN I RUSTLE."}, {"YOU WERE A POSTCARD.", "I WAS A POSTER.", "A SMALL POSTER.", "WITH A STAMP. FINE."}, {"WHO CUT YOUR HAIR?", "WHO CUT YOUR EVERYTHING?", "SCISSORS.", "SAME ONES. SMALL WORLD."}, {"I WAS HERE FIRST.", "BY ONE PHOTO.", "ONE GOOD PHOTO.", "IT WAS BLURRY."}, {"STOP COPYING ME.", "STOP COPYING ME.", "I MEAN IT.", "I MEAN IT."}};
        static int talk; if (!k) talk = (talk + 1 + rng_i(&R, COUNT(TALK) - 1)) % COUNT(TALK);
        if (k % 32 == 0 && k < 128) { Actor *a = k / 32 & 1 ? g : h; start(a, A_CROSS); caption(a->slot, TALK[talk][k / 32], 2.5f); if (k > 60) song_hiccup(a->slot); } if (k == 130) { start(rng_p(&R, .5f) ? h : g, rng_p(&R, .5f) ? A_ARMOFF : A_PILE); static const char *END[] = {"THEY AGREE TO DISAGREE.", "NOBODY WON THAT.", "TO BE CONTINUED BY LETTER."}; caption(2, SAYS(END), 3); } done = k > 178; if (done) feel(-1); break; }
    case V_IGNORE: if (!k) { start(h, A_SULK); start(g, A_SULK); } if (k == 20) { static const char *S[] = {"NOBODY IS TALKING TO ANYBODY.", "BOTH VERY BUSY, SUDDENLY.", "SOMEBODY SHOULD SAY SOMETHING.", "A LONG, LONG SILENCE."}; caption(2, SAYS(S), 3); } done = k > 66; break;
    case V_SWAP: if (!k) { int both = h->p.has[G_HAT] && g->p.has[G_HAT]; if (!both && !(h->p.has[G_HAT] || g->p.has[G_HAT])) { begin(V_BOW); break; } start(h, A_TIPHAT); start(g, A_TIPHAT); } if (k == 10) { v.swapped = !v.swapped; h->hat = v.swapped ? &g->p : 0; g->hat = v.swapped ? &h->p : 0; ev(S_WHOOSH, 0); static const char *ON[] = {"IT SUITS YOU. SADLY.", "OH, IT'S STILL WARM.", "I'M NOT GIVING THIS BACK."}; caption(2, v.swapped ? SAYS(ON) : "FINE. HERE'S YOUR HAT.", 3); } done = k > 46; if (done) feel(1); break;
    case V_BOW: if (!k) start(h, A_BOW); if (k == 14) start(g, A_BOW); if (k == 20) { static const char *S[] = {"AFTER YOU. NO, AFTER YOU.", "DELIGHTED, I THINK.", "HAVE WE MET? WE HAVE NOW."}; caption(2, SAYS(S), 2.6f); } done = k > 50; if (done && rng_p(&R, .5f)) feel(1); break;
    case V_STARE: if (!k) { caption(2, "NOBODY BLINK.", 3); } h->look = 11; g->look = -11; h->glance = g->glance = h->wink = g->wink = h->next = g->next = NOW + 1; h->shut = g->shut = 0; if (k == 58) { int w = rng_p(&R, .5f + .05f * (h->stat[0] - g->stat[0])); Actor *a = w ? g : h; a->shut = 6; ev(S_BLINK, 0); snprintf(b, sizeof b, "%s BLINKED.", a->name); caption(2, b, 3); start(w ? h : g, A_JOY); } done = k > 96; break;
    case V_WHISPER: if (!k) start(g, A_TALK); if (k == 34) { start(h, A_NOD); static const char *S[] = {"THAT WAS ABOUT YOU.", "THEY SAID YOUR NAME.", "SOMETHING ABOUT SCISSORS.", "THEY KNOW ABOUT THE GLUE."}; caption(2, SAYS(S), 3.2f); } if (k == 50) { h->look = g->look = 0; h->looky = g->looky = 6; h->glance = g->glance = NOW + 2; } if (k == 60) start(h, A_TALK); done = k > 96; if (done && rng_p(&R, .5f)) feel(1); break;
    case V_HUG: if (!k) { start(h, A_HUG); start(g, A_HUG); } if (k == 12) { static const char *S[] = {"CAREFUL. I CREASE.", "YOU SMELL OF GLUE. IT'S NICE.", "THAT'S ENOUGH. ONE MORE."}; caption(2, SAYS(S), 3); } done = k > 44; if (done) feel(1); break;
    default: done = 1; }
    if (done) { v.what = V_NONE; v.next = NOW + rng_f(&R, 4, 10); }
}

/* ---- putting it on the page ---- */
static void pose(Actor *a) {
    Pose *q = &a->q; if (a->to != a->x) { float d = a->to - a->x, st = CL(fabsf(d) * .22f, 9, 44); if (fabsf(d) <= st) a->x = a->to; else a->x += d > 0 ? st : -st; }
    pose_rest(q, a->x, FLOOR); about(a, q); if (a->to != a->x) walk(a, q, T_);
    if (a->asleep) { float b = sinf(T_ * .13f); q->shut = 1; q->look = 0; q->looky = 7; q->j[G_HEAD].a += a->p.lim[G_HEAD] * (.75f + .1f * b) * (a->h & 256 ? 1 : -1); q->sy *= .965f + .012f * b; q->j[G_HAT].a += .16f; return; }
    if (a->dance && a->to == a->x) dancing(a, q); if (a->act == A_EAT) eating(a, q); else if (a->act && act(a, q)) { if (a->act == A_EXIT) { gone(); return; } a->act = A_NONE; }
    q->look = CL(q->look, -14, 14);
}
static void compose(Page *pg) {
    strip(); int s = 0; if (A[0].dance && A[0].beat0 > 0) s = 1 + ((int)(A[0].beat0 / 2) & 1); memcpy(pg->px, set[s].px, SW * SH * 3);
    if (A[1].on) puppet_draw(pg, &A[1].p, &A[1].q, A[1].hat); puppet_draw(pg, &A[0].p, &A[0].q, A[0].hat); if (meal.on) draw_meal(pg);
    if (A[0].asleep && zed.px) { float x, y; puppet_point(&A[0].p, &A[0].q, G_HEAD, &x, &y); for (int i = 0; i < 3; i++) { float t = fmodf(T_ / 40.f + i / 3.f, 1); scrap_at(pg, &zed, x + 70 + 90 * t + 10 * sinf(t * 9), y - 60 - 190 * t, .2f * sinf(t * 7), .35f + .55f * t); } }
    if (cap.px) { if (NOW > cap_end) scrap_free(&cap); else { cap_age++; scrap_at(pg, &cap, cap_x, cap_y + (cap_age == 1 ? -14 : 0), cap_a, cap_age == 1 ? 1.12f : 1); } }
}
void alive_table(Page *pg, int live, const char *big, const char *small) {
    finder_still(pg, live, keep_next(), keep_count(), 1, big, small); quad(pg, 163, 650, 1033, 631, 1033, 777, 158, 777, C_PAPER); const char *t = live ? "WHAT'S FOR DINNER?" : "NOTHING FRESH."; press_text(pg, 0, t, 215, 728, show_shrink(0, t, 62, 350), C_BLACK, 0);
    press_text(pg, 1, live ? "A  SERVE THIS" : "A  LEFTOVERS", 1000, 692, 26, C_RED, 2); press_text(pg, 1, "B  NOT HUNGRY", 1000, 728, 26, C_RED, 2);
    if (A[0].on) { Pose q; const Puppet *p = &A[0].p; float k = MIN(190 / p->w, 260 / p->h); pose_rest(&q, 700, 646 + p->h * k); q.sx = q.sy = k; q.looky = -8; q.j[G_HEAD].a = p->lim[G_HEAD] * .3f; float x, y; puppet_point(p, &q, G_FACE, &x, &y); if (y > 712) q.y -= y - 712; puppet_draw(pg, p, &q, 0); }
}

/* ---- coming and going ---- */
static void greet(Actor *a) {
    Life *l = &a->life; int64_t now = time(0), gap = l->last ? now - l->last : 0; a->life.outings++; if (!l->first) l->first = now; int days = (int)(gap / 86400); char b[100];
    static const char *FIRST_[] = {"SO THIS IS OUTSIDE.", "IT WAS WARMER IN THE POSTER.", "OH. I CAN MOVE.", "WHERE SHOULD I STAND?"}, *SOON[] = {"BACK ALREADY?", "DID YOU FORGET SOMETHING?", "I WAS JUST ABOUT TO SIT DOWN.", "AH. PART TWO."}, *DAY[] = {"OH. IT'S YOU.", "GOOD. SOMEBODY.", "I HAVEN'T MOVED. HONESTLY.", "DID ANYTHING HAPPEN OUT THERE?"}, *FOND[] = {"I HOPED IT WAS YOU.", "I SAVED YOU A SEAT.", "THERE YOU ARE."}, *COOL[] = {"YOU. AGAIN.", "KEEP THE FINGER TO YOURSELF.", "WE HAVE A HISTORY."};
    if (l->outings == 1) { caption(0, SAYS(FIRST_), 4); return; }
    if (gap < 0 || days > 3000) { caption(0, "WHAT YEAR IS IT?", 3.5f); return; }                                /* the Brick's clock was wrong, then or now */
    if (days >= 3) { static const char *LONG[] = {"%d DAYS. NOBODY COUNTED.", "DAY %d. STILL PAPER.", "IT'S BEEN %d DAYS. NICE HAIR."}; snprintf(b, sizeof b, PICK(LONG), days); caption(0, b, 5); if (days >= 5 && l->fond < 8) start(a, A_SULK); return; }
    if (l->outings % 10 == 0) { snprintf(b, sizeof b, "OUTING NO. %d.", l->outings); caption(0, b, 4); return; }
    if (l->last_meal && rng_p(&R, .22f)) { static const char *ATE[7] = {"STILL THINKING ABOUT THAT DARK ONE.", "THAT BRIGHT ONE KEPT ME UP.", "STILL WARM FROM THAT LAST MEAL.", "THAT COLD ONE SAT IN MY FEET.", "FOUND ANOTHER CORNER OF THAT MEAL.", "ANYTHING WITH MORE FLAVOR TODAY?", "NO MORE LEFTOVERS, PLEASE."}; caption(0, ATE[CL(l->last_meal - 1, 0, 6)], 4); return; }
    caption(0, l->fond > 5 && rng_p(&R, .6f) ? SAYS(FOND) : l->fond < -4 && rng_p(&R, .6f) ? SAYS(COOL) : gap < 7200 ? SAYS(SOON) : SAYS(DAY), 4);
}
static void stop_dance(int tired) {
    Actor *a = &A[0]; if (!a->dance) return; a->dance = 0; A[1].dance = 0; song_bend(1); song_tape(0, TAPE_IDLE); song_tape(1, TAPE_IDLE); if (v.what == V_DUET) v.what = V_NONE, feel(1);
    if (a->danced > 10) { a->life.dances++; a->life.fond = MIN(20, a->life.fond + 1); if (a->life.dances % 3 == 0 && a->life.learned < 5) { a->life.learned++; a->fresh = 1; caption(0, "I LEARNED A NEW STEP.", 3.5f); return; } if (a->life.dances % 10 == 0) { char b[60]; snprintf(b, sizeof b, "%d DANCES. WHO'S COUNTING?", a->life.dances); caption(0, b, 3.5f); return; } a->fresh = 0; }
    static const char *END[] = {"THANK YOU. THAT'S PLENTY.", "OH. MY KNEES.", "THERE WAS A SECOND VERSE.", "AND THAT WAS THAT."}, *TI[] = {"I NEED TO SIT DOWN.", "I'M ALL OUT OF DANCE."}; caption(0, tired ? SAYS(TI) : SAYS(END), 3); start(a, tired ? A_FALL : A_BOW);
}
static void start_dance(void) {
    Actor *a = &A[0]; a->dance = 1; a->beat0 = -1; a->danced = 0; a->act = A_NONE; a->luck = rng_u(&R); song_tape(0, TAPE_DANCE); char n[60]; dance_name(n, sizeof n, a->h + a->life.learned * 77); caption(A[1].on ? 2 : 0, n, 3.5f);
    if (A[1].on && A[1].act != A_EXIT) { A[1].dance = 1; A[1].beat0 = -1; A[1].act = A_NONE; song_tape(1, TAPE_DANCE); v.what = V_NONE; }
}
int alive_run(Page *pg, const Figure *f, const Photo *ph, int id) {
    pthread_mutex_lock(&mu); nline = 0; pthread_mutex_unlock(&mu); parked = 0; rng_seed(&R, (uint64_t)time(0) * 2654435761u ^ (uint64_t)id << 40 ^ (uint32_t)T_); Actor *a = &A[0]; int out = 0, leaving = 0; float saved = NOW, still = 0; static float speed; speed = 1;
    memset(&v, 0, sizeof v); clear_meal(); scrap_free(&cap); memset(poked, 0, sizeof poked); gone(); if (!cast(a, 0, f, ph, id) || !make_set(f)) { nlog("  no memory for the stage"); puppet_free(&a->p); a->on = 0; return 0; }
    if (!zed.px) scrap_make(&zed, draw_zed, 0, 60, 80, 150, 180);
    a->x = a->to = 512; start(a, A_ARRIVE); Tune t; tune_of(a, &t, 0); song_enter(0, &t); song_bend(1); int greeted = 0; float fed_until = 0, chat = NOW + 22; still = NOW; nlog("  %s: %d layers, %d outings, %d dances, fond %+d", a->name, a->p.n, a->life.outings, a->life.dances, a->life.fond);
    while (!out && !leaving) {
        int w = pressed(a->act == A_ARRIVE ? DO_LEAVE : 0); if (w) { still = NOW; if (a->asleep && w != DO_LEAVE) { a->asleep = 0; song_tape(0, TAPE_IDLE); start(a, A_WAKE); static const char *UP[] = {"I WASN'T ASLEEP.", "JUST RESTING MY EYES.", "WHO WON?", "IS IT MORNING?"}; caption(0, SAYS(UP), 3); if (w == DO_POKE) w = 0; } }
        switch (w) {
        case DO_POKE: poke(); break;
        case DO_DANCE: if (a->dance) stop_dance(0); else if (!meal.on && a->act != A_ARRIVE) start_dance(); break;
        case DO_VISITOR: if (meal.on || a->act == A_ARRIVE) break; stop_dance(0); caption(2, "KNOCK KNOCK.", 2); for (int i = 0; i < 4 && !out; i++) { T_ += 3; pose(a); compose(pg); if (i < 3) ev(S_THUD, 0); out = put(pg, 3); } if (!out) invite(); break;
        case DO_GOODBYE: if (A[1].on) { static const char *BYE[] = {"RIGHT. YES. GOODBYE.", "I WAS JUST LEAVING.", "THANKS FOR HAVING ME."}; stop_dance(0); send_off(SAYS(BYE)); } break;
        case DO_FASTER: case DO_SLOWER: if (a->dance) { speed = CL(speed * (w == DO_FASTER ? 1.0595f * 1.0595f : 1 / (1.0595f * 1.0595f)), .5f, 1.6f); song_bend(speed); } break;
        case DO_HUNGRY: {       /* somebody has gone to get the camera */
            if (meal.on || a->act == A_ARRIVE) { parked = -1; break; } stop_dance(0); parked = 1; int g = 0; while (!g && !out) { out = hold(); T_++; g = pressed(0); if (g != DO_FOOD && g != DO_LEFTOVERS && g != DO_NOFOOD && g != DO_LEAVE) g = 0; } parked = 0; still = NOW; if (out) break; if (g == DO_LEAVE) { leaving = 1; break; }
            if (g == DO_NOFOOD) { caption(0, "WASN'T HUNGRY ANYWAY.", 3); break; } static Photo m; memset(&m, 0, sizeof m); int ok = g == DO_FOOD ? stage_meal(&m) : photo_make(&m, ph->rgb, ph->w, ph->h); if (ok) serve(&m, g == DO_LEFTOVERS); photo_free(&m); fed_until = NOW + 240; break; }
        case DO_LEAVE: leaving = 1; break; }
        if (out || leaving) break;
        if (a->mood != a->own && NOW > fed_until && !a->dance && !meal.on) { a->mood = a->own; tune_of(a, &t, 0); song_enter(0, &t); caption(0, "THAT MEAL HAS WORN OFF.", 3); }
        if (!greeted && !a->act) { greeted = 1; greet(a); a->next = NOW + 5; }
        if (a->dance && a->danced > 240) stop_dance(1);
        if (!a->asleep && !A[1].on && !a->dance && !meal.on && !a->act && NOW - still > 100) { a->asleep = 1; song_tape(0, TAPE_SLEEP); nlog("  asleep"); }
        if (!a->asleep) clockwork(a); if (A[1].on) clockwork(&A[1]); scene();
        if (greeted && !a->asleep && !cap.px && !a->act && !a->dance && !meal.on && !v.what && NOW > chat) { chat = NOW + rng_f(&R, 28, 60); if (NOW - cap_end > 7) speak(A[1].on && A[1].act != A_EXIT && !A[1].act && rng_p(&R, .5f) ? 1 : 0, 0, 4); }
        /* standing still is done at six poses a second, sleeping at three: easier on the eye, and on the battery */
        int busy = a->dance || a->act || meal.on || A[1].on || a->x != a->to || cap_age == 1 || (cap.px && cap_age < 2); int each = busy ? 1 : a->asleep ? 4 : 2; if (T_ % each == 0) { pose(a); if (A[1].on) pose(&A[1]); compose(pg); out = put(pg, 1); } else out = hold();
        T_++; if (NOW - saved > 60) { saved = NOW; a->life.last = time(0); life_save(&a->life); if (A[1].on) life_save(&A[1].life); }
        if (T_ > 1 << 22) { T_ -= 1 << 22; still = saved = cap_end = a->next = a->wink = a->glance = A[1].next = A[1].wink = A[1].glance = v.next = v.leave = fed_until = chat = NOW; memset(poked, 0, sizeof poked); } }
    song_leave(0); song_leave(1); song_bend(1); a->life.last = time(0); life_save(&a->life); if (A[1].on) { A[1].life.last = time(0); life_save(&A[1].life); }
    if (leaving && !out) { ev(S_WHOOSH, 0); a->act = A_NONE; a->dance = 0; scrap_free(&cap); for (int i = 0; i < 4 && !out; i++) { for (int s = 0; s < 2; s++) if (A[s].on) { pose(&A[s]); A[s].q.sy *= 1 - i * .3f; } compose(pg); if (i == 3) ev(S_SLAP, 0); out = put(pg, i == 3 ? 3 : 1); T_++; } }
    clear_meal(); scrap_free(&cap); gone(); puppet_free(&a->p); a->on = 0; parked = 0; return 1;
}
