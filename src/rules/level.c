/* The levels: which one comes next, how the 512 bytes of the disk become a
 * map, and what the game adds to it. docs/map.md has the format. */

#include <string.h>
#include "rules.h"

static int16_t place;           /* where the line is */
static uint8_t kind;            /* of the line: the top 3 bits */
static uint8_t thing;           /* what `put` writes */

static void wall_put(uint16_t at)
{
    uint8_t n, joins = 0, c;
    uint16_t to;

    for (n = 0; n < 4; ++n) {
        to = cell_side(at, n);
        c = cells[to];
        if (!is_wall(c))
            continue;
        if ((c & 0x7F) == C_WALL_ALONE)
            c &= C_TRAPPED;
        cells[to] = c | wall_bits[n];
        joins |= wall_bits[n + 2];
    }
    if (!joins)
        joins = C_WALL_ALONE;
    if (kind == 0xC0)
        joins |= C_TRAPPED;
    cells[at] = joins;
}

static void put(uint16_t at)
{
    uint8_t x = (at & 31) << 2, y = (at >> 5) << 2;
    monster_t *m;

    if (thing == 0x3F) {
        world.start_x = x;
        world.start_y = y;
    } else if (thing >= 0x40) {
        m = &monster[monsters++];
        m->x = x;
        m->y = y;
        m->look = (((thing >> 1) & 0x1C) | (thing & 3)) << 3;
        m->flags = chance() & 0xC0;
    }
    cell_put(at, thing < 0x3F ? thing : 0);
}

static void line_put(void)
{
    if (kind >= 0xC0) {
        wall_put(place);
        return;
    }
    thing = kind == 0x80 ? C_DOOR : kind == 0x40 ? C_DOOR + 1 : C_EXIT;
    put(place);
}

/* Lines of walls, doors and exits. Two bytes of one kind are a place. Another
 * byte is a line from there: 3 bits of direction, 5 bits of length less 1. */
static void lines(const uint8_t *b, uint8_t n)
{
    uint8_t same, way, i;

    while (n) {
        for (same = 1; same < n && same < 4 && !((b[same] ^ b[0]) & 0xE0); ++same)
            ;
        if (same == 2 || same == 4) {
            kind = b[0] & 0xE0;
            place = ((uint16_t)(b[1] & 31) << 5) | (b[0] & 31);
            line_put();
            b += 2;
            n -= 2;
            continue;
        }
        way = b[0] >> 5;
        if (kind < 0xC0 && kind != 0x20)
            kind = way & 2 ? 0x80 : 0x40;
        for (i = (b[0] & 31) + 1; i; --i) {
            place += tables.line_step[way];
            line_put();
        }
        ++b;
        --n;
    }
}

/* The things: 0x80 up skips cells, below 0x13 repeats the last thing, and any
 * other byte is a thing. */
static void things(const uint8_t *b, uint16_t n)
{
    uint16_t at = 0;
    uint8_t v;

    thing = 0;
    for (; n; --n) {
        v = *b++;
        if (v & 0x80) {
            at += (v & 0x7F) + 1;
        } else if (v >= 0x13) {
            uint8_t t = v;
            thing = t;
            put(at++);
            thing = t;
        } else {
            for (++v; v; --v)
                put(at++);
        }
    }
}

static void one_exit(void)
{
    uint16_t at;
    uint8_t n = 0, keep;

    for (at = 0; at < MAP; ++at)
        if (cells[at] == C_EXIT)
            ++n;
    do
        keep = chance() & 63;
    while (keep >= n);
    ++keep;
    for (at = 0; n; ++at)
        if (cells[at] == C_EXIT) {
            if (n != keep)
                cells[at] = 0;
            --n;
        }
}

static void hide(uint8_t what)
{
    uint16_t at;

    do {
        at = chance();
        at |= (uint16_t)(chance() & 3) << 8;
    } while (cells[at] || monster_at((at & 31) << 2, (at >> 5) << 2) != NOBODY);
    cells[at] = what;
}

static void extras(void)
{
    uint8_t n, c, r;

    if (world.level < 8)
        return;
    c = world.power_chance;
    if (world.now & W_TREASURE)
        c >>= 1;
    if (chance() >= c) {
        do
            n = chance() & 7;
        while (n >= 6);
        hide(C_POWER + n);
        world.goes |= G_POWER_HERE;
    }
    if (world.now & W_TREASURE)
        return;
    do
        n = chance() & 15;
    while (!n || n >= world.things_most);
    for (; n; --n) {
        r = chance();
        c = r < world.poison_chance ? C_POISON : r & 3 ? C_CIDER : C_FOOD;
        hide(c);
    }
}

/* Death comes first in the list, so that each has a counter in `drained`. */
static void deaths_first(void)
{
    uint8_t n, to = 0;
    monster_t m;

    for (n = 0; n < monsters; ++n)
        if ((monster[n].look & 0xE0) == M_DEATH) {
            m = monster[n];
            monster[n] = monster[to];
            monster[to++] = m;
        }
}

static uint8_t swap_bits(uint8_t c, uint8_t a, uint8_t b)
{
    uint8_t r;

    if ((c & 0x7F) >= C_WALL_ALONE)
        return c;
    r = c & ~(a | b);
    if (c & a)
        r |= b;
    if (c & b)
        r |= a;
    return r;
}

/* Mirrors the map. Column 0, the wall at the edge, stays where it is. */
static void turn(uint8_t down)
{
    uint8_t i, j, t;
    uint16_t a, b;
    monster_t *m = monster;

    for (i = 0; i < 32; ++i)
        for (j = 0; j <= 16; ++j) {
            a = down ? (uint16_t)j << 5 | i : (uint16_t)i << 5 | j;
            b = down ? (uint16_t)(-j & 31) << 5 | i : (uint16_t)i << 5 | (-j & 31);
            t = down ? swap_bits(cells[a], 1, 4) : swap_bits(cells[a], 2, 8);
            if (a != b)
                cells[a] = down ? swap_bits(cells[b], 1, 4) : swap_bits(cells[b], 2, 8);
            cells[b] = t;
        }
    if (down)
        world.start_y = -world.start_y & 0x7C;
    else
        world.start_x = -world.start_x & 0x7C;
    for (i = monsters; i; --i, ++m)
        if (down)
            m->y = -m->y & 0x7C;
        else
            m->x = -m->x & 0x7C;
}

static uint8_t bcd_11(void)
{
    uint8_t n;

    do
        n = chance() & 15;
    while (n >= 11);
    return n;
}

void level_choose(void)
{
    uint8_t n, i;

    world.quiet = world.now = world.goes = world.bags = 0;
    if (world.level < 8) {
        world.map = world.last_map = world.level;
        return;
    }
    if (!--world.treasure_in) {
        world.treasure_in = (chance() & 3) + 3;
        world.now |= W_TREASURE;
        n = bcd_11();
        world.clock = 0x20 + (n < 10 ? n : 0x10);
        world.map = bcd_11() + 118;
        world.clock_part = 12;
        return;
    }
    if (world.level == 8 && world.first_map >= 8) {
        world.map = world.last_map = world.first_map;
        return;
    }
    world.turned = chance();
    do {
        do
            n = chance() & 0x7F;
        while (n >= 0x6D);
        n += 8;
        for (i = 0; i < 16 && world.recent[i] != n; ++i)
            ;
    } while (i < 16);
    memmove(world.recent + 1, world.recent, 15);
    world.recent[0] = n;
    world.map = world.last_map = n;
}

void level_make(const uint8_t *s)
{
    uint16_t rest;
    uint8_t n;

    world.flags = s[1];
    world.colours = s[2];
    if (s[1] & 1)
        world.now |= W_HURT;
    if (s[1] & 2)
        world.now |= W_STUN;
    memset(cells, 0, MAP);
    monsters = shots = 0;
    kind = 0;
    n = s[3];
    lines(s + 4, n);
    lines(tables.edges, s[1] & 0x80 ? 3 : 4);
    rest = (uint8_t)(s[0] - n - 4);
    if (!rest)
        rest = 256;
    if ((s[2] & 0x80) && s[0] >= (uint8_t)(n + 4))
        rest += 256;
    things(s + 4 + n, rest);
    if (s[1] & 4)
        one_exit();
    extras();
    deaths_first();
    if (world.level >= 8) {
        if (world.turned & 2)
            turn(0);
        if (world.turned & 1)
            turn(1);
    }
}
