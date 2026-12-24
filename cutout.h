/* CUT-UP - CUT OUT: somebody as a real paper puppet. Their limbs on one sheet with borders, tabs and holes for brass fasteners,
 * made for Cricut's Print Then Cut on letter paper: CUT/0003-two-left-feet.png, see-through, 300 dots to the inch, trimmed.
 * Or as a sheet of stickers, whole, in a few sizes: CUT/0003-two-left-feet-stickers.png.
 * Runs on the stage's worker (JOB_CUT) and shares the stage's buttons (alive_press): DO_FLIP, DO_LEAVE. */
#ifndef CUTUP_CUTOUT_H
#define CUTUP_CUTOUT_H
#include "cut.h"
#define SHEET_W 2025            /* 6.75 x 9.25 in: what Print Then Cut takes on letter paper, on every machine that has it */
#define SHEET_H 2775
#define MAXLIMB 9
typedef struct {
    uint8_t mine[MAXPART]; int grp, front; float jx, jy;            /* which parts; in front of the body? where it turns (figure units) */
    int w, h; float s, ox, oy; float *f;                               /* its shape in cells: > 0 is paper, in cells from the edge */
    int turned, px, py;                                             /* where it lies on the sheet, in cells */
} Limb;
typedef struct { Limb l[MAXLIMB]; int n, stickers; float s; uint8_t *rgba; int x0, y0, w, h; char note[200]; } Sheet;     /* l[0] is the body. s: cells per unit. x0..h: the used part, in dots */
int  sheet_plan(Sheet *o, const Figure *f, int stickers);          /* 0: no memory */
int  sheet_print(Sheet *o, const Figure *f, const Photo *ph, int i);    /* limb i onto the sheet */
void sheet_trim(Sheet *o);
void sheet_free(Sheet *o);
int  cutout_run(Page *pg, const Figure *f, const Photo *ph, int id);    /* 0: it couldn't */
#endif
