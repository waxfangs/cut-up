/* CUT-UP - writes a see-through picture for the cutter: PNG, 300 dots to the inch, with one note in it */
#ifndef CUTUP_PNG_H
#define CUTUP_PNG_H
#include <stdint.h>
/* rgba: w x h x 4, row by row, `stride` bytes apart. tell(done, u) hears 0..1 now and then; if it returns 1, stop. 0: not written */
int png_write(const char *path, const uint8_t *rgba, int w, int h, int stride, const char *note, int (*tell)(float, void *), void *u);
#endif
