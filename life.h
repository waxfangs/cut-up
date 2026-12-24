/* CUT-UP - what they remember. One small file each, next to the people but never inside their own file: people/life/0001.life
 * If it's lost or damaged they only forget; they themselves are safe. */
#ifndef CUTUP_LIFE_H
#define CUTUP_LIFE_H
#include <stdint.h>
#define FRIENDS 16
typedef struct {
    int id; int64_t first, last;            /* first time on the stage, and the last */
    int outings, pokes, dances, meals, visits, learned, fond;       /* fond: -20..20 */
    int last_meal;                          /* 0: none, else the kind of meal + 1 */
    struct { int id, feel; } pal[FRIENDS];  /* -5..5 */
} Life;
void life_open(const char *people);
int  life_load(int id, Life *l);            /* 0: a clean start (and l is one) */
int  life_save(const Life *l);
int  life_feel(const Life *l, int id);
void life_meet(Life *l, int id, int by);    /* they got on better, or worse */
#endif
