/* CUT-UP - the shared parts: a photo, the pieces found in it, a figure made of them, and the press that prints it */
#ifndef CUT_H
#define CUT_H
#include <stdint.h>

/* ---- chance ---- */
typedef struct { uint64_t s; } Rng;
void  rng_seed(Rng *r, uint64_t seed);
uint32_t rng_u(Rng *r);
float rng_f(Rng *r, float a, float b);
int   rng_i(Rng *r, int n);                 /* 0..n-1 */
int   rng_p(Rng *r, float p);               /* yes with chance p */
float rng_n(Rng *r);                        /* bell curve, about -3..3 */

/* ---- a photo, ready for printing ---- */
#define MIPS 4
typedef struct {
    int w, h;
    uint8_t *rgb;                           /* w x h x 3 */
    uint8_t *g[MIPS]; int mw[MIPS], mh[MIPS];   /* evened-out greys, halved each time */
    float light, contrast, chroma, warm, grain, order;   /* 0..1, what the whole photo is like */
    uint32_t seed;                          /* the photo's own number */
} Photo;
int  photo_make(Photo *p, const uint8_t *rgb, int w, int h);    /* copies; scales down to 960 wide */
void photo_free(Photo *p);

/* ---- pieces ---- */
#define MAXPT 48
enum { K_ROUND, K_LONG, K_SLAB, K_ODD, K_THING, K_PATCH, K_KINDS };
typedef struct {
    int kind, n;
    float x[MAXPT], y[MAXPT];               /* the cut, in photo dots */
    float cx, cy, area;                     /* area as a share of the photo */
    float ang, len, wid;                    /* long axis; its angle points at the fat end */
    float score, edge;
    float r, g, b, light, chroma, hue, tex;
    float lo, hi, gam;                      /* how to print it */
    uint64_t bits[48];                      /* 64 x 48 stamp of it, to compare pieces */
} Piece;
#define MAXPIECE 96
typedef struct { Piece p[MAXPIECE]; int n; } Pieces;
void find_pieces(const Photo *ph, Pieces *out);
int  piece_from_poly(const Photo *ph, const float *x, const float *y, int n, Piece *out);   /* blind scissors */

/* ---- a figure: a pile of flat paper ---- */
enum { C_PAPER, C_BLACK, C_RED, C_OCHRE, C_ICE, C_BLUE, C_N, C_NONE = -1 };
extern const uint8_t INK[C_N][3];
enum { S_DOT, S_FINE, S_LINE, S_COARSE };
typedef struct {
    int cut;                                /* which snip it came from, -1: coloured paper */
    int n; float x[MAXPT], y[MAXPT];        /* figure units, y down */
    float m[6];                             /* figure -> photo */
    float lo, hi, gam;
    int col, edge; float ew;                /* paper or tint, rim colour, rim width */
    int screen; float sang, offx, offy;
    int z, grp;
} Part;
enum { G_BODY, G_HEAD, G_FACE, G_HAT, G_ARML, G_ARMR, G_LEGL, G_LEGR, G_PROP, G_N };
#define MAXPART 160
#define MAXCUT 12
typedef struct {
    Part p[MAXPART]; int n;
    float px[G_N], py[G_N];                 /* where each group turns */
    Piece cut[MAXCUT]; int ncut;
    float x0, y0, x1, y1;
    int plan, mood, bg, eyes, heads, legs;
    uint32_t seed;
    char name[48], line[80];
    int stat[4];                            /* nerve, volume, manners, weight */
} Figure;
void figure_make(Figure *f, const Photo *ph, const Pieces *ps, uint32_t seed);
void name_figure(Figure *f, const Photo *ph, Rng *r);
extern const char *PLAN_NAME[]; extern const char *MOOD_NAME[]; extern const char *STAT_NAME[4];
#define NMOOD 14

/* ---- the press ---- */
typedef struct { int w, h; uint8_t *px; } Page;         /* RGB */
void press_block(Page *pg, const float *x, const float *y, int n, int col);
void press_figure(Page *pg, const Figure *f, const Photo *ph, float x, float y, float s);
#endif
