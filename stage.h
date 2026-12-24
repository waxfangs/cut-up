/* CUT-UP - the stage. One worker does all the slow things (thinking, cutting, saving) and hands over whole pictures;
 * main.c only shows the newest one and listens to the buttons, so the screen can never freeze on a hard photo. */
#ifndef CUTUP_STAGE_H
#define CUTUP_STAGE_H
#include "cut.h"
#define SW 1024
#define SH 768
enum { JOB_NONE, JOB_THINK, JOB_KEEP, JOB_LETGO, JOB_VIEW, JOB_ALIVE, JOB_CUT };
enum { SAY_NONE, SAY_MEET, SAY_KEPT, SAY_GONE, SAY_NOTKEPT, SAY_VIEW, SAY_CANTREAD, SAY_FAILED, SAY_BACK };     /* how the last job ended */
int  stage_start(void);
void stage_photo(const uint8_t *rgba, int w, int h);    /* before JOB_THINK */
void stage_job(int job, int id);                        /* only when stage_busy() is 0 */
int  stage_busy(void);
int  stage_said(void);
int  stage_kept(void);                                  /* the number of the one just kept */
void stage_hurry(void);                                 /* on to the next part */
int  stage_picture(uint8_t *px);                        /* 1 and the newest picture (SW x SH x 3), or 0: nothing new */
const char *stage_doing(void);                          /* for the log, if the worst happens */
int  stage_stop(void);                                  /* 0: it wouldn't stop in time */

/* for scenes.c, alive.c and cutout.c */
extern Page clean;                                      /* plain paper */
int  put(Page *pg, int poses);                          /* show this for so many twelfths of a second. 1: leave */
int  hold(void);                                        /* a twelfth of a second with nothing new to see. 1: leave */
int  stage_meal(Photo *o);                              /* the newest photo, for somebody hungry (alive.c). photo_free it */
void ev(int sound, int p);                              /* a sound that goes with the next picture */
int  hurried(void);

/* scenes.c */
int  scene_start(void);
int  scene_cut(Page *pg, const Photo *ph, const Figure *f);
int  scene_kept(Page *pg, int full);
int  scene_gone(Page *pg, const Photo *ph, const Figure *f, uint32_t seed);
void scene_view(Page *pg, const Photo *ph, const Figure *f, int sure);
void scene_tile(uint8_t *tile, const Photo *ph, const Figure *f);
void finder_still(Page *pg, int live, int number, int kept, uint32_t seed, const char *big, const char *small);
void finder_hold(Page *pg);                             /* the button was heard */
void finder_live(Page *pg, const uint8_t *rgba, int w, int h);
void wall_strip(Page *pg, int sel, int count, int back);        /* back: somebody was just let go, and X brings them back */
void wall_mark(Page *pg, int slot, int tick);
void wall_empty(Page *pg);
void banner(Page *pg, const char *t);
#endif
