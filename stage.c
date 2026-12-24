/* CUT-UP - the stage (see stage.h) */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <errno.h>
#include "stage.h"
#include "keep.h"
#include "sound.h"
#include "alive.h"
#include "cutout.h"
#include "log.h"
#define MIN(a,b) ((a)<(b)?(a):(b))

Page clean;
static Page pg, front, ahead[3]; static int fresh;
static uint8_t *shot; static int shot_w, shot_h;        /* the photo as it was taken */
static Photo ph; static Figure cur; static Casting cs; static Pieces ps;
static int have, cur_id;                                /* somebody is on the stage */
static pthread_t th; static int up;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static int job, job_id, said, kept, busy; static atomic_int leave, hurry;
static const char *_Atomic doing = "nothing";

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void nap(double s) { if (s > 0) { struct timespec t = {(time_t)s, (long)((s - (time_t)s) * 1e9)}; nanosleep(&t, 0); } }
const char *stage_doing(void) { return doing; }

/* ---- pictures and their sounds ---- */
static struct { int k, p; } evs[8]; static int nev; static double due;
void ev(int k, int p) { if (nev < 8) evs[nev].k = k, evs[nev++].p = p; }
int hurried(void) { return hurry || leave; }
int put(Page *p, int poses) {
    if (leave) return 1;
    if (hurry) { nev = 0; return 0; }
    while (due - now() > 0) { if (hurried()) { due = 0; break; } nap(MIN(due - now(), .04)); }
    if (leave) return 1;
    pthread_mutex_lock(&mu); memcpy(front.px, p->px, SW * SH * 3); fresh = 1; pthread_mutex_unlock(&mu);
    for (int i = 0; i < nev; i++) sound_play(evs[i].k, evs[i].p);
    nev = 0; due = now() + poses / 12.; return 0;
}
int hold(void) { while (due - now() > 0 && !leave) nap(MIN(due - now(), .04)); due = now() + 1 / 12.; return leave; }
int stage_meal(Photo *o) { return shot && photo_make(o, shot, shot_w, shot_h); }
int stage_picture(uint8_t *px) { pthread_mutex_lock(&mu); int f = fresh; if (f) memcpy(px, front.px, SW * SH * 3), fresh = 0; pthread_mutex_unlock(&mu); return f; }
static void chapter(const char *s) { doing = s; hurry = 0; nlog("  %s", s); }
#define NEW memcpy(pg.px, clean.px, SW * SH * 3)
#define PUT(n) do { if (put(&pg, n)) return 0; } while (0)

/* ---- the thinking: as in tools/film.c, but only three auditions are shown ---- */
static atomic_int found;
static void *finding(void *a) { (void)a; find_pieces(&ph, &ps); found = 1; return 0; }
static int meet(void) { for (int s = 0; s <= 6; s++) { NEW; show_meet(&pg, &ph, &cur, s, s); ev(s ? s == 5 ? S_NUM : S_LAND : S_THUD, s); PUT(5); } return 1; }

/* the winner and the two best others who look like somebody else, in any order */
static void finalists(const Verdict *v, int best, uint32_t seed, int *o) {
    int n = 1; o[0] = best;
    for (float same = .5f; n < 3; same += .1f) while (n < 3) { int b = -1; for (int i = 0; i < CASTING; i++) { int ok = b < 0 || v[i].score > v[b].score; for (int j = 0; j < n; j++) if (o[j] == i || (same < 1.05f && sig_alike(&v[i].sig, &v[o[j]].sig) > same)) ok = 0; if (ok) b = i; } if (b < 0 || (v[b].score < .55f && same < 1.05f)) break; o[n++] = b; }
    Rng r; rng_seed(&r, seed + 5); for (int i = 2; i > 0; i--) { int j = rng_i(&r, i + 1), t = o[i]; o[i] = o[j]; o[j] = t; }
}

static int think(void) {
    double t0 = now(); chapter("printing"); have = 0; photo_free(&ph); if (!shot || !photo_make(&ph, shot, shot_w, shot_h)) { nlog("no memory for the photo"); return 0; }
    memset(&ps, 0, sizeof ps); found = 0; pthread_t fi; int apart = pthread_create(&fi, 0, finding, 0) == 0; int out = 0;
    NEW; show_print(&pg, &ph, 0); ev(S_CLICK, 0); out = put(&pg, 9); if (!apart) finding(0);
    float at = 0; ev(S_ROLL, 0);
    for (int i = 1; !out && at < 1; i++) {      /* the press runs as fast as it can think: it slows down near the end if the pieces aren't found yet */
        if (found) at += 1 / 14.f; else at += MIN(1 / 14.f, (.97f - at) * .1f);
        if (at > .999f || (hurried() && found)) at = 1;
        if (i % 14 == 0) ev(S_ROLL, 0);
        if (hurried()) { nap(.02); if (leave) { out = 1; break; } continue; }
        NEW; show_print(&pg, &ph, at); out = put(&pg, 1); }
    if (apart) pthread_join(fi, 0);
    if (out) return 0;
    nlog("  %d pieces, %d faces, %.1f s", ps.n, ps.nface, now() - t0); ev(S_THUD, 0); PUT(4);

    chapter("looking"); static Pieces show; show.n = 0;
    for (int i = 0; i < ps.n && show.n < 9; i++) if (ps.p[i].kind >= K_EYE) show.p[show.n++] = ps.p[i];
    for (int i = 0; i < ps.n && show.n < 40; i++) if (ps.p[i].kind < K_EYE) show.p[show.n++] = ps.p[i];
    int tick = 0; if (!show.n) { NEW; show_look(&pg, &ph, &show, 0, 0); PUT(12); }
    for (int i = 1; i <= show.n && !hurried(); i++) { int hold = i < 5 ? 5 : i < 10 ? 3 : i < 16 ? 2 : 1; ev(i < 16 || !(i & 1) ? S_SNIP : S_TICK, i); for (int j = 0; j < hold; j++) { NEW; show_look(&pg, &ph, &show, i, tick++); PUT(1); } }
    PUT(6);

    chapter("auditions"); int nk; const Sig *known = keep_sigs(&nk); uint32_t seed = (uint32_t)time(0) * 2654435761u ^ ph.seed ^ (uint32_t)(now() * 1e6); seed &= 0x3ffffff;
    static Figure one[CASTING]; static Verdict vd[CASTING]; double t1 = now();      /* forty are tried behind the curtain, so somebody good is always among them */
    for (int i = 0; i < CASTING; i++) { cast_one(&cs, i, &ph, &ps, seed, known, nk); one[i] = cs.now; vd[i] = cs.vnow; if (leave) return 0; }
    int last[3]; finalists(vd, cs.nbest, seed, last); nlog("  tried %d in %.1f s, showing %d %d %d", CASTING, now() - t1, last[0] + 1, last[1] + 1, last[2] + 1);
    cs.of = 3;      /* only three step forward. Quick pictures are drawn ahead, while a slow one is being looked at */
    #define POSE(p, k, pose) do { memcpy((p)->px, clean.px, SW * SH * 3); cs.now = one[last[k]]; cs.vnow = vd[last[k]]; show_cast(p, &ph, &cs, k, pose, tick++); } while (0)
    POSE(&ahead[1], 0, POSE_IN); POSE(&ahead[2], 0, POSE_STAND);
    for (int k = 0; k < 3 && !hurried(); k++) {
        ev(S_SLAP, k); if (put(&ahead[1], 1) || put(&ahead[2], 9)) return 0;
        POSE(&pg, k, POSE_VERDICT); ev(S_NUM, k); PUT(14);
        POSE(&ahead[0], k, POSE_OUT); if (k < 2) { POSE(&ahead[1], k + 1, POSE_IN); POSE(&ahead[2], k + 1, POSE_STAND); }
        ev(S_WHOOSH, k); if (put(&ahead[0], 1)) return 0; }
    Rng r; rng_seed(&r, seed + 99); for (int i = 0; i < 60 && keep_known(cs.best.name); i++) name_figure(&cs.best, &ph, &r);     /* two people, two names */
    cur = cs.best; have = 1; nlog("  %s: %s (audition %d, seed %u, %d cuts, %d parts)", cur.name, cur.line, cs.nbest + 1, cur.seed, cur.ncut, cur.n);
    if (!hurried()) { ev(S_STAMP, 0); for (int i = 0; i < 16; i++) { NEW; show_cast(&pg, &ph, &cs, CASTING, i ? POSE_STAND : POSE_IN, tick++); PUT(1); } }

    chapter("cutting"); if (scene_cut(&pg, &ph, &cur)) return 0;
    chapter("meeting"); if (!meet()) return 0;
    if (hurry) { hurry = 0; PUT(1); }           /* hurried right through: show them all the same */
    nlog("  %.1f s in all", now() - t0); return 1;
}
static int keep_them(void) {
    chapter("keeping"); if (!have) return 0; static uint8_t tile[TW * TH * 3]; scene_tile(tile, &ph, &cur); kept = keep_save(&cur, &ph, tile); if (!kept) { scene_kept(&pg, 1); return 0; }
    cur_id = kept; nlog("  kept as %d", kept); scene_kept(&pg, 0); return 1;
}

static void work(int j, int id) {
    int s = SAY_NONE; due = 0; nev = 0;
    if (j == JOB_THINK) { sound_bed(1); s = think() ? SAY_MEET : SAY_FAILED; sound_bed(0); }
    else if (j == JOB_KEEP) s = keep_them() ? SAY_KEPT : SAY_NOTKEPT;
    else if (j == JOB_LETGO) { chapter("letting go"); int ok = have; if (ok && id) ok = keep_let_go(id); if (ok) scene_gone(&pg, &ph, &cur, cur.seed + (uint32_t)time(0)); have = 0; s = ok ? SAY_GONE : SAY_FAILED; }
    else if (j == JOB_VIEW) { chapter("opening"); int sure = id < 0; if (sure) id = -id; if (!(have && cur_id == id)) { photo_free(&ph); have = keep_load(id, &cur, &ph); cur_id = id; ev(S_SLAP, 0); } if (have) { NEW; scene_view(&pg, &ph, &cur, sure); put(&pg, 1); s = SAY_VIEW; } else { nlog("  %d can't be read", id); s = SAY_CANTREAD; } }
    else if (j == JOB_ALIVE) { chapter("on the stage"); if (!(have && cur_id == id)) { photo_free(&ph); have = keep_load(id, &cur, &ph); cur_id = id; } s = !have ? SAY_CANTREAD : alive_run(&pg, &cur, &ph, id) ? SAY_BACK : SAY_FAILED; }
    else if (j == JOB_CUT) { chapter("cutting out"); if (!(have && cur_id == id)) { photo_free(&ph); have = keep_load(id, &cur, &ph); cur_id = id; } s = !have ? SAY_CANTREAD : cutout_run(&pg, &cur, &ph, id) ? SAY_BACK : SAY_FAILED; }
    doing = "nothing"; pthread_mutex_lock(&mu); said = s; busy = 0; pthread_mutex_unlock(&mu);
}
static void *worker(void *a) {
    (void)a; for (;;) { pthread_mutex_lock(&mu); while (!job && !leave) pthread_cond_wait(&cv, &mu); int j = job, id = job_id; job = 0; pthread_mutex_unlock(&mu); if (!j || (leave && j != JOB_KEEP)) break; work(j, id); } return 0;
}

static int page(Page *p) { *p = (Page){SW, SH, malloc(SW * SH * 3)}; return p->px != 0; }
int stage_start(void) {
    if (!page(&clean) || !page(&pg) || !page(&front) || !page(&ahead[0]) || !page(&ahead[1]) || !page(&ahead[2])) return 0;
    show_paper(&clean); if (!scene_start()) return 0;
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 8 << 20); up = pthread_create(&th, &at, worker, 0) == 0; pthread_attr_destroy(&at); return up;
}
void stage_photo(const uint8_t *rgba, int w, int h) { if (!shot || shot_w * shot_h != w * h) { free(shot); shot = malloc((size_t)w * h * 3); } if (!shot) return; shot_w = w; shot_h = h; for (int i = 0; i < w * h; i++) memcpy(shot + i * 3, rgba + i * 4, 3); }
void stage_job(int j, int id) { pthread_mutex_lock(&mu); if (!busy) { busy = 1; said = SAY_NONE; hurry = 0; job = j; job_id = id; if (j == JOB_THINK) cur_id = 0; pthread_cond_signal(&cv); } pthread_mutex_unlock(&mu); }
int stage_busy(void) { pthread_mutex_lock(&mu); int b = busy; pthread_mutex_unlock(&mu); return b; }
int stage_said(void) { pthread_mutex_lock(&mu); int s = said; pthread_mutex_unlock(&mu); return s; }
int stage_kept(void) { return kept; }
void stage_hurry(void) { hurry = 1; }
int stage_stop(void) { if (!up) return 1; leave = 1; pthread_mutex_lock(&mu); pthread_cond_signal(&cv); pthread_mutex_unlock(&mu); struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += 12; if (pthread_timedjoin_np(th, 0, &t)) return 0; up = 0; photo_free(&ph); return 1; }
