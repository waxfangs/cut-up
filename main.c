/* CUT-UP - take a photo, watch it get cut to pieces, meet somebody, keep them or let them go.
 *
 *   FINDER   the camera, live
 *   STORY    printing, looking, auditions, cutting, meeting: stage.c does the work, this only shows it
 *   MEET     A keep, B let go
 *   WALL     everyone you kept
 *   VIEW     one of them again
 *   ALIVE    off the poster and onto the stage: alive.c does it all, this only passes on the buttons
 *   CUT      somebody as a paper puppet for a Cricut: cutout.c does it all
 *   FEED     the camera again, with somebody hungry looking over the edge
 */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <execinfo.h>
#include "stage.h"
#include "keep.h"
#include "input.h"
#include "cam.h"
#include "sound.h"
#include "alive.h"
#include "life.h"
#include "log.h"

#define VERSION "0.5.1"
#define CW 960
#define CH 720
#define RATE 44100

enum { FINDER, STORY, MEET, WALL, VIEW, ALIVE, FEED, CUT };
static int mode = FINDER, goal;             /* goal: what we're waiting for from the stage */
static volatile sig_atomic_t stop;
static double T, leave_at = -100, sure_at = -100, met_at = -100;
static Page page, still, out; static uint32_t *argb; static int dirty = 1;
static uint8_t *best; static int taking, have_live; static double best_sharp, taking_at, last_pic;
static int sel, view_id, tick, hungry; static uint32_t visit;

static void on_signal(int s) { (void)s; stop = 1; }
/* the worst happened: write down where, so it can be mended */
static void on_crash(int s) {
    static const char a[] = "\n*** CUT-UP " VERSION " fell over while: "; const char *d = stage_doing(); void *bt[40]; int f = open("crash.txt", O_WRONLY | O_CREAT | O_APPEND, 0644), n = backtrace(bt, 40); char sig[16] = " (signal 00)\n"; sig[9] = '0' + s / 10 % 10; sig[10] = '0' + s % 10;
    for (int k = 0; k < 2; k++) { int o = k ? 2 : f; if (o < 0) continue; if (write(o, a, sizeof a - 1) < 0 || write(o, d, strlen(d)) < 0 || write(o, sig, 13) < 0) continue; backtrace_symbols_fd(bt, n, o); }
    if (f >= 0) fsync(f);
    signal(s, SIG_DFL); raise(s);
}

/* ---- the speaker ---- opened the way FERRIC does it, known to work on the Brick Pro */
static SDL_AudioDeviceID dev; static double dev_try = -100; static char dev_cards[600]; static int dev_lost;
static void speak(void *u, Uint8 *o, int n) { (void)u; sound_mix((int16_t *)o, n / 4); }
static void cards(char *o, size_t n) {      /* only the ones that can play: a camera's microphone coming and going mustn't interrupt the sound */
    FILE *f = fopen("/proc/asound/cards", "r"); char l[200], p[64]; int c; size_t k = 0; o[0] = 0; if (!f) return;
    while (fgets(l, sizeof l, f)) { if (sscanf(l, " %d [", &c) != 1 || !strchr(l, '[')) continue; snprintf(p, sizeof p, "/proc/asound/card%d/pcm0p", c); if (access(p, F_OK)) continue; size_t m = strlen(l); if (k + m >= n) break; memcpy(o + k, l, m + 1); k += m; }
    fclose(f);
}
static int open_dev(const char *card) {
    SDL_AudioSpec w, h; memset(&w, 0, sizeof w); w.freq = RATE; w.format = AUDIO_S16SYS; w.channels = 2; w.samples = 1024; w.callback = speak; char d[80] = "";
    if (card) { snprintf(d, sizeof d, "plughw:CARD=%s,DEV=0", card); setenv("AUDIODEV", d, 1); }
    dev = SDL_OpenAudioDevice(NULL, 0, &w, &h, 0); if (card) unsetenv("AUDIODEV");
    static char last[160]; char m[160]; snprintf(m, sizeof m, "speaker %s: %s", card ? d : "(default)", dev ? "open" : SDL_GetError()); if (strcmp(m, last)) nlog("%s", m); snprintf(last, sizeof last, "%s", m);
    if (dev) SDL_PauseAudioDevice(dev, 0);
    return dev != 0;
}
static void speaker(void) {     /* a USB one if it's plugged in, else the Brick's own; looks again now and then */
    if (T - dev_try < 3) return;
    dev_try = T; char c[600]; cards(c, sizeof c); if (dev && !dev_lost && !strcmp(c, dev_cards)) return;
    snprintf(dev_cards, sizeof dev_cards, "%s", c); if (dev) { SDL_CloseAudioDevice(dev); dev = 0; } dev_lost = 0;
    const char *dr = SDL_GetCurrentAudioDriver(); if (!dr) { static int said; if (!said++) nlog("no sound here: %s", SDL_GetError()); return; }
    if (!strcmp(dr, "alsa")) for (int usb = 1; usb >= 0; usb--) { char *l = c, line[200]; while (*l) { size_t n = strcspn(l, "\n"); snprintf(line, sizeof line, "%.*s", (int)(n < 199 ? n : 199), l); l += n + (l[n] != 0); int num; char id[32], drv[32], p[64]; if (sscanf(line, " %d [%31[^] ] %*[^:]: %31s", &num, id, drv) != 3) continue; snprintf(p, sizeof p, "/proc/asound/card%d/pcm0p", num); if (access(p, F_OK) || (strstr(drv, "USB") != 0) != usb) continue; if (open_dev(id)) return; } }
    open_dev(0);
}

/* ---- the camera ---- */
static double sharp(const uint8_t *p) { double s = 0; for (int y = 80; y < CH - 80; y += 3) { const uint8_t *q = p + ((size_t)y * CW + 80) * 4; for (int x = 80; x < CW - 80; x += 3, q += 12) { int a = q[1] - q[9], b = q[1] - q[CW * 8 + 1]; s += a * a + b * b; } } return s; }
static void say_camera(const CamInfo *c, const char **big, const char **small) {
    *big = c->failed ? "THE CAMERA IS SULKING." : c->no_driver ? "NO DRIVER." : c->found ? "ONE MOMENT." : "NO CAMERA.";
    *small = c->failed ? "Unplug it, count to three, plug it in again." : c->no_driver ? "The Brick doesn't know this camera." : c->drive ? "It's showing its files: choose PC Camera on it." : c->bad_format ? "Its pictures come in a format CUT-UP can't read." : c->found ? "The camera is waking up." : "Plug one into the USB hub.";
}
static void finder(void) {
    static int was = -1, was_n = -1; static const char *was_small; static uint32_t was_visit;
    const uint8_t *p; int got = cam_frame(&p); CamInfo c; cam_info(&c);
    if (got) { have_live = 1; last_pic = T; }
    if (!c.found || T - last_pic > 4) have_live = 0;
    const char *big = "", *small = ""; if (!have_live) say_camera(&c, &big, &small);
    if (was != have_live || was_n != keep_count() * 100000 + keep_next() || was_small != small || was_visit != visit) { was = have_live; was_n = keep_count() * 100000 + keep_next(); was_small = small; was_visit = visit; finder_still(&still, have_live, keep_next(), keep_count(), visit, big, small); memcpy(page.px, still.px, SW * SH * 3); dirty = 1; }
    if (!have_live) { taking = 0; return; }
    if (got) {
        finder_live(&page, p, CW, CH); dirty = 1;
        if (taking) { double s = sharp(p); if (taking == 1 || s > best_sharp) best_sharp = s, memcpy(best, p, CW * CH * 4); taking++; } }
    if (taking > 1 && T - taking_at > .45) { taking = 0; nlog("photo for No. %04d", keep_next()); stage_photo(best, CW, CH); mode = STORY; goal = JOB_THINK; stage_job(JOB_THINK, 0); }
    else if (taking == 1 && T - taking_at > 3) taking = 0, visit++;
}
/* the same camera, but it's for dinner */
static void dinner(void) {
    static int was = -1; static const char *was_small; static uint32_t was_visit; const uint8_t *p; int got = cam_frame(&p); CamInfo c; cam_info(&c);
    if (got) { have_live = 1; last_pic = T; }
    if (!c.found || T - last_pic > 4) have_live = 0;
    const char *big = "", *small = ""; if (!have_live) say_camera(&c, &big, &small);
    if (was != have_live || was_small != small || was_visit != visit) { was = have_live; was_small = small; was_visit = visit; alive_table(&page, have_live, big, small); dirty = 1; }
    if (!have_live) { taking = 0; return; }
    if (got) { finder_live(&page, p, CW, CH); dirty = 1; if (taking) { double s = sharp(p); if (taking == 1 || s > best_sharp) best_sharp = s, memcpy(best, p, CW * CH * 4); taking++; } }
    if (taking > 1 && T - taking_at > .45) { taking = 0; stage_photo(best, CW, CH); mode = ALIVE; alive_press(DO_FOOD); }
    else if (taking == 1 && T - taking_at > 3) taking = 0, visit++;
}
static int gone_id;     /* who was just let go: X on the wall brings them back, until you go to the camera */
static void to_finder(void) { gone_id = 0; mode = FINDER; visit++; have_live = 0; last_pic = T; dirty = 1; taking = 0; }

/* ---- the wall ---- */
#define PER 6
static struct { int id, ok; uint8_t *px; } card[PER]; static int wall_page = -1, wall_base = -1;
static void to_wall(int at) { mode = WALL; sel = at; wall_page = -1; dirty = 1; }
static void wall(void) {
    static Page bare; int n = keep_count(); static int last_tick = -1;
    if (!n) { if (wall_page != -2) { wall_empty(&page); wall_strip(&page, 0, 0, gone_id); wall_page = -2; dirty = 1; } return; }
    if (sel >= n) sel = n - 1;
    if (sel < 0) sel = 0;
    if (!bare.px) { bare = (Page){SW, SH, malloc(SW * SH * 3)}; if (!bare.px) { to_finder(); return; } }
    if (wall_page != sel / PER) { wall_page = sel / PER; wall_base = -1; memcpy(bare.px, clean.px, SW * SH * 3); for (int i = 0; i < PER; i++) card[i].id = 0; }
    int changed = 0; for (int i = 0; i < PER; i++) {        /* one square from the card each time, so the wall opens at once */
        const Who *w = keep_who(wall_page * PER + i); if (!w || card[i].id == w->id) continue;
        if (!card[i].px && !(card[i].px = malloc(TW * TH * 3))) break;
        card[i].id = w->id; card[i].ok = keep_tile(w->id, card[i].px); if (!card[i].ok) { for (int k = 0; k < TW * TH; k++) memcpy(card[i].px + k * 3, INK[w->bg], 3); Page t = {TW, TH, card[i].px}; press_text(&t, 1, "This one can't be read.", TW / 2.f, TH / 2.f, 26, w->bg == C_BLACK || w->bg == C_BLUE ? C_PAPER : C_BLACK, 1); }
        for (int y = 0; y < TH; y++) memcpy(bare.px + ((size_t)(i / 3 * TH + y) * SW + i % 3 * TW) * 3, card[i].px + y * TW * 3, TW * 3);
        sound_play(S_SLAP, i); changed = 1; break; }
    if (wall_base != sel) { wall_strip(&bare, sel, n, gone_id); wall_base = sel; changed = 1; }
    if (changed || tick / 2 != last_tick) { last_tick = tick / 2; memcpy(page.px, bare.px, SW * SH * 3); wall_mark(&page, sel % PER, last_tick); dirty = 1; }
}
static void wake_up(int id) { view_id = id; hungry = 0; mode = ALIVE; goal = JOB_ALIVE; stage_job(JOB_ALIVE, id); }
static void cut_one(int id) { view_id = id; mode = CUT; goal = JOB_CUT; stage_job(JOB_CUT, id); }
static void open_one(int id) { view_id = id; mode = VIEW; goal = JOB_VIEW; stage_job(JOB_VIEW, id); }

/* ---- buttons ---- */
static void buttons(void) {
    int p[B_COUNT]; for (int b = 0; b < B_COUNT; b++) { p[b] = 0; while (in_pressed(b)) p[b]++; }
    if (p[B_MENU] || (in_held(B_L2) && in_held(B_R2) && (p[B_L2] || p[B_R2]))) { if (T - leave_at < 3) stop = 1; leave_at = T; dirty = 1; }
    if (mode == FINDER) {
        if (p[B_A] && have_live && !taking) { taking = 1; taking_at = T; sound_play(S_CLICK, 0); finder_hold(&page); dirty = 1; }
        else if (p[B_A] && !taking) sound_play(S_THUD, 2);      /* no camera, no photo */
        else if (p[B_Y] && !taking) { sound_play(S_SNIP, 0); to_wall(keep_count() - 1); }
    } else if (mode == STORY) { if (p[B_X] && goal == JOB_THINK) stage_hurry(); }
    else if (mode == ALIVE) {
        if (hungry) { int s = alive_parked(); if (s) hungry = 0; if (s > 0) { mode = FEED; visit++; have_live = 0; last_pic = T; taking = 0; } return; }
        if (p[B_B]) { alive_press(DO_LEAVE); return; }
        if (p[B_X]) { hungry = 1; alive_press(DO_HUNGRY); return; }
        while (p[B_A]-- > 0) alive_press(DO_POKE);
        if (p[B_Y]) alive_press(DO_DANCE);
        if (p[B_RIGHT] || p[B_R1]) alive_press(DO_VISITOR);
        if (p[B_LEFT] || p[B_L1]) alive_press(DO_GOODBYE);
        if (p[B_UP]) alive_press(DO_FASTER);
        if (p[B_DOWN]) alive_press(DO_SLOWER);
    } else if (mode == FEED) {
        if (taking) return;
        if (p[B_B]) { sound_play(S_SNIP, 0); mode = ALIVE; alive_press(DO_NOFOOD); }
        else if (p[B_A] && have_live) { taking = 1; taking_at = T; sound_play(S_CLICK, 0); finder_hold(&page); dirty = 1; }
        else if (p[B_A]) { mode = ALIVE; alive_press(DO_LEFTOVERS); }
    }
    else if (mode == CUT) { if (p[B_B]) alive_press(DO_LEAVE); else if (p[B_LEFT] || p[B_RIGHT]) alive_press(DO_FLIP); }
    else if (stage_busy()) return;
    else if (mode == MEET) {
        if (T - met_at < .4) return;            /* a press meant for the picture before must not send anybody away */
        if (p[B_A]) { mode = STORY; goal = JOB_KEEP; stage_job(JOB_KEEP, 0); }
        else if (p[B_B]) { mode = STORY; goal = JOB_LETGO; stage_job(JOB_LETGO, 0); }
    } else if (mode == WALL) {
        int n = keep_count(), was = sel; if (p[B_B] || (!n && p[B_A])) { sound_play(S_SNIP, 0); to_finder(); return; }
        if (p[B_X] && gone_id) { int id = gone_id; gone_id = 0; if (keep_bring_back(id)) { sound_play(S_SLAP, 1); to_wall(keep_place(id)); } else { sound_play(S_THUD, 2); to_wall(sel); } return; }
        if (!n) return;
        static double down[4]; for (int b = B_UP; b <= B_RIGHT; b++) { if (!in_held(b)) down[b] = 0; else if (!down[b]) down[b] = T + .45; else if (T > down[b]) down[b] = T + .12, p[b]++; }     /* held: keep going */
        if (p[B_RIGHT]) sel++;
        if (p[B_LEFT]) sel--;
        if (p[B_DOWN]) sel = sel + 3 < n ? sel + 3 : sel / 3 == (n - 1) / 3 ? sel : n - 1;
        if (p[B_UP] && sel >= 3) sel -= 3;
        if (p[B_R1]) sel += PER;
        if (p[B_L1]) sel -= PER;
        sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel; if (sel != was) sound_play(S_TICK, sel);
        if (p[B_A]) open_one(keep_who(sel)->id); else if (p[B_Y]) wake_up(keep_who(sel)->id);
    } else if (mode == VIEW) {
        int at = keep_place(view_id), go = p[B_RIGHT] || p[B_R1] ? 1 : p[B_LEFT] || p[B_L1] ? -1 : 0, sure = T - sure_at < 5;
        if (p[B_X] && sure) { sure_at = -100; mode = STORY; goal = JOB_LETGO; sel = at; stage_job(JOB_LETGO, view_id); }
        else if (p[B_X]) { sure_at = T; sound_play(S_BLINK, 0); stage_job(JOB_VIEW, -view_id); }
        else if (sure && p[B_B]) { sure_at = -100; open_one(view_id); }
        else if (p[B_B]) { sound_play(S_SNIP, 0); to_wall(at); }
        else if (p[B_A] && !sure) wake_up(view_id);
        else if (p[B_Y] && !sure) cut_one(view_id);
        else if (go && keep_who(at + go)) { sure_at = -100; open_one(keep_who(at + go)->id); }
    }
}
/* the stage has finished something: what now? */
static void next(void) {
    if (mode != STORY && mode != VIEW && mode != ALIVE && mode != CUT) return;
    if (!goal || stage_busy()) return;
    int s = stage_said(), g = goal; goal = 0; if (stage_picture(page.px)) dirty = 1;
    if (s == SAY_MEET || s == SAY_NOTKEPT) { mode = MEET; met_at = T; for (int b = 0; b < B_COUNT; b++) while (in_pressed(b)) ; }     /* presses from before they were introduced don't count */
    else if (g == JOB_CUT && s != SAY_CANTREAD) open_one(view_id);
    else if (s == SAY_KEPT) wake_up(stage_kept());       /* straight onto the stage */
    else if (s == SAY_BACK || (g == JOB_ALIVE && s == SAY_FAILED)) to_wall(keep_place(view_id));
    else if (s == SAY_GONE && view_id && g == JOB_LETGO && keep_place(view_id) < 0) { gone_id = view_id; view_id = 0; to_wall(sel); }
    else if (s == SAY_VIEW) mode = VIEW;
    else if (s == SAY_CANTREAD) { sound_play(S_THUD, 0); to_wall(keep_place(view_id)); }
    else { nlog("back to the camera"); to_finder(); }
}

#ifdef CUTUP_TEST
#include "test/pretend.h"
#endif

int main(void) {
    signal(SIGINT, on_signal); signal(SIGTERM, on_signal); signal(SIGHUP, on_signal); signal(SIGPIPE, SIG_IGN);
#ifndef CUTUP_TEST
    { void *warm[2]; backtrace(warm, 2); signal(SIGSEGV, on_crash); signal(SIGBUS, on_crash); signal(SIGFPE, on_crash); signal(SIGILL, on_crash); signal(SIGABRT, on_crash); }
#else
    (void)on_crash;
#endif
    nlog_open("cutup-log.txt"); nlog("CUT-UP %s", VERSION);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) { nlog("SDL_Init: %s", SDL_GetError()); return 1; }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) nlog("sound: %s (going on without)", SDL_GetError());
    SDL_Window *win = SDL_CreateWindow("CUT-UP", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, SW, SH, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) win = SDL_CreateWindow("CUT-UP", 0, 0, SW, SH, 0);
    if (!win) { nlog("window: %s", SDL_GetError()); return 1; }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC); if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_Texture *tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW, SH) : NULL; if (!tex) { nlog("screen: %s", SDL_GetError()); return 1; }
    int w, h; SDL_GetRendererOutputSize(ren, &w, &h); SDL_Rect to = {0, 0, w, h}; if (w * 3 > h * 4) to.w = h * 4 / 3; else to.h = w * 3 / 4; to.x = (w - to.w) / 2; to.y = (h - to.h) / 2; nlog("video driver %s, screen %d x %d", SDL_GetCurrentVideoDriver(), w, h);
    page = still = out = (Page){SW, SH, 0}; page.px = calloc(SW * SH, 3); still.px = calloc(SW * SH, 3); out.px = calloc(SW * SH, 3); argb = calloc(SW * SH, 4); best = malloc(CW * CH * 4);
    if (!page.px || !still.px || !out.px || !argb || !best || !stage_start()) { nlog("not enough memory to start"); return 1; }
    in_start(); nlog("on the wall: %d", keep_open("people")); life_open("people"); sound_make(RATE); if (!cam_start(CW, CH)) nlog("the camera part couldn't start");
    double freq = (double)SDL_GetPerformanceFrequency(), t0 = (double)SDL_GetPerformanceCounter() / freq, stat = t0, shown = 0, worst = 0, before = 0; int frames = 0, overlay = 0; visit = (uint32_t)SDL_GetPerformanceCounter(); last_pic = t0;
    while (!stop) {
        T = (double)SDL_GetPerformanceCounter() / freq; tick = (int)((T - t0) * 12); if (before && T - before > worst) worst = T - before;
        before = T;
        SDL_Event e; while (SDL_PollEvent(&e)) { if (e.type == SDL_QUIT) stop = 1; else if (e.type == SDL_AUDIODEVICEREMOVED && !e.adevice.iscapture) dev_lost = 1; else in_event(&e); }
#ifdef CUTUP_TEST
        pretend_buttons();
#endif
        cam_want(mode == FINDER || mode == FEED, 0); speaker(); buttons();
        if (mode == FINDER) finder(); else if (mode == FEED) dinner(); else if (mode == WALL) wall(); else { next(); if ((mode == STORY || mode == MEET || mode == VIEW || mode == ALIVE || mode == CUT) && stage_picture(page.px)) dirty = 1; }
        if (mode == VIEW && !goal && sure_at > 0 && T - sure_at > 5 && !stage_busy()) { sure_at = -100; open_one(view_id); }
        int ov = T - leave_at < 3; if (ov != overlay) overlay = ov, dirty = 1;
        if (dirty || T - shown > 1) {       /* only when something changed: keeps the Brick cool */
            const uint8_t *s = page.px; if (overlay) { memcpy(out.px, page.px, SW * SH * 3); banner(&out, "MENU AGAIN TO LEAVE."); s = out.px; }
            for (int i = 0; i < SW * SH; i++, s += 3) argb[i] = 0xff000000u | (uint32_t)s[0] << 16 | (uint32_t)s[1] << 8 | s[2];
            SDL_UpdateTexture(tex, NULL, argb, SW * 4); SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, &to); SDL_RenderPresent(ren); dirty = 0; shown = T; frames++; }
#ifdef CUTUP_TEST
        pretend_shots();
#endif
        if (T - stat > 30) { char b[160]; cam_stats(b, sizeof b); nlog("%.0f pictures a second, longest wait %.0f ms; %s", frames / (T - stat), worst * 1000, b); stat = T; frames = 0; worst = 0; }
        double t1 = (double)SDL_GetPerformanceCounter() / freq; if (t1 - T < 1 / 30.) SDL_Delay((Uint32)((1 / 30. - (t1 - T)) * 1000)); }
    nlog("leaving"); if (!stage_stop()) { nlog("the stage didn't stop in time, leaving anyway"); nlog_safe(); _exit(0); }
    if (dev) SDL_CloseAudioDevice(dev);
    sound_stop(); cam_stop(); in_stop(); nlog("closed"); nlog_safe(); nlog_close(); SDL_DestroyTexture(tex); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit(); return 0;
}
