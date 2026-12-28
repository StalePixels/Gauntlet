/* Random numbers. In main memory. */

#include "rules.h"

uint16_t chance_a = 0x4E45, chance_b = 0x5854;

uint8_t chance(void)
{
    uint16_t t = chance_a ^ (chance_a << 5);

    chance_a = chance_b;
    chance_b ^= (chance_b >> 1) ^ t ^ (t >> 3);
    return (uint8_t)chance_b;
}

uint8_t chance_r(void)
{
    return chance() & 0x7F;
}

/* Once before a pass: the time of the player goes in. */
void chance_stir(uint8_t n)
{
    chance_a += n;
    if (!(chance_a | chance_b))
        chance_b = 1;
}
