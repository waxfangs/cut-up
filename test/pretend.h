/* for the tests on a computer: buttons from a list, and pictures of the screen.
 * SCRIPT lines: "<seconds> press <button number>", "... shot <name>", "... cam 0|1" (unplug, plug in), "... mash <0|1>", "... quit".
 * A press can wait for a screen instead: "@meet press 4" is done 0.5 s after that screen appears (finder story meet wall view alive feed cut).
 * MASH=seed presses anything at random. */
extern int pretend_cam;
static struct { double t; int at; char what[12], a[60]; int done; } act[400]; static int nact = -1, step_i; static double act0, since; static int was_mode = -1; static uint32_t mash; static double mash_at;
static void press_key(int b) { static const SDL_Keycode k[B_COUNT] = {SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_z, SDLK_x, SDLK_a, SDLK_s, SDLK_q, SDLK_w, SDLK_1, SDLK_2, SDLK_RETURN, SDLK_BACKSPACE, SDLK_m}; SDL_Event e; memset(&e, 0, sizeof e); e.type = SDL_KEYDOWN; e.key.keysym.sym = k[b]; in_event(&e); e.type = SDL_KEYUP; in_event(&e); }
static void pretend_buttons(void) {
    static const char *NAME[] = {"@finder", "@story", "@meet", "@wall", "@view", "@alive", "@feed", "@cut"};
    if (nact < 0) { nact = 0; act0 = T; if (getenv("MASH")) mash = (uint32_t)atoi(getenv("MASH")) * 2654435761u + 1; FILE *f = getenv("SCRIPT") ? fopen(getenv("SCRIPT"), "r") : 0; char l[200], w[20]; while (f && nact < 400 && fgets(l, sizeof l, f)) if (sscanf(l, "%19s %11s %59s", w, act[nact].what, act[nact].a) >= 2) { act[nact].at = -1; if (*w == '@') { for (int i = 0; i < 8; i++) if (!strcmp(w, NAME[i])) act[nact].at = i; } else act[nact].t = atof(w); nact++; } if (f) fclose(f); }
    if (mode != was_mode || (goal && mode < ALIVE)) was_mode = mode, since = T;
    if (mash && T > mash_at) { mash = mash * 1664525u + 1013904223u; int b = (mash >> 16) % 14; if (b == B_L2) b = B_A; mash_at = T + (mash >> 24) / 255. * .5; press_key(b); if ((mash >> 8) % 50 == 0) pretend_cam = !pretend_cam; if ((mash >> 8) % 7 == 0) pretend_cam = 1; }
}
static void pretend_shots(void) {       /* in order: each line waits for the one before */
    static double last; if (!last) last = T; if (step_i >= nact) return; int i = step_i; if (act[i].at >= 0) { if (mode != act[i].at || (goal && mode < ALIVE) || T - since < .5) return; if (T - last < .5) return; } else if (T - last < act[i].t) return;
    last = T; since = T; step_i++; if (!strcmp(act[i].what, "press")) press_key(atoi(act[i].a)); else if (!strcmp(act[i].what, "cam")) pretend_cam = atoi(act[i].a); else if (!strcmp(act[i].what, "quit")) stop = 1; else if (!strcmp(act[i].what, "shot")) { char n[90]; snprintf(n, sizeof n, "%s.ppm", act[i].a); FILE *f = fopen(n, "wb"); if (f) { fprintf(f, "P6 %d %d 255\n", SW, SH); fwrite(T - leave_at < 3 ? out.px : page.px, 3, SW * SH, f); fclose(f); } }
}
