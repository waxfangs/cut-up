/* CUT-UP - the people you kept. One file each: people/0001.who
 *
 * A file is "CUTUP-1\n" and then boxes: four letters, length, contents, checksum. Unknown boxes are skipped, so
 * old files stay readable when new boxes are added.
 *   HEAD  number, when, name, line, mood, the four numbers, background, what they look like from afar (Sig)
 *   NORN  the 64 x 64 picture for the norns, and which limb each dot belongs to
 *   TILE  their square on the wall
 *   FIGU  the figure itself      FOTO  the photo they were cut from
 * Sending somebody to the norns needs only HEAD and NORN: keep_norns() reads just those. */
#ifndef CUTUP_KEEP_H
#define CUTUP_KEEP_H
#include "cut.h"
#define TW 341
#define TH 352
typedef struct { int id; int64_t when; char name[48], line[96]; int mood, stat[4], bg; Sig sig; } Who;
int  keep_open(const char *dir);        /* looks through the folder; how many there are */
int  keep_count(void);
const Who *keep_who(int i);             /* the i-th on the wall, oldest first; 0 if there's no such person */
int  keep_place(int id);
int  keep_next(void);                   /* the number the next one gets */
const Sig *keep_sigs(int *n);           /* everyone on the wall, for the judge */
int  keep_known(const char *name);
int  keep_save(const Figure *f, const Photo *ph, const uint8_t *tile);      /* their number, or 0: it couldn't be written */
int  keep_tile(int id, uint8_t *tile);  /* TW x TH x 3 */
int  keep_load(int id, Figure *f, Photo *ph);   /* ph: photo_free it afterwards */
int  keep_norns(int id, Who *w, Small *s);
int  keep_let_go(int id);               /* moves the file to people/let-go: nothing is erased */
int  keep_bring_back(int id);           /* and back again */
#endif
