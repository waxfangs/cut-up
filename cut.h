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
enum { K_ROUND, K_LONG, K_SLAB, K_ODD, K_THING, K_PATCH, K_EYE, K_MOUTH, K_NOSE, K_FACE, K_KINDS };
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
typedef struct { Piece p[MAXPIECE]; int n, nface; } Pieces;
void find_pieces(const Photo *ph, Pieces *out);
void find_faces(const Photo *ph, Pieces *out);         /* adds to what's there */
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
    struct { float x, y, r; int open; } eye[24]; int neye;   /* for the norns, which can't draw small eyes by itself */
    int plan, mood, bg, eyes, heads, legs;
    uint32_t seed;
    char name[48], line[96];
    int stat[4];                            /* nerve, volume, manners, weight */
} Figure;
/* what the judge thinks of somebody */
enum { V_YES, V_APART, V_FACELESS, V_THIN, V_LUMP, V_NOPHOTO, V_INVISIBLE, V_CROWDED, V_SEEN, V_N };
const char *verdict_words(int why, int i);
typedef struct { uint64_t mask[4]; uint8_t plan, bg, hue[2]; } Sig;      /* a 16 x 16 outline to tell people apart */
typedef struct { float score, photo; int why; Sig sig; } Verdict;
float sig_alike(const Sig *a, const Sig *b);                             /* 0..1 */
Verdict judge(const Figure *f, const Photo *ph, const Sig *known, int nknown);
/* the norns' picture: 64 x 64, 0..15, 255 = nothing there; grp says which limb a dot belongs to */
typedef struct { uint8_t v[64 * 64], grp[64 * 64]; int w, h; } Small;
void small_figure(Small *o, const Figure *f, const Photo *ph, int H);
/* one audition: call with i = 0, 1, 2 ... CASTING-1. Keeps the best so far in best. */
#define CASTING 40
typedef struct { Figure now, best; Verdict vnow, vbest; int nbest, of; } Casting;     /* of: how many are shown ("2 OF 3"); 0: all of them */
void cast_one(Casting *c, int i, const Photo *ph, const Pieces *ps, uint32_t seed, const Sig *known, int nknown);

void figure_make(Figure *f, const Photo *ph, const Pieces *ps, uint32_t seed);
void name_figure(Figure *f, const Photo *ph, Rng *r);
int  they_say(const char *o[4], char *room, int n, int kind, const char *name, int mood, const int *stat, Rng *R);     /* on the stage. kind 0: standing there, 1: poked */
void dance_name(char *o, int n, uint32_t seed);
extern const char *PLAN_NAME[]; extern const char *MOOD_NAME[]; extern const char *STAT_NAME[4];
#define NMOOD 14

/* ---- the press ---- */
typedef struct { int w, h; uint8_t *px; } Page;         /* RGB */
extern float press_grain;                                /* 1 on the screen. Only cutout.c changes it, and puts it back */
void press_cover(uint8_t *m, int bw, int bh, const float *x, const float *y, int n);      /* sets m */
void press_rim(uint8_t *m, int bw, int bh, const float *x, const float *y, int n, float r); /* adds to m */
void press_block(Page *pg, const float *x, const float *y, int n, int col);
float press_text(Page *pg, int font, const char *t, float x, float y, float size, int col, int align);
void press_part1(Page *pg, const Part *p, const Photo *ph, float x, float y, float s);
void press_figure(Page *pg, const Figure *f, const Photo *ph, float x, float y, float s);

/* ---- the pictures of thinking ---- 1024 x 768, all of it real: these are the pieces and people it is considering */
void show_paper(Page *pg);                                                       /* clean paper; keep a copy, it's the slowest bit */
void show_print(Page *pg, const Photo *ph, float done);                          /* 0..1: the photo goes through the press */
void show_look(Page *pg, const Photo *ph, const Pieces *ps, int found, int tick);   /* the first `found` pieces, the last one being cut */
enum { POSE_IN, POSE_STAND, POSE_VERDICT, POSE_OUT };
void show_cast(Page *pg, const Photo *ph, const Casting *c, int i, int pose, int tick);   /* audition i; i == CASTING: this one */
void show_meet(Page *pg, const Photo *ph, const Figure *f, int step, int tick);  /* 0 nobody's name yet .. 7 all of it */
/* the table, the photo and the tools, for scenes.c */
void show_table(Page *pg, int left, int right);
void show_photo(Page *pg, const Photo *ph);
void show_spot(const Photo *ph, float u, float v, float *x, float *y);           /* photo dots -> where they lie on the page */
void show_seg(Page *pg, float ax, float ay, float bx, float by, float w, int col);
void show_dashes(Page *pg, const Photo *ph, const Piece *c, int tick, float w, int col);
void show_scissors(Page *pg, float tipx, float tipy, float rot, float open);
float show_shrink(int font, const char *t, float size, float w);                 /* the size at which t fits in w */
#endif
