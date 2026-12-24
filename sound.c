/* CUT-UP - the sounds (see sound.h). Everything is made once at the start, then only mixed. */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "cut.h"
#include "sound.h"
#include "song.h"
#include "log.h"

#define TAU 6.2831853f
#define VOICES 28
#define NOTES 24

typedef struct { float *d; int n; int ready; } Snd;     /* ready is set last */
enum { V_SNIP = 0, V_SLAP = 4, V_SLAP2, V_SLAP3, V_THUD, V_WHOOSH, V_ROLL, V_TICK, V_TK300 = V_TICK + 5, V_TK420, V_TK600, V_TK840, V_TK1150, V_TK1500, V_TK1900, V_NOTE, V_COUNT = V_NOTE + NOTES };
static Snd snd[V_COUNT];
static const struct { float f, dec, br; } NOTE[NOTES] = {
    {82.41f, 1.1f, .5f}, {110, 1.1f, .5f}, {73.42f, 1.1f, .5f},                                             /* 0: thuds */
    {110, .9f, .5f}, {220, .9f, .5f}, {293.66f, .9f, .5f}, {329.63f, .9f, .5f}, {246.94f, .9f, .5f}, {440, .9f, .5f},   /* 3: landings: open fifths, nothing sweet about it */
    {220, .4f, .3f}, {440, .4f, .3f}, {587.33f, .4f, .3f}, {659.26f, .4f, .3f}, {493.88f, .4f, .3f}, {880, .4f, .3f},   /* 9: the same an octave up, short */
    {246.94f, .6f, .5f}, {293.66f, .6f, .5f}, {329.63f, .6f, .5f}, {440, .6f, .5f},                         /* 15: numbers */
    {55, 1.6f, .5f}, {82.41f, 1.4f, .5f} };                                                                  /* 19: the stamp */
#define NNOTE 21

static int SR = 44100, going;
static float sine[4097];
static pthread_t maker; static int made;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static struct { const Snd *s; int at, wait; float l, r; } v[VOICES];
static int bed_on; static float bed; static double bp[4], lfo, wow;
static float *room; static int roomn, roomat, tap[3];
static uint32_t hiss = 7;

static float sn(double t) { t -= floor(t); double x = t * 4096; int i = (int)x; float f = (float)(x - i); return sine[i] + (sine[i + 1] - sine[i]) * f; }  /* t in turns */

/* everything below 'a' and above 'b' taken away from noise */
typedef struct { float b0, b1, b2, a1, a2, x1, x2, y1, y2; } Biq;
static Biq biq(int high, float f) { float w = TAU * f / SR, c = cosf(w), al = sinf(w) / 1.41421f, a0 = 1 + al; Biq q; memset(&q, 0, sizeof q); if (high) { q.b0 = q.b2 = (1 + c) / 2 / a0; q.b1 = -(1 + c) / a0; } else { q.b0 = q.b2 = (1 - c) / 2 / a0; q.b1 = (1 - c) / a0; } q.a1 = -2 * c / a0; q.a2 = (1 - al) / a0; return q; }
static float run(Biq *q, float x) { float y = q->b0 * x + q->b1 * q->x1 + q->b2 * q->x2 - q->a1 * q->y1 - q->a2 * q->y2; q->x2 = q->x1; q->x1 = x; q->y2 = q->y1; q->y1 = y; return y; }
static Rng R;
static void noise(float *o, int n, float a, float b, float t, float g) { float top = SR * .45f; Biq h = biq(1, a), l = biq(0, b > top ? top : b); float e = 1, k = t > 0 ? expf(-1.f / (SR * t)) : 1; for (int i = 0; i < n; i++) { o[i] += run(&l, run(&h, rng_n(&R))) * e * g; e *= k; } }

static float *room_for(int id, float s) { snd[id].n = (int)(s * SR); return snd[id].d = calloc(snd[id].n, sizeof(float)); }
static void done(int id) { __atomic_store_n(&snd[id].ready, 1, __ATOMIC_RELEASE); }

static void tick_(int id, float f) { float *o = room_for(id, .09f); if (!o) return; for (int i = 0; i < snd[id].n; i++) o[i] = sn((double)f * i / SR) * expf(-i / (SR * .014f)) * .45f; noise(o, snd[id].n, 900, 6000, .006f, .3f); done(id); }
static void slap_(int id, float f) { float *o = room_for(id, .25f); if (!o) return; noise(o, snd[id].n, 150, 3800, .022f, .55f); for (int i = 0; i < snd[id].n; i++) { double t = (double)i / SR; o[i] += .7f * sn(f * t - 90 * t * t) * expf(-(float)t / .05f); } done(id); }
/* a note off an old tape: slightly bent, dull */
static void note_(int id, float f, float dec, float br) {
    float *o = room_for(id, 2.4f); if (!o) return; double ph = 0, w0 = rng_f(&R, 0, 1); int n = snd[id].n; float amp[7], fall[7], up[7];
    for (int k = 0; k < 7; k++) amp[k] = powf(br, k) / (k + 1), fall[k] = expf(-(1.2f + k * 1.6f) / dec / SR), up[k] = (k + 1) * (1 + .0004f * k * k);
    for (int i = 0; i < n; i++) { double t = (double)i / SR; ph += f * (1 + .0025 * sn(4.3 * t + w0) + .0015 * sn(.7 * t)) / SR; float x = 0; for (int k = 0; k < 7; k++) x += amp[k] * sn(up[k] * ph), amp[k] *= fall[k]; float in = (float)t / .004f, out = (n - i) / (SR * .02f); o[i] = x * (in < 1 ? in : 1) * (out < 1 ? out : 1); }
    done(id);
}
static void *make_all(void *a) {
    (void)a; rng_seed(&R, 3);
    for (int q = 0; q < 4 && going; q++) { float *o = room_for(V_SNIP + q, .16f); if (!o) continue; int k = (int)(.045f * SR), n = (int)(.09f * SR); float f = rng_f(&R, 4800, 5600); noise(o, (int)(.05f * SR), 2500, 9000, .006f, .6f); noise(o + k, n, 3500, 12000, .012f, 1); for (int i = 0; i < n; i++) o[k + i] += .25f * sn((double)f * i / SR) * expf(-i / (SR * .02f)); for (int i = 0; i < snd[V_SNIP + q].n; i++) o[i] *= .33f; done(V_SNIP + q); }
    slap_(V_SLAP, 120); slap_(V_SLAP2, 150); slap_(V_SLAP3, 90);
    float *o = room_for(V_THUD, .6f); if (o) { noise(o, snd[V_THUD].n, 200, 2500, .02f, .5f); for (int i = 0; i < snd[V_THUD].n; i++) { double t = (double)i / SR; o[i] += sn(48 * t + 3.2 * (1 - exp(-t * 28))) * expf(-(float)t / .16f); } done(V_THUD); }
    o = room_for(V_WHOOSH, .55f); if (o) { noise(o, snd[V_WHOOSH].n, 500, 4200, 0, .13f); for (int i = 0; i < snd[V_WHOOSH].n; i++) { float s = sinf(3.14159f * i / snd[V_WHOOSH].n); o[i] *= s * s; } done(V_WHOOSH); }
    o = room_for(V_ROLL, 1.05f); if (o) { noise(o, snd[V_ROLL].n, 120, 1500, 0, 1); for (int i = 0; i < snd[V_ROLL].n; i++) o[i] *= (.6f + .4f * sn(11. * i / SR)) * sinf(3.14159f * i / snd[V_ROLL].n); done(V_ROLL); }
    for (int i = 0; i < 5; i++) tick_(V_TICK + i, 700 + i * 100);
    static const float TF[] = {300, 420, 600, 840, 1150, 1500, 1900}; for (int i = 0; i < 7; i++) tick_(V_TK300 + i, TF[i]);
    for (int i = 0; i < NNOTE && going; i++) note_(V_NOTE + i, NOTE[i].f, NOTE[i].dec, NOTE[i].br);
    nlog("sounds: ready"); return 0;
}
void sound_make(int rate) {
    if (made) return;
    SR = rate; song_rate(rate); for (int i = 0; i <= 4096; i++) sine[i] = sinf(TAU * i / 4096);
    static const float MS[3] = {.037f, .061f, .097f}; for (int i = 0; i < 3; i++) tap[i] = (int)(MS[i] * SR); roomn = tap[2] + 1; float *r = calloc((size_t)roomn * 2, sizeof(float)); pthread_mutex_lock(&mu); room = r; pthread_mutex_unlock(&mu);
    going = 1; made = pthread_create(&maker, 0, make_all, 0) == 0; if (!made) nlog("sounds: couldn't be made, going on in silence");
}
void sound_stop(void) { song_stop(); if (!made) return; going = 0; pthread_join(maker, 0); made = 0; }

static void add(int id, float t, float g, float pan) {
    const Snd *s = &snd[id]; if (!__atomic_load_n(&s->ready, __ATOMIC_ACQUIRE)) return; int k = -1, old = 0;
    for (int i = 0; i < VOICES; i++) { if (!v[i].s) { k = i; break; } if (v[i].at > old) old = v[i].at, k = i; }      /* all busy: the oldest gives way */
    if (k < 0) return;
    v[k].s = s; v[k].at = 0; v[k].wait = (int)(t * SR); v[k].l = g * (pan > 0 ? 1 - pan : 1); v[k].r = g * (pan < 0 ? 1 + pan : 1);
}
void sound_play(int kind, int p) {
    static int turn; if (p < 0) p = -p;
    pthread_mutex_lock(&mu); turn++;
    switch (kind) {
    case S_SNIP: add(V_SNIP + turn % 4, 0, .9f, -.3f); break;
    case S_SLAP: add(V_SLAP, 0, .75f, 0); break;
    case S_THUD: add(V_THUD, 0, .8f, 0); add(V_NOTE + p % 3, 0, .35f, 0); break;
    case S_LAND: add(V_SLAP2, 0, .65f, .3f); add(V_NOTE + 3 + p % 6, 0, .42f, .15f); add(V_NOTE + 9 + p % 6, .25f, .12f, -.4f); break;
    case S_WHOOSH: add(V_WHOOSH, 0, 1, 0); break;
    case S_TICK: add(V_TICK + turn * 3 % 5, 0, .7f, .2f); break;
    case S_POP: add(V_TK420, 0, .9f, 0); add(V_TK840, 0, .9f, 0); break;
    case S_BLINK: add(V_TK1500, 0, .35f, 0); add(V_TK1150, .09f, .3f, 0); break;
    case S_CLICK: add(V_TK1900, 0, .9f, 0); add(V_SLAP, .05f, .4f, 0); add(V_SNIP + turn % 4, .09f, .6f, 0); break;
    case S_ROLL: add(V_ROLL, 0, .22f, 0); break;
    case S_NUM: add(V_TK600, 0, .8f, 0); add(V_NOTE + 15 + p % 4, 0, .34f, -.2f + .15f * (p % 4)); break;
    case S_STAMP: add(V_THUD, 0, 1, 0); add(V_SLAP3, 0, .8f, 0); add(V_NOTE + 19, 0, .6f, 0); add(V_NOTE + 20, 0, .35f, 0); break;
    }
    pthread_mutex_unlock(&mu);
}
void sound_bed(int on) { pthread_mutex_lock(&mu); bed_on = on; pthread_mutex_unlock(&mu); }

void sound_mix(int16_t *out, int frames) {
    static const float BF[4] = {55, 82.5f, 110.3f, 164.6f}, BA[4] = {.5f, .33f, .2f, .07f}; static float hz;
    pthread_mutex_lock(&mu);
    while (frames > 0) {
        float L[256], Q[256]; int n = frames > 256 ? 256 : frames; memset(L, 0, sizeof L); memset(Q, 0, sizeof Q);
        for (int k = 0; k < VOICES; k++) { if (!v[k].s) continue; int i = 0; if (v[k].wait) { i = v[k].wait < n ? v[k].wait : n; v[k].wait -= i; } const Snd *s = v[k].s; int m = s->n - v[k].at; if (m > n - i) m = n - i; const float *d = s->d + v[k].at; for (int j = 0; j < m; j++) L[i + j] += d[j] * v[k].l, Q[i + j] += d[j] * v[k].r; v[k].at += m; if (v[k].at >= s->n) v[k].s = 0; }
        if (bed_on || bed > .001f) for (int i = 0; i < n; i++) { bed += ((bed_on ? 1.f : 0.f) - bed) * (1.f / (SR * .9f)); double w = 1 + .003 * sn(wow); wow += .45 / SR; lfo += .11 / SR; float x = 0; for (int k = 0; k < 4; k++) { bp[k] += BF[k] * w / SR; if (bp[k] > 1) bp[k] -= 1; x += BA[k] * sn(bp[k]); } hiss = hiss * 1664525u + 1013904223u; hz += ((int32_t)hiss / 2147483648.f - hz) * .5f; x = (x * (.6f + .4f * sn(lfo)) * .085f + hz * .006f) * bed; L[i] += x; Q[i] += x; }
        song_mix(L, Q, n);
        if (wow > 1) wow -= 1;
        if (lfo > 1) lfo -= 1;
        for (int i = 0; i < n; i++) {
            float l = L[i], r = Q[i];
            if (room) { static const float A[3] = {.16f, .11f, .07f}; room[roomat * 2] = l; room[roomat * 2 + 1] = r; for (int k = 0; k < 3; k++) { int a = roomat - tap[k]; if (a < 0) a += roomn; l += A[k] * room[a * 2 + 1]; r += A[k] * room[a * 2]; } if (++roomat >= roomn) roomat = 0; }
            *out++ = (int16_t)(tanhf(l * 1.15f) * 27000); *out++ = (int16_t)(tanhf(r * 1.15f) * 27000);
        }
        frames -= n;
    }
    pthread_mutex_unlock(&mu);
}
