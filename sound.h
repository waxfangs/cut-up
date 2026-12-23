/* CUT-UP - snips, slaps and bent tape notes, all made here (the recipe is kit/flat/snd.py) */
#ifndef CUTUP_SOUND_H
#define CUTUP_SOUND_H
#include <stdint.h>
enum { S_SNIP, S_SLAP, S_THUD, S_LAND, S_WHOOSH, S_TICK, S_POP, S_BLINK, S_CLICK, S_ROLL, S_NUM, S_STAMP, S_KINDS };
void sound_make(int rate);              /* makes every sound, on a thread of its own: anything not ready yet is just silent */
void sound_play(int kind, int p);       /* p: which note */
void sound_bed(int on);                 /* the tape running quietly underneath */
void sound_mix(int16_t *out, int frames);   /* stereo; called by the speaker */
void sound_stop(void);
#endif
