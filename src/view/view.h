#ifndef VIEW_H
#define VIEW_H

/* Inside the bank view. */

#include <arch/zxn.h>
#include "game.h"

/* The numbers of the sprite pictures. */
#define P_MONSTER 0                     /* 24 for each kind: 3 steps of 8 directions */
#define P_HERO 144                      /* 32 for each: 24 of the walk, 8 of the turn */
#define P_APPEAR 272                    /* 6 */
#define P_FLY 278                       /* 8 for each character */
#define P_HIT 310
#define P_ROCK 311                      /* 3 */
#define PATTERNS 314

/* The 16 colours that a picture has: a slice of the sprite palette, in the
 * order of the sets in gfx/pictures.json. */
#define SLICE_HERO 6
#define SLICE_APPEAR 10
#define SLICE_SHOT 11
#define SLICE_DARK 15

void sprites_make(void);                /* the patterns, once */
void sprites_pass(uint8_t set);
void text_start(void);
void text_colours(void);

#endif
