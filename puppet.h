/* CUT-UP - somebody with joints. The figure's pile of paper is printed once, as a stack of loose scraps (one for each run of
 * the same limb), and after that the scraps are only moved and turned: nothing is printed again while they dance.
 * At rest every scrap lies exactly where the press would have put it. */
#ifndef CUTUP_PUPPET_H
#define CUTUP_PUPPET_H
#include "cut.h"
enum { J_PROPL = G_N, J_PROPR, J_N };           /* what's carried goes with the hand that carries it */
#define MAXLAYER 72
typedef struct { int grp, lid, w, h; float x, y; uint32_t *px; } Layer;    /* premultiplied; x, y: its corner, in sprite dots */
typedef struct {
    int n; Layer l[MAXLAYER]; float s;                      /* s: sprite dots per figure unit */
    float px[J_N], py[J_N], cx[J_N], cy[J_N], hh[J_N], lim[J_N];     /* joints, middles, half heights, how far a limb may turn before it comes loose */
    uint8_t has[J_N], onhead;                               /* onhead: this one is nearly all head */
    float fx, fy, w, h;                                     /* where they stand, and their size */
    int lids;
} Puppet;
typedef struct { float a, dx, dy, k; } Joint;               /* turn, shift (page dots), size */
typedef struct {
    float x, y, a, sx, sy;                                  /* the feet on the page; turn round the feet; stretch. sx < 0: facing the other way */
    Joint j[J_N]; float look, looky; int shut;              /* the face slides over the head; eyes shut */
} Pose;
typedef struct { float a, b, c, d, e, f; } Aff;             /* x' = a x + c y + e, y' = b x + d y + f */
void pose_rest(Pose *p, float x, float y);
int  puppet_make(Puppet *o, const Figure *f, const Photo *ph, float s);     /* 0: no memory. o must be empty or made before */
void puppet_free(Puppet *o);
void puppet_groups(const Figure *f, uint8_t *g);             /* which limb every part moves with */
void puppet_joint(const Puppet *p, const Pose *q, int g, Aff *o);
void puppet_point(const Puppet *p, const Pose *q, int g, float *x, float *y);       /* where a joint's middle is on the page now */
/* hats: whose hats to draw on them (0: their own) */
void puppet_draw(Page *pg, const Puppet *p, const Pose *q, const Puppet *hats);
/* any printed thing as a loose scrap. draw prints it onto the page it's given; the box is where to look for it */
typedef void (*DrawFn)(Page *pg, void *u);
int  scrap_make(Layer *o, DrawFn draw, void *u, int x0, int y0, int x1, int y1);
void scrap_draw(Page *pg, const Layer *l, const Aff *m);
void scrap_at(Page *pg, const Layer *l, float x, float y, float a, float k);        /* its middle at x, y */
void scrap_free(Layer *l);
void puppet_stop(void);
#endif
