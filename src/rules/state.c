/* The state of the game. It is in main memory: all banks read it. */

#include "rules.h"

#ifndef __SDCC                          /* rules.h has their places on the Next */
uint8_t cells[MAP];
monster_t monster[MONSTERS];
uint8_t drained[128];
uint8_t monster_went[MONSTERS];
#endif
player_t player[2];
world_t world;
uint8_t monsters;
uint8_t shot_room[12 + 4 * (SHOTS + 2)];
uint8_t shots;
shot_t wish[16];
uint8_t ahead;
was_t player_was[2], shot_was[SHOTS + 2], view_was;
tables_t tables;
