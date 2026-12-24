/* CUT-UP - everybody's own music. A drone and a loop of tape, made from who they are: the letters of the name are the tune,
 * the mood is the scale and the instrument's temper, weight is how low, nerve how steadily the tape runs, manners how much
 * room is left, volume how much there is of it. Idle, the tape runs at half speed; dancing winds it up; sleep lets it run down.
 * Everyone shares one A, so any two people fit together. */
#ifndef CUTUP_SONG_H
#define CUTUP_SONG_H
typedef struct { char name[48]; int mood, stat[4]; float bpm; int even; } Tune;     /* bpm 0: their own. even: tuned to be with somebody */
enum { TAPE_STOP, TAPE_SLEEP, TAPE_IDLE, TAPE_DANCE };
void song_rate(int rate);
void song_enter(int slot, const Tune *t);       /* slot 0 or 1. Composed on a thread of its own, faded in when it's ready; also when it changes */
void song_leave(int slot);                      /* the tape runs out */
void song_tape(int slot, int how);
void song_bend(float k);                        /* a thumb on the reel: 1 is as it was */
void song_say(int slot, int n);                 /* n syllables, mumbled out of their own tape */
void song_hiccup(int slot);
float song_bpm(const Tune *t);
/* beats danced so far, never backwards; how often the tape slipped. 0: nothing's running, count for yourself */
int  song_beat(int slot, double *beat, int *slips);
void song_mix(float *l, float *r, int n);       /* adds to it; called by the speaker */
void song_stop(void);
#endif
