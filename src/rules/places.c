/* Places and cells. In main memory: the rules and the levels both use them. */

#include "rules.h"

#define NOT(bits) ((uint8_t)~(bits))

uint16_t cell_up(uint16_t at) { return (at - 32) & 1023; }
uint16_t cell_down(uint16_t at) { return (at + 32) & 1023; }
uint16_t cell_left(uint16_t at) { return (at & 0x3E0) | ((at - 1) & 31); }
uint16_t cell_right(uint16_t at) { return (at & 0x3E0) | ((at + 1) & 31); }

uint16_t cell_side(uint16_t at, uint8_t n)
{
    switch (n) {
    case 0: return cell_up(at);
    case 1: return cell_right(at);
    case 2: return cell_down(at);
    }
    return cell_left(at);
}

uint16_t cell_beside(uint16_t at, uint8_t bits)
{
    if (bits & 0x01) return cell_up(at);
    if (bits & 0x02) return cell_right(cell_up(at));
    if (bits & 0x04) return cell_right(at);
    if (bits & 0x08) return cell_right(cell_down(at));
    if (bits & 0x10) return cell_down(at);
    if (bits & 0x20) return cell_left(cell_down(at));
    if (bits & 0x40) return cell_left(at);
    return cell_left(cell_up(at));
}

/* The bit of the cell beside a wall, for the side of that wall. */
const uint8_t wall_bits[6] = { 4, 8, 1, 2, 4, 8 };

uint8_t is_wall(uint8_t c)
{
    c &= 0x7F;
    return c && c <= C_WALL_ALONE;
}

/* Writes a cell. When a wall goes, the walls beside it lose that side. */
void cell_put(uint16_t at, uint8_t c)
{
    uint8_t was = cells[at], n;
    uint16_t to;

    cells[at] = c;
    if (!is_wall(was))
        return;
    for (n = 0; n < 4; ++n) {
        to = cell_side(at, n);
        if (!is_wall(cells[to]))
            continue;
        cells[to] &= NOT(wall_bits[n]);
        if (!(cells[to] & 0x7F))
            cells[to] |= C_WALL_ALONE;
    }
}

void wall_remove(uint16_t at)
{
    cell_put(at, 0);
}

uint8_t distance(uint8_t a, uint8_t b)
{
    a = (a - b) & 0x7F;
    ahead = a < 64;
    return ahead ? a : 128 - a;
}

/* The first monster in the list on a place of 4 x 4. A monster above the top
 * edge does not count for a place under it: a fault of the original. */
#ifndef __SDCC
uint8_t monster_at(uint8_t x, uint8_t y)
{
    uint8_t n, top = (y - 3) & 0x7F;
    monster_t *m = monster;

    x = (x - 3) & 0x7F;
    for (n = 0; n < monsters; ++n, ++m)
        if (((m->x - x) & 0x7F) < 7 && m->y >= top && m->y - top < 7)
            return n;
    return NOBODY;
}
#else
/* The same. Most of the time of a pass went into it. yx has y in its high byte. */
uint8_t monster_search(uint16_t yx) __z88dk_fastcall __preserves_regs(iyl,iyh) __naked
{
    (void)yx;
__asm
    ld a,l
    sub 3
    and 0x7f
    ld d,a                  ; left
    ld a,h
    sub 3
    and 0x7f
    ld e,a                  ; top
    ld a,(_monsters)
    or a
    jr z,monster_none
    ld b,a
    ld hl,0x4400
monster_next:
    ld a,(hl)
    sub d
    and 0x7f
    cp 7
    jr c,monster_column
monster_on:
    add hl,4
    djnz monster_next
monster_none:
    ld l,0xff
    ret
monster_column:
    inc l
    ld a,(hl)
    dec l
    sub e
    jr c,monster_on
    cp 7
    jr nc,monster_on
    ld a,(_monsters)
    sub b
    ld l,a
    ret
__endasm;
}
#endif

void monster_remove(uint8_t n)
{
    --monsters;
    monster[n] = monster[monsters];
    monster_went[n] = monster_went[monsters];
}

void monsters_clear(uint8_t x, uint8_t y)
{
    uint8_t n;

    while ((n = monster_at(x, y)) != NOBODY)
        monster_remove(n);
}

