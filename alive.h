/* CUT-UP - out of the poster and onto the stage: they stand about, get poked, dance, eat photos, have visitors, fall asleep.
 * Runs on the stage's worker (stage.c, JOB_ALIVE), twelve poses a second. main.c only passes on the buttons. */
#ifndef CUTUP_ALIVE_H
#define CUTUP_ALIVE_H
#include "cut.h"
enum { DO_NOTHING, DO_POKE, DO_DANCE, DO_VISITOR, DO_GOODBYE, DO_HUNGRY, DO_FOOD, DO_LEFTOVERS, DO_NOFOOD, DO_FASTER, DO_SLOWER, DO_LEAVE, DO_FLIP };
void alive_press(int what);
int  alive_pressed(void);               /* the next one waiting, or 0. For cutout.c, which shares the queue */
int  alive_parked(void);                /* 1: waiting for dinner, standing still, so the main thread may draw them. -1: not now */
void alive_table(Page *pg, int live, const char *big, const char *small);     /* the finder, with somebody hungry looking over the edge. Only while parked */
int  alive_run(Page *pg, const Figure *f, const Photo *ph, int id);
#endif
