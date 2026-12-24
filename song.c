/* CUT-UP - everybody's own music (see song.h) */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "cut.h"
#include "song.h"
#include "log.h"
#define TAU 6.2831853f
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define CL(x,a,b) MIN(MAX(x,a),b)
#define PARTS 5

/* a reel: the tune and the paper drums, side by side, going round */
typedef struct { int16_t *tune, *drum; int n, steps; float step; } Reel;       /* step: samples in one */
typedef struct {
    Reel r, nx; int swap, on;                       /* nx waits until the old one has faded */
    float gain, speed, want, lp[2], drums; int how;
    double at, beat; int slips; double wow, flut;
    struct { int kind, left, len; double from; } odd;       /* reverse, stutter, sag, hole */
    struct { int left, len, wait, n; double at; float sp; } say;
    float ph[PARTS][2], root, amp[PARTS], lfo[PARTS], bright, wob, loud, crackle, air; float nxroot, nxamp[PARTS], nxbright, nxwob, nxloud, nxcrackle, nxair;
    float dlp; int next_odd;
} Voice;
static Voice vo[2]; static int SR = 44100; static float bend = 1, bend_now = 1; static uint32_t hs = 99;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static pthread_t th; static int up, quit, todo[2]; static Tune order[2];
static Reel trash[4]; static int ntrash;
static float sine[2049]; static int sine_ok;
static void sines(void) { if (sine_ok) return; for (int i = 0; i <= 2048; i++) sine[i] = sinf(TAU * i / 2048); sine_ok = 1; }
static inline float sn(float t) { t -= (int)t; if (t < 0) t += 1; float x = t * 2048; int i = (int)x; return sine[i] + (sine[i + 1] - sine[i]) * (x - i); }     /* t in turns, small */
static uint32_t chance(void) { hs = hs * 1664525u + 1013904223u; return hs >> 8; }
static float ch(float a, float b) { return a + (b - a) * (chance() & 0xffff) / 65536.f; }

/* ---- what each mood knows ---- pure intervals over one shared A */
static const struct { int n; float r[6]; float bpm; } MODE[14] = {
    {5, {1, 6/5.f, 4/3.f, 3/2.f, 9/5.f}, 54}, {6, {1, 9/8.f, 5/4.f, 45/32.f, 3/2.f, 27/16.f}, 76}, {5, {1, 16/15.f, 6/5.f, 3/2.f, 8/5.f}, 100}, {5, {1, 9/8.f, 5/4.f, 3/2.f, 5/3.f}, 84},
    {5, {1, 16/15.f, 4/3.f, 3/2.f, 9/5.f}, 66}, {5, {1, 5/4.f, 4/3.f, 3/2.f, 15/8.f}, 72}, {3, {1, 9/8.f, 3/2.f}, 58}, {5, {1, 9/8.f, 5/4.f, 3/2.f, 15/8.f}, 80},
    {5, {1, 6/5.f, 7/5.f, 3/2.f, 7/4.f}, 104}, {6, {1, 9/8.f, 5/4.f, 11/8.f, 3/2.f, 7/4.f}, 60}, {5, {1, 9/8.f, 6/5.f, 3/2.f, 8/5.f}, 62}, {6, {1, 9/8.f, 5/4.f, 3/2.f, 5/3.f, 15/8.f}, 64}, {5, {1, 9/8.f, 4/3.f, 3/2.f, 16/9.f}, 70}, {4, {1, 9/8.f, 3/2.f, 5/3.f}, 50}};
static uint32_t hash(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
float song_bpm(const Tune *t) { if (t->bpm > 0) return t->bpm; int m = CL(t->mood, 0, 13); return MODE[m].bpm + (int)(hash(t->name) >> 9) % 9 - 4; }

/* ---- one note into a loop; what's left over at the end comes round again ---- */
static void note(float *o, int n, double at, float f, float dur, int kind, float amp, float dark, Rng *R) {
    int len = (int)(dur * SR), i0 = (int)at; float p[6], a[6], k[6], u[6]; int np = 5; float w = rng_f(R, 0, 1), vib = kind == 4 ? .004f : .0018f, att = kind == 1 ? .22f : kind == 4 ? .12f : .004f;
    static const float UP[5][6] = {{1, 2.0016f, 3.004f, 4.01f, 5.02f, 6}, {1, 2, 3, 4, 6, 8}, {1, 2.76f, 5.4f, 8.93f, 2, 3}, {1, 3, 5, 7, 2, 9}, {1, 2, 3, 4, 5, 6}}, AM[5][6] = {{1, .42f, .2f, .1f, .05f, 0}, {1, .5f, .3f, .12f, .1f, 0}, {1, .3f, .12f, .04f, .2f, 0}, {.8f, .42f, .22f, .1f, .12f, 0}, {1, .75f, .32f, .1f, .05f, 0}};
    for (int q = 0; q < np; q++) { p[q] = rng_f(R, 0, 1); u[q] = UP[kind][q] * f / SR; a[q] = AM[kind][q] * powf(dark, q); if (u[q] > .4f) a[q] = 0; float fall = kind == 1 || kind == 4 ? .8f + q * .3f : kind == 2 ? 4 + q * 5 : kind == 3 ? 1.5f + q * .5f : 2 + q * 1.8f; k[q] = expf(-fall / dur / SR); }
    for (int i = 0; i < len; i++) { float t = (float)i / SR, in = t < att ? t / att : 1, out = i > len - 2200 ? (len - i) / 2200.f : 1, v = 1 + vib * sn(4.7f * t + w), x = 0; for (int q = 0; q < np; q++) { p[q] += u[q] * v; if (p[q] > 1) p[q] -= 1; x += a[q] * sn(p[q]); a[q] *= k[q]; } if (kind == 3) x *= .75f + .25f * sn(5.3f * t + w); o[(i0 + i) % n] += x * in * out * amp; }
}
static void hit(float *o, int n, double at, int kind, float amp, Rng *R) {      /* a stomp, a slap, a snip */
    int i0 = (int)at, len = (int)(SR * (kind ? kind == 1 ? .16f : .07f : .4f)); float y1 = 0, y2 = 0, lo = kind == 1 ? .32f : .75f; double p = 0;
    for (int i = 0; i < len; i++) { float t = (float)i / SR, x; float z = rng_f(R, -1, 1); y1 += (z - y1) * lo; y2 += (y1 - y2) * (kind == 1 ? .06f : .4f); float hp = y1 - y2; if (!kind) { p += (46 + 74 * expf(-t * 34)) / SR; x = sinf(TAU * (float)p) * expf(-t / .13f) + hp * .25f * expf(-t / .012f); } else x = hp * expf(-t / (kind == 1 ? .028f : .011f)) * (kind == 1 ? 1.3f : 1); o[(i0 + i) % n] += x * amp; }
}

/* ---- the tune ---- */
static int compose(Voice *v, const Tune *t) {
    int m = CL(t->mood, 0, 13), S[4]; for (int i = 0; i < 4; i++) S[i] = CL(t->stat[i], 0, 9); const int nerve = S[0], volume = S[1], manners = S[2], weight = S[3];
    uint32_t h = hash(t->name); Rng R; rng_seed(&R, h); static const int LEN[] = {16, 16, 12, 14, 16, 10, 16, 12}; Reel r; memset(&r, 0, sizeof r);
    r.steps = manners > 6 ? 16 : LEN[h >> 5 & 7]; r.step = SR * 30 / song_bpm(t); r.n = (int)(r.steps * r.step); if (r.n < 1000 || r.n > SR * 20) return 0;
    float *o = calloc((size_t)r.n * 2, sizeof(float)), *d = o + r.n; r.tune = malloc((size_t)r.n * 2 * sizeof(int16_t)); if (!o || !r.tune) { free(o); free(r.tune); return 0; } r.drum = r.tune + r.n;
    /* letters are notes, vowels hold on, gaps are gaps. The same name is always the same tune */
    char L[48]; int nl = 0; for (const char *c = t->name; *c && nl < 47; c++) L[nl++] = *c >= 'A' && *c <= 'Z' ? *c : ' '; if (!nl) L[nl++] = 'M';
    int kind = (int)(h >> 11) % 5, oct = weight > 6 ? 1 : weight > 3 ? 2 : 2 + (int)(h >> 3 & 1), n = MODE[m].n, last = -99; float dark = CL(.55f + .04f * nerve, .5f, .95f), rest = .10f + .045f * manners, base = 55.f * (1 << oct);
    for (int s = 0; s < r.steps; s++) { char c = L[s % nl]; int vowel = strchr("AEIOUY", c) != 0; float q = rng_f(&R, 0, 1); if (c == ' ' || (s && q < rest * (vowel ? .6f : 1.3f))) continue;
        int g = (c - 'A') * (n * 2 - 1) / 25; if (g == last) g = (g + 2) % (n * 2); last = g; float f = base * MODE[m].r[g % n] * (g / n ? 2 : 1), a = (vowel ? .9f : .62f) * rng_f(&R, .8f, 1.1f), late = manners < 4 ? rng_f(&R, -.12f, .18f) : rng_f(&R, 0, .03f);
        double at = (s + late + 1) * r.step; note(o, r.n, fmod(at - r.step + r.n, r.n), f, vowel ? 2.6f : 1.3f, kind, a, dark, &R);
        if (volume > 5 && rng_p(&R, .35f)) note(o, r.n, fmod(at + r.step * 2, r.n), f * 2, 1, 2, a * .22f, .7f, &R);
        if (manners < 3 && rng_p(&R, .22f)) note(o, r.n, fmod(at - r.step * .5f, r.n), f * 1.06f, .5f, kind, a * .4f, dark, &R); }       /* interrupts */
    if (weight > 4) for (int s = 0; s < r.steps; s += r.steps / 2) note(o, r.n, s * r.step, 55 * (s ? 1.5f : 1), 3.2f, 1, .5f + .05f * weight, .5f, &R);
    /* paper drums: stomps on the beat, slaps against it, snips in between, spread as evenly as they'll go */
    int ks = 2 + weight / 3 + (m == 8), kc = 2 + nerve / 2 + volume / 3, off = 1 + (int)(h >> 17) % 3;
    for (int s = 0; s < r.steps; s++) { if (s * ks % r.steps < ks) hit(d, r.n, s * r.step, 0, .5f + .05f * weight, &R); if (s % 4 == 2) hit(d, r.n, s * r.step, 1, .34f + .02f * volume, &R); if ((s + off) * kc % r.steps < kc) hit(d, r.n, (s + (manners < 4 && s & 1 ? .16f : 0)) * r.step, 2, .16f + .012f * volume, &R); }
    /* an echo that goes round with the tape: three steps late, duller each time */
    int back = (int)(r.step * 3) % r.n; float fb = .3f + .02f * (9 - manners), y = 0; for (int turn = 0; turn < 2; turn++) for (int i = 0; i < r.n; i++) { float e = o[(i - back + r.n) % r.n]; y += (e - y) * .22f; if (!turn) o[i] += y * fb * .5f; else o[i] = o[i] * .92f + y * fb * .35f; }
    double e = 0, pk = 0; for (int i = 0; i < r.n; i++) { e += o[i] * o[i]; pk = fmax(pk, fabsf(o[i])); } float g = (float)(.17 / (sqrt(e / r.n) + 1e-6)); if (g * pk > 1.6f) g = 1.6f / pk;
    for (int i = 0; i < r.n; i++) r.tune[i] = (int16_t)(tanhf(o[i] * g) * 32000), r.drum[i] = (int16_t)(tanhf(d[i]) * 32000);
    free(o);
    static const float ROOT[10] = {165, 165, 146.667f, 110, 110, 82.5f, 82.5f, 73.333f, 55, 55};
    v->nx = r; v->nxroot = ROOT[weight]; v->nxwob = .0008f + .0011f * (9 - nerve); v->nxloud = .62f + .045f * volume; v->nxcrackle = manners < 5 ? (5 - manners) * .3f : 0; v->nxbright = .25f + .06f * nerve + (m == 8 || m == 2 ? .2f : 0); v->nxair = m == 9 || m == 13 || m == 11 ? 1.4f : 1;
    static const float A0[PARTS] = {1, .55f, .42f, .22f, .12f}; for (int i = 0; i < PARTS; i++) v->nxamp[i] = A0[i] * rng_f(&R, .6f, 1.2f) * (i > 2 && weight > 6 ? .5f : 1);
    return 1;
}
static void *composer(void *a) {
    (void)a; pthread_mutex_lock(&mu);
    for (;;) {
        while (!quit && !todo[0] && !todo[1] && !ntrash) pthread_cond_wait(&cv, &mu);
        while (ntrash) { Reel r = trash[--ntrash]; pthread_mutex_unlock(&mu); free(r.tune); pthread_mutex_lock(&mu); }
        if (quit) break;
        int s = todo[0] ? 0 : todo[1] ? 1 : -1; if (s < 0) continue;
        Tune t = order[s]; todo[s] = 0; pthread_mutex_unlock(&mu); Voice *v = calloc(1, sizeof *v); int ok = v && compose(v, &t); pthread_mutex_lock(&mu);
        if (!ok) nlog("music: no memory for %s", t.name);
        else if (todo[s] || !vo[s].on) free(v->nx.tune);            /* somebody else already */
        else { Voice *w = &vo[s]; if (w->swap) free(w->nx.tune); w->nx = v->nx; w->nxroot = v->nxroot; memcpy(w->nxamp, v->nxamp, sizeof w->nxamp); w->nxwob = v->nxwob; w->nxloud = v->nxloud; w->nxcrackle = v->nxcrackle; w->nxbright = v->nxbright; w->nxair = v->nxair; w->swap = 1; }
        free(v); }
    pthread_mutex_unlock(&mu); return 0;
}
void song_rate(int r) { SR = r; sines(); }
void song_enter(int s, const Tune *t) {
    sines(); pthread_mutex_lock(&mu); if (!up) { quit = 0; up = pthread_create(&th, 0, composer, 0) == 0; if (!up) nlog("music: couldn't start, going on without"); }
    if (up) { if (!vo[s].on) { vo[s].how = TAPE_IDLE; vo[s].beat = 0; } vo[s].on = 1; order[s] = *t; todo[s] = 1; pthread_cond_signal(&cv); } pthread_mutex_unlock(&mu);
}
void song_leave(int s) { pthread_mutex_lock(&mu); vo[s].on = 0; vo[s].how = TAPE_STOP; todo[s] = 0; pthread_mutex_unlock(&mu); }
void song_tape(int s, int how) { pthread_mutex_lock(&mu); if (vo[s].on) vo[s].how = how; pthread_mutex_unlock(&mu); }
void song_bend(float k) { pthread_mutex_lock(&mu); bend = CL(k, .25f, 2.f); pthread_mutex_unlock(&mu); }
void song_say(int s, int n) { pthread_mutex_lock(&mu); Voice *v = &vo[s]; if (v->r.n) { v->say.n = CL(n, 1, 9); v->say.wait = v->say.left = 0; } pthread_mutex_unlock(&mu); }
static void slip(Voice *v, int kind) { if (!v->r.n || v->odd.left) return; float st = v->r.step / MAX(v->speed, .2f); v->odd.kind = kind; v->odd.from = v->at; v->odd.len = v->odd.left = (int)(st * (kind == 1 ? 2 : kind == 0 ? 2 + chance() % 3 : kind == 2 ? 3 : 1)); v->slips++; }
void song_hiccup(int s) { pthread_mutex_lock(&mu); slip(&vo[s], (int)(chance() % 3)); pthread_mutex_unlock(&mu); }
int song_beat(int s, double *beat, int *slips) { pthread_mutex_lock(&mu); int ok = vo[s].r.n && vo[s].on && !vo[s].swap; *beat = vo[s].beat; *slips = vo[s].slips; pthread_mutex_unlock(&mu); return ok; }
void song_stop(void) { pthread_mutex_lock(&mu); quit = 1; pthread_cond_signal(&cv); pthread_mutex_unlock(&mu); if (up) pthread_join(th, 0); up = 0; pthread_mutex_lock(&mu); for (int i = 0; i < 2; i++) { free(vo[i].r.tune); if (vo[i].swap) free(vo[i].nx.tune); memset(&vo[i], 0, sizeof vo[i]); todo[i] = 0; } pthread_mutex_unlock(&mu); }

/* ---- playing ---- */
static inline float head(const int16_t *d, int n, double at) { int i = (int)at; float f = (float)(at - i); int j = i + 1 >= n ? 0 : i + 1; return (d[i] + (d[j] - d[i]) * f) * (1 / 32768.f); }
static inline double wrap(double x, int n) { if (x >= n || x < 0) { x = fmod(x, n); if (x < 0) x += n; } return x; }
static void one(Voice *v, float *L, float *Q, int n, float pan) {
    static const float SPEED[4] = {0, .25f, .5f, 1}, MULT[PARTS] = {1, 2, 3, 4, 6}, RATE[PARTS] = {.071f, .053f, .089f, .117f, .041f};
    float full = v->on && !v->swap ? 1 : 0; if (!v->r.n && !v->swap) return;
    if (v->swap && (!v->r.n || v->gain < .004f)) {
        if (v->r.n) { if (ntrash == 4) return; trash[ntrash++] = v->r; pthread_cond_signal(&cv); }
        v->r = v->nx; memset(&v->nx, 0, sizeof v->nx); v->swap = 0; v->at = 0; v->root = v->nxroot; memcpy(v->amp, v->nxamp, sizeof v->amp); v->wob = v->nxwob; v->loud = v->nxloud; v->crackle = v->nxcrackle; v->bright = v->nxbright; v->air = v->nxair; v->odd.left = 0; v->say.n = v->say.left = 0; v->next_odd = SR * 6; v->speed = MIN(v->speed, .5f); full = v->on; }
    if (!v->on && !v->swap && v->gain < .0008f) { if (ntrash < 4) { trash[ntrash++] = v->r; memset(&v->r, 0, sizeof v->r); pthread_cond_signal(&cv); } return; }
    const Reel *r = &v->r; const int dance = v->how == TAPE_DANCE; v->want = SPEED[v->how] * (v->how >= TAPE_IDLE ? bend_now : 1);
    const float slew = 1.f / (SR * (v->how == TAPE_STOP ? .35f : dance ? .28f : .9f)), gs = 1.f / (SR * (full > 0 ? .5f : v->swap ? .1f : .3f)), cut = v->how == TAPE_SLEEP ? .05f : dance ? .3f + .35f * v->bright : .10f + .12f * v->bright, tl = (dance ? .80f : v->how == TAPE_SLEEP ? .24f : .34f) * v->loud, dl = (dance ? .060f : .070f) * v->air * (.8f + .3f * v->loud); const float pl = pan > 0 ? 1 - pan : 1, pr = pan < 0 ? 1 + pan : 1;
    if (v->how >= TAPE_IDLE && v->on && (v->next_odd -= n) < 0) { v->next_odd = (int)(SR * ch(dance ? 5 : 9, dance ? 16 : 26)); slip(v, (int)(chance() % 4)); }       /* happy accidents */
    const float hz = v->root / SR, det = .11f / SR, cr = v->crackle * n / SR; int pop = v->crackle > 0 && ch(0, 1) < cr ? (int)(chance() % n) : -1; float pa = ch(.05f, .16f);
    for (int i = 0; i < n; i++) {
        v->gain += (full - v->gain) * gs; v->speed += (v->want - v->speed) * slew; v->drums += ((dance ? 1.f : 0.f) - v->drums) * (1.f / (SR * .12f));
        v->wow += .57 / SR; if (v->wow > 1) v->wow -= 1; v->flut += 6.3 / SR; if (v->flut > 1) v->flut -= 1;
        float w = 1 + v->wob * (sn((float)v->wow) + .35f * sn((float)v->flut)), sp = v->speed * w, x, d = 0, env = 1; v->at += sp; if (v->at >= r->n) v->at -= r->n; v->beat += v->speed / (r->step * 2); double at = v->at;
        if (v->odd.left) { int k = v->odd.len - v->odd.left--; double go = k * (double)sp; env = MIN(1, MIN(k, v->odd.left) / 200.f); if (v->odd.kind == 0) at = wrap(v->odd.from - go, r->n); else if (v->odd.kind == 1) at = wrap(v->odd.from + fmod(go, r->step * .5), r->n); else if (v->odd.kind == 2) { double q = (double)k / v->odd.len; at = wrap(v->odd.from + go * (1 - .5 * q), r->n); } else env = MAX(.12f, 1 - MIN(k, v->odd.left) / 900.f); }
        x = head(r->tune, r->n, at) * env; if (v->drums > .003f) d = head(r->drum, r->n, at) * v->drums * env;
        v->lp[0] += (x - v->lp[0]) * cut; v->lp[1] += (v->lp[0] - v->lp[1]) * MIN(cut * 1.6f, 1.f); float s = v->lp[1] * tl * (dance ? 1 : 1.25f) + d * .46f;
        /* mumbling: the head is dragged over their own tape */
        if (v->say.n || v->say.left) { if (v->say.wait) v->say.wait--; else if (!v->say.left) { v->say.n--; v->say.len = v->say.left = (int)(SR * ch(.07f, .17f)); v->say.at = wrap(floor(ch(0, r->steps)) * r->step + r->step * .06, r->n); v->say.sp = ch(1.3f, 2.4f) * (chance() & 3 ? 1 : -1); } else { int k = v->say.len - v->say.left--; float e = MIN(1, MIN(k, v->say.left) / 260.f); v->say.sp *= 1 + (.35f - (float)k / v->say.len) * .00006f; v->say.at = wrap(v->say.at + v->say.sp, r->n); s += head(r->tune, r->n, v->say.at) * e * .55f * v->loud; if (!v->say.left) v->say.wait = (int)(SR * ch(.02f, .09f)); } }
        float dr = 0, dq = 0; for (int k = 0; k < PARTS; k++) { v->lfo[k] += RATE[k] / SR; if (v->lfo[k] > 1) v->lfo[k] -= 1; float a = v->amp[k] * (.55f + .45f * sn(v->lfo[k])); v->ph[k][0] += hz * MULT[k] * w; if (v->ph[k][0] > 1) v->ph[k][0] -= (int)v->ph[k][0]; v->ph[k][1] += (hz * MULT[k] + det * (k + 1)) * w; if (v->ph[k][1] > 1) v->ph[k][1] -= (int)v->ph[k][1]; dr += a * sn(v->ph[k][0]); dq += a * sn(v->ph[k][1]); }
        float dg = dl * v->gain * (v->how == TAPE_SLEEP ? .8f : 1); if (i == pop) s += pa; s *= v->gain;
        L[i] += s * pl + (dr * .75f + dq * .25f) * dg; Q[i] += s * pr + (dq * .75f + dr * .25f) * dg; }
}
void song_mix(float *l, float *r, int n) { pthread_mutex_lock(&mu); bend_now += (bend - bend_now) * MIN(1, n / (SR * .12f)); int both = vo[0].r.n && vo[1].r.n; one(&vo[0], l, r, n, both ? -.35f : 0); one(&vo[1], l, r, n, both ? .35f : 0); pthread_mutex_unlock(&mu); }
