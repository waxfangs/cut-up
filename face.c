/* CUT-UP - is somebody looking at us? A small face finder (LBP cascade), then an eye, a mouth and a nose to cut out */
#include "cut.h"
#include "facetab.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
typedef struct { float x, y, s; int n; } Box;

static int is_face(const uint32_t *I, int W, int x, int y, float k) {
#define AT(a, b) I[(size_t)(b) * W + (a)]
    int w = 0; for (int s = 0; s < NSTAGE; s++) { float sum = 0; for (int i = 0; i < FSTAGE[s].n; i++, w++) { const unsigned char *r = FRECT[FWEAK[w].f]; int X[4], Y[4]; for (int q = 0; q < 4; q++) X[q] = x + (int)((r[0] + q * r[2]) * k + .5f), Y[q] = y + (int)((r[1] + q * r[3]) * k + .5f);
            float m[9]; for (int j = 0; j < 3; j++) for (int c = 0; c < 3; c++) m[j * 3 + c] = (float)(AT(X[c + 1], Y[j + 1]) - AT(X[c], Y[j + 1]) - AT(X[c + 1], Y[j]) + AT(X[c], Y[j])) / ((X[c + 1] - X[c]) * (Y[j + 1] - Y[j]));
            float z = m[4]; int c = (m[0] >= z) << 7 | (m[1] >= z) << 6 | (m[2] >= z) << 5 | (m[5] >= z) << 4 | (m[8] >= z) << 3 | (m[7] >= z) << 2 | (m[6] >= z) << 1 | (m[3] >= z); sum += (FWEAK[w].s[c >> 5] >> (c & 31)) & 1 ? FWEAK[w].a : FWEAK[w].b; }
        if (sum < FSTAGE[s].t - 1e-4f) return 0; } return 1;
}
/* the darkest soft spot near where an eye should be */
static void settle(const uint8_t *g, int w, int h, float *x, float *y, float R, float r) { float bx = *x, by = *y, best = 1e9; int q = MAX(1, (int)r); for (float j = -R * .6f; j <= R * .6f; j += 1) for (float i = -R; i <= R; i += 1) { int X = (int)(*x + i), Y = (int)(*y + j); if (X < q || Y < q || X >= w - q || Y >= h - q) continue; float s = 0; int n = 0; for (int b = -q; b <= q; b++) for (int a = -q; a <= q; a++) s += g[(Y + b) * w + X + a], n++; s = s / n + 22 * (i * i + j * j) / (R * R); if (s < best) best = s, bx = X, by = Y; } *x = bx; *y = by; }

static void keep(Pieces *P, const Photo *ph, const float *x, const float *y, int n, int kind, float score, float ang) {
    float X[MAXPT], Y[MAXPT]; for (int i = 0; i < n; i++) X[i] = MIN(MAX(x[i], 0), ph->w), Y[i] = MIN(MAX(y[i], 0), ph->h); Piece p; if (!piece_from_poly(ph, X, Y, n, &p)) return; p.kind = kind; p.score = score; p.edge = 1; if (kind != K_FACE) p.ang = ang; if (P->n < MAXPIECE) P->p[P->n++] = p; else P->p[MAXPIECE - 1 - (P->nface * 5 + kind) % 12] = p; }

void find_faces(const Photo *ph, Pieces *P) {
    P->nface = 0; float k = MAX(ph->w, ph->h) / 320.f; int w = (int)(ph->w / k), h = (int)(ph->h / k), W = w + 1; uint32_t *I = calloc((size_t)W * (h + 1), 4); uint8_t *g0 = malloc((size_t)w * h), *g = malloc((size_t)w * h); if (!I || !g || !g0) { free(I); free(g); free(g0); return; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int a = 0; for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) { const uint8_t *q = ph->rgb + ((size_t)MIN(ph->h - 1, (int)((y + j / 3.f) * k)) * ph->w + MIN(ph->w - 1, (int)((x + i / 3.f) * k))) * 3; a += (77 * q[0] + 150 * q[1] + 29 * q[2]) >> 8; } g0[y * w + x] = a / 9; }
    /* people tilt their heads: look three times */
    enum { NB = 40 }; Box best[4]; float tilt[4]; int nbest = 0; static const float TL[3] = {0, -.3f, .3f}; float mx0 = w / 2.f, my0 = h / 2.f;
#define TURN(a) float tc = cosf(a), ts = sinf(a)
#define SPIN() for (int y = 0; y < h; y++) { uint32_t s = 0; for (int x = 0; x < w; x++) { float u = x - mx0, v = y - my0; int X = (int)(mx0 + u * tc - v * ts + .5f), Y = (int)(my0 + u * ts + v * tc + .5f); int q = X < 0 || Y < 0 || X >= w || Y >= h ? 128 : g0[Y * w + X]; g[y * w + x] = q; s += q; I[(size_t)(y + 1) * W + x + 1] = I[(size_t)y * W + x + 1] + s; } }
    for (int tl = 0; tl < 3; tl++) { TURN(TL[tl]); SPIN() Box b[NB]; int nb = 0; for (float s = 1.4f; s * 24 < MIN(w, h) * .95f; s *= 1.12f) { float st = MAX(1, s * .8f); for (float y = 0; y + 24 * s + 1 < h; y += st) for (float x = 0; x + 24 * s + 1 < w; x += st) if (is_face(I, W, (int)x, (int)y, s)) { float cx = x + 12 * s, cy = y + 12 * s, z = 24 * s; int i = 0; for (; i < nb; i++) if (fabsf(b[i].x - cx) < .28f * b[i].s && fabsf(b[i].y - cy) < .28f * b[i].s && z < b[i].s * 1.6f && z > b[i].s * .62f) break; if (i == nb) { if (nb == NB) continue; b[nb++] = (Box){cx, cy, z, 1}; } else { float n = b[i].n; b[i].x = (b[i].x * n + cx) / (n + 1); b[i].y = (b[i].y * n + cy) / (n + 1); b[i].s = (b[i].s * n + z) / (n + 1); b[i].n++; } } }
        for (int i = 0; i < nb; i++) { if (getenv("FACELOG")) fprintf(stderr, "%d/%.0f/%.1f ", b[i].n, b[i].s, TL[tl]); if (b[i].n < 14) continue; float u = b[i].x - mx0, v = b[i].y - my0, X = mx0 + u * tc - v * ts, Y = my0 + u * ts + v * tc; int q = 0; for (; q < nbest; q++) { float u2 = best[q].x - mx0, v2 = best[q].y - my0, c2 = cosf(tilt[q]), s2 = sinf(tilt[q]); if (hypotf(mx0 + u2 * c2 - v2 * s2 - X, my0 + u2 * s2 + v2 * c2 - Y) < .6f * best[q].s) break; } if (q < nbest) { if (best[q].n < b[i].n) best[q] = b[i], tilt[q] = TL[tl]; } else if (nbest < 4) best[nbest] = b[i], tilt[nbest++] = TL[tl]; } }
    for (int t = 0; t < nbest; t++) { TURN(tilt[t]); SPIN() float cx = best[t].x, cy = best[t].y, S = best[t].s, X[MAXPT], Y[MAXPT];
        float ex[2], ey[2]; for (int e = 0; e < 2; e++) { ex[e] = cx + (e ? .2f : -.2f) * S; ey[e] = cy - .13f * S; settle(g, w, h, &ex[e], &ey[e], S * .1f, S * .035f); } float a = atan2f(ey[1] - ey[0], ex[1] - ex[0]); if (fabsf(a) > .3f) a = 0; float c = cosf(a), s = sinf(a);
#define PT(q, x_, y_) do { float u_ = (x_) - mx0, v_ = (y_) - my0; X[q] = (mx0 + u_ * tc - v_ * ts) * k; Y[q] = (my0 + u_ * ts + v_ * tc) * k; } while (0)
        static const float EX[12] = {-1.1f,-.8f,-.3f,.3f,.85f,1.12f,1.05f,.7f,.2f,-.3f,-.75f,-1.05f}, EY[12] = {-.05f,-.55f,-.82f,-.8f,-.45f,0,.25f,.55f,.7f,.68f,.5f,.2f};
        for (int e = 0; e < 2; e++) { for (int q = 0; q < 12; q++) { float u = (e ? 1 : -1) * EX[q] * S * .165f, v = EY[q] * S * .125f; PT(q, ex[e] + u * c - v * s, ey[e] + u * s + v * c); } keep(P, ph, X, Y, 12, K_EYE, 1, 0); }
        float mx = (ex[0] + ex[1]) / 2 - s * S * .44f, my = (ey[0] + ey[1]) / 2 + c * S * .44f; for (int q = 0; q < 14; q++) { float t2 = q * 6.2832f / 14, u = cosf(t2) * S * .25f, v = sinf(t2) * S * (sinf(t2) > 0 ? .15f : .125f); PT(q, mx + u * c - v * s, my + u * s + v * c); } keep(P, ph, X, Y, 14, K_MOUTH, 1, 0);
        float nx = (ex[0] + ex[1]) / 2 - s * S * .2f, ny = (ey[0] + ey[1]) / 2 + c * S * .2f; static const float NX[8] = {-.35f,.35f,.5f,1,.8f,0,-.8f,-1}, NY[8] = {-1,-1,-.1f,.5f,.9f,1.05f,.9f,.5f}; for (int q = 0; q < 8; q++) { float u = NX[q] * S * .13f, v = NY[q] * S * .19f; PT(q, nx + u * c - v * s, ny + u * s + v * c); } keep(P, ph, X, Y, 8, K_NOSE, 1, 0);
        for (int q = 0; q < 20; q++) { float t2 = q * 6.2832f / 20, u = cosf(t2) * S * .47f, v = sinf(t2) * S * (sinf(t2) > 0 ? .62f : .66f) + S * .04f; PT(q, cx + u * c - v * s, cy + u * s + v * c); } keep(P, ph, X, Y, 20, K_FACE, 1, 0); P->nface++; }
    free(I); free(g); free(g0);
}
