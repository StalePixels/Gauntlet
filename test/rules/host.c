/* The rules on this computer, for test/rules/rules.py. */
#include "../../src/rules/rules.h"

static uint32_t seed;
uint16_t heard[256];
uint32_t heard_count;
uint32_t asked;

void seed_set(uint32_t n) { seed = n; heard_count = asked = 0; }
#ifndef OWN_CHANCE
static uint8_t next(void) { ++asked; seed = seed * 1103515245u + 12345u; return seed >> 16; }
uint8_t chance(void) { return next(); }
uint8_t chance_r(void) { return next() & 0x7F; }
#endif
void sound(uint8_t n) { heard[heard_count++ & 255] = n; }
uint32_t world_size(void) { return sizeof world; }
