#ifndef WORDS_H
#define WORDS_H

#include <stdint.h>

#define MAP_AT ((uint8_t *)0x6000)
#define T_CLEAR 0                       /* the numbers of the pictures of the tilemap */
#define T_BLACK 1
#define T_FONT 2                        /* from the space */

uint8_t *text_at(uint8_t x, uint8_t y);

/* n characters of the original, from an address of the game. Returns the next. */
uint16_t text_orig(uint8_t x, uint8_t y, uint8_t n, uint16_t at, uint8_t colour);

#endif
