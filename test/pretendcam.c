/* a camera made of picture files: PICS is a comma list of raw 960x720 RGB files, the next one each time the finder opens */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cam.h"
int pretend_cam = 1; static uint8_t *p; static int n, W, H, was, at = -1;
int cam_start(int w, int h) { W = w; H = h; p = malloc((size_t)w * h * 4); return p != 0; }
void cam_want(int on, int s) { (void)s; if (on && !was) { static char l[4000]; char *q; snprintf(l, sizeof l, "%s", getenv("PICS")); int c = 1; for (q = l; *q; q++) c += *q == ','; at = (at + 1) % c; q = strtok(l, ","); for (int i = 0; i < at && q; i++) q = strtok(NULL, ","); FILE *f = q ? fopen(q, "rb") : 0; uint8_t *r = malloc((size_t)W * H * 3); n = f && r && fread(r, (size_t)W * H * 3, 1, f) == 1; if (n) for (int i = 0; i < W * H; i++) memcpy(p + i * 4, r + i * 3, 3); free(r); if (f) fclose(f); } was = on; }
void cam_turn(int b) { (void)b; }
void cam_info(CamInfo *o) { memset(o, 0, sizeof *o); o->found = o->live = n && pretend_cam; strcpy(o->name, "Pretend"); }
int cam_frame(const uint8_t **r) { *r = p; return n && pretend_cam; }
void cam_stats(char *b, int m) { snprintf(b, m, "pretend"); }
void cam_stop(void) { free(p); p = 0; }
