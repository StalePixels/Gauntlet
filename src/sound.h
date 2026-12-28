#ifndef SOUND_H
#define SOUND_H

/* The effects and tunes of the original on the AY. In main memory. The rules
 * play an effect with sound(), in rules.h. */

#include <stdint.h>

void sound_frame(void);                 /* from the interrupt, 50 in a second */
void sound_stop(void);
void sound_load(void);
#define TUNE_NONE 0
#define TUNE_LEVEL 1
#define TUNE_ROOM 2
#define TUNE_TITLE 3
void tune_play(uint8_t n);
uint8_t tune_playing(void);

#endif
