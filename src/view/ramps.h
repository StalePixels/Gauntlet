#ifndef RAMPS_H
#define RAMPS_H

/* The program's own colours and the floor. */

#include <stdint.h>

extern const uint8_t floor_picture[256];
void walls_colour(uint8_t n);

/* Text: 8 colours, in the order of the Spectrum, each a palette of 16. */
extern const uint8_t text_ramps[8][16];

#endif
