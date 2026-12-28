/* Text on the tilemap, for all banks: in main memory. */

#include <string.h>
#include "../game.h"
#include "words.h"

uint8_t *text_at(uint8_t x, uint8_t y)
{
    return MAP_AT + ((uint16_t)(y + 4) * 80) + ((x + 4) << 1);
}

/* c is a character of the font, or TEXT_NONE for nothing. */
void text_put(uint8_t x, uint8_t y, uint8_t c, uint8_t colour)
{
    uint8_t *p = text_at(x, y);

    p[0] = c == TEXT_NONE ? T_CLEAR : c - 0x20 + T_FONT;
    p[1] = colour << 4;
}

void text_window(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    uint8_t *p, i;

    for (; h; --h, ++y)
        for (p = text_at(x, y), i = w; i; --i) {
            *p++ = T_BLACK;
            *p++ = 0;
        }
}

void text_clear(void)
{
    memset(MAP_AT, 0, 2560);
}

/* n characters of the original, from an address of the game. */
uint16_t text_orig(uint8_t x, uint8_t y, uint8_t n, uint16_t at, uint8_t colour)
{
    for (; n; --n)
        text_put(x++, y, orig_get(at++), colour);
    return at;
}

