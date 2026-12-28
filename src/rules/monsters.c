/* The monsters, and the generators that make them. */

#include <string.h>
#include "rules.h"

static uint8_t touches(uint8_t who, uint8_t x, uint8_t y)
{
    player_t *p = &player[who];

    return ((p->x + 3 - x) & 0x7F) < 7 && ((p->y + 3 - y) & 0x7F) < 7;
}

static uint8_t to_x, to_y;      /* from the monster to the player, signed */
static uint8_t range;             /* the sum of both, without the signs */

static void aim(uint8_t who, monster_t *m)
{
    range = distance(m->x, player[who].x);
    to_x = ahead ? range : -range;
    to_y = distance(m->y, player[who].y);
    range += to_y;
    if (!ahead)
        to_y = -to_y;
}

/* The direction to a player. to_x and to_y are from him to the monster. */
static uint8_t direction(void)
{
    if (!to_y)
        return to_x & 0x80 ? 2 : 6;
    if (!to_x)
        return to_y & 0x80 ? 4 : 0;
    if (to_x & 0x80)
        return to_y & 0x80 ? 3 : 1;
    return to_y & 0x80 ? 5 : 7;
}

#define AT_NOBODY 0
#define AT_ONE 1
#define AT_TWO 2
#define AT_NEAR 3

static uint8_t whom(void)
{
    player_t *a = &player[0], *b = &player[1];

    if (b->powers & P_DEAD)
        return a->hidden ? AT_NOBODY : AT_ONE;
    if (!a->hidden && !(a->news & N_GONE))
        return b->hidden || (b->news & N_GONE) ? AT_ONE : AT_NEAR;
    return b->hidden ? AT_NOBODY : AT_TWO;
}

static uint8_t target;

static uint8_t think(monster_t *m)
{
    uint8_t r, d, x, y, was;

    if (target == AT_NOBODY) {
        r = chance();
        d = m->look - 1;
        if (r >= 0x55)
            ++d;
        if (r >= 0xAA)
            ++d;
        range = 13;
        return d & 7;
    }
    aim(target == AT_TWO, m);
    if (target == AT_NEAR) {
        x = to_x;
        y = to_y;
        was = range;
        aim(1, m);
        if (range >= was) {
            to_x = x;
            to_y = y;
            range = was;
        }
    }
    return direction();
}

static uint8_t blocked(uint8_t x, uint8_t y)
{
    uint16_t at = AT(x, y);

    if (cells[at])
        return 1;
    if (x & 3) {
        if (cells[cell_right(at)])
            return 1;
        if ((y & 3) && cells[cell_down(cell_right(at))])
            return 1;
    }
    return (y & 3) && cells[cell_down(at)];
}

/* A monster hits as strong as it was before the potion of this pass. */
static uint8_t look_was;

static uint8_t strength_hurt(player_t *p, uint8_t from)
{
    return p->hurt[from + (look_was & 8 ? 1 : look_was & 0x10 ? 2 : 0)];
}

/* A monster walked into player `who`. Returns 1 when it is gone. */
static uint8_t touch(uint8_t n, uint8_t who)
{
    monster_t *m = &monster[n];
    uint8_t kind = m->look & 0xE0, *d;

    world.quiet = 0;
    m->flags &= ~MF_HIDDEN;
    if (kind == M_GHOST) {
        health_less(who, strength_hurt(&player[who], 0));
        sound(0);
        monster_remove(n);
        return 1;
    }
    m->flags &= ~MF_BLOCKED;
    if (kind == M_DEATH) {
        d = &drained[((n << 1) & 0x7E) + (who ? 0 : 1)];
        *d += 4;
        if (*d >= 200) {
            monster_remove(n);
            return 1;
        }
        health_less(who, 4);
        sound(2);
    } else if (!(m->flags & 3)) {
        m->flags |= 2;
        sound(10);
        health_less(who, strength_hurt(&player[who], 3));
    }
    return 0;
}

/* Asks for a shot when a player is on a line with the demon. The original
 * compares the wrong number here, so the first demon of a direction has it,
 * and the way it looks does not matter. */
static void demon(monster_t *m)
{
    uint8_t who, way = m->look & 7, dx, dy;
    player_t *p = player;
    shot_t *w;

    for (who = 0; who < 2; ++who, ++p) {
        if (p->news & N_GONE)
            continue;
        dx = distance(p->x, m->x);
        dy = distance(p->y, m->y);
        if (way & 1 ? (uint8_t)(dy - dx + 2) >= 5 : (way & 3 ? dy : dx) >= 3)
            continue;
        w = &wish[way + (who << 3)];
        if (w->x == 0xFF) {             /* free: x is the first byte of a wish */
            w->x = 0;
            w->y = m->x;
            w->dir = m->y;
            w->flags = m->look;
        }
        return;
    }
}

static uint8_t lob_small;

/* The steps of a rock over `big`, and in lob_small those over the other way. */
static uint8_t lob_step, lob_count;
static uint8_t lob(uint8_t big, uint8_t small)
{
    uint8_t s;
    uint16_t sum;

    lob_step = (((uint8_t)(big - 1) >> 4) + 1) & 7;
    if (!lob_step)
        return 0;
    s = big + (lob_step >> 1);
    lob_count = s / lob_step;
    if (lob_count & 16)
        lob_count = 15;
    sum = (uint8_t)(small + (lob_count >> 1));
    lob_small = sum / lob_count;
    return 1;
}

static void lobber(monster_t *m)
{
    uint8_t r = chance_r(), dx, dy, signs = 0;
    player_t *p = player;
    shot_t *s;

    if (r >= 7)
        return;
    if (!(r & 1)) {
        if (p->news & N_GONE)
            return;
        if (p->hidden)
            r = 1;
    }
    if (r & 1) {
        ++p;
        if ((p->news & N_GONE) || p->hidden)
            return;
    }
    dx = distance(p->x, m->x) << 1;
    if (!ahead)
        signs = 0x08;
    dy = distance(p->y, m->y) << 1;
    if (!ahead)
        signs |= 0x80;
    s = SHOT(shots);
    if (dy < dx) {
        if (!lob(dx, dy))
            return;
        s->dir = lob_small << 4 | lob_step | signs;
    } else {
        if (!lob(dy, dx))
            return;
        s->dir = lob_step << 4 | lob_small | signs;
    }
    s->x = m->x + 1;
    s->y = m->y + 1;
    s->flags = F_MONSTER | F_LOB | lob_count;
    ++shots;
    sound(12);
}

static uint8_t bcd_up(uint8_t n)
{
    return (n & 15) == 9 ? n == 0x99 ? 0 : n + 7 : n + 1;
}

/* A potion works on the monsters that are in view. Returns 1 when it is gone. */
static uint8_t magic_on(uint8_t n)
{
    monster_t *m = &monster[n];
    uint8_t less;

    if (m->look >= M_DEATH) {
        world.magic_deaths = bcd_up(world.magic_deaths);
        monster_remove(n);
        return 1;
    }
    world.magic_hits = bcd_up(world.magic_hits);
    less = m->look < M_GRUNT ? world.magic_ghost : world.magic_other;
    if ((m->look & 0x18) < less) {
        monster_remove(n);
        return 1;
    }
    m->look -= less;
    return 0;
}

/* One monster in view. Returns 1 when it is gone. */
static uint8_t monster_pass(uint8_t n)
{
    monster_t *m = &monster[n];
    uint8_t d, x, y, bits, kind, y_was;

    look_was = m->look;
    if ((world.now & W_MAGIC) && magic_on(n))
        return 1;
    d = look_was & 7;           /* a potion that was shot takes 1: it turns them */
    kind = m->look & 0xE0;
    if (((n ^ world.pass) & 1) || (kind >= M_DEATH && (world.pass & 2))) {
        if (!(chance_r() & 1)) {
            d = think(m);
            if (kind == M_LOBBER && range < 12)
                d ^= 4;
            m->look &= 0xF8;
            m->look |= (m->flags & MF_BLOCKED) && (chance_r() & 3)
                ? tables.slide[d + (m->flags & MF_TURN ? 1 : 0)] : d;
        }
        bits = tables.dir_bits[m->look & 7];
        x = m->x;
        y = m->y;
        if (bits & 1) y -= 2;
        if (bits & 2) y += 2;
        if (bits & 4) x -= 2;
        if (bits & 8) x += 2;
        x &= 0x7F;
        y &= 0x7F;
        if (!blocked(x, y)) {
            if (!(player[0].news & N_GONE) && touches(0, x, y)) {
                if (touch(n, 0))
                    return 1;
                goto stays;
            }
            if (!(player[1].news & N_GONE) && touches(1, x, y)) {
                if (touch(n, 1))
                    return 1;
                goto stays;
            }
            y_was = m->y;
            m->y = 0;                   /* the search must not find itself */
            if (monster_at(x, y) == NOBODY) {
                m->x = x;
                m->y = y;
                m->flags &= ~MF_BLOCKED;
                monster_went[n] = (m->look & 7) | 8;
                goto moved;
            }
            m->y = y_was;
        }
        if (m->flags & MF_BLOCKED)
            m->flags ^= MF_TURN;
        m->flags |= MF_BLOCKED;
        m->look = (m->look & 0xF8) | d;
moved:
        if (kind == M_SORCERER) {
            if (m->flags >= 0xC0)
                m->flags ^= MF_HIDDEN;
            if (m->flags & MF_BLOCKED)
                m->flags &= ~MF_HIDDEN;
        }
    }
stays:
    if (shots < SHOTS) {
        if (kind == M_DEMON)
            demon(m);
        else if (kind == M_LOBBER)
            lobber(m);
    }
    if ((world.now & W_TICK) && (kind == M_GHOST || kind == M_LOBBER || !(m->flags & MF_BLOCKED))) {
        m->flags += 0x40;
        if (m->flags & 3)
            --m->flags;
    }
    return 0;
}

void monsters_pass(void)
{
    uint8_t n, i, left, x, y;
    monster_t *m;

    for (n = 0; n < 16; ++n)
        wish[n].x = 0xFF;
    target = whom();
    memset(monster_went, 0, MONSTERS);
    if (!monsters)
        return;
    world.now &= ~W_TICK;
    if (world.tick_due) {
        world.tick_due = 0;
        world.now |= W_TICK;
        world.tick = 7;
    }
    x = world.view_x - 3;
    y = world.view_y - 3;
    for (i = 0, m = monster, left = monsters; left; --left) {
        if (((m->x - x) & 0x7F) < 0x43 && ((m->y - y) & 0x7F) < 0x2B && monster_pass(i))
            continue;
        ++i;
        ++m;
    }
}

/* A monster from a generator goes when it is far from the view, 5 in a pass. */
void far_monsters_go(void)
{
    uint8_t i = 0, left = monsters, most = 5, x = world.view_x + 0x20, y = world.view_y + 0x14;
    monster_t *m;

    while (left) {
        m = &monster[i];
        if ((m->flags & MF_MADE)
            && (distance(m->x, x) >= 0x38 || distance(m->y, y) >= 0x32)) {
            monster_remove(i);
            if (!--left || !--most)
                return;
        } else
            ++i;
        --left;
    }
}

void generator_less(uint16_t at, uint8_t n)
{
    if ((uint8_t)(cells[at] - C_GENERATOR) % 3 < n)
        cells[at] = 0;
    else
        cells[at] -= n;
}

static uint8_t player_near(uint8_t x, uint8_t y)
{
    return (!(player[0].news & N_GONE) && touches(0, x, y)) || (!(player[1].news & N_GONE) && touches(1, x, y));
}

static void born(uint16_t at, uint8_t what)
{
    uint8_t r, bits, x, y;
    monster_t *m;

    if (monsters >= 0xC0)
        return;
    r = chance();
    if (r >= (uint8_t)(world.births - (monsters >> 3 & 15)))
        return;
    r &= 7;
    bits = tables.dir_bits[r];
    if (bits & 1) at = cell_up(at);
    if (bits & 2) at = cell_down(at);
    if (bits & 4) at = cell_left(at);
    if (bits & 8) at = cell_right(at);
    if (cells[at])
        return;
    x = (at & 31) << 2;
    y = (at >> 5) << 2;
    if (monster_at(x, y) != NOBODY || player_near(x, y))
        return;
    monster_went[monsters] = 0;
    m = &monster[monsters++];
    m->x = x;
    m->y = y;
    m->look = tables.born[what] | r;
    m->flags = MF_MADE;
}

void generators_pass(void)
{
    uint16_t row = AT(world.view_x, world.view_y), at;
    uint8_t across = world.view_x & 3 ? 17 : 16, down = world.view_y & 3 ? 11 : 10, n, c;

    for (; down; --down) {
        for (at = row, n = across; n; --n, at = cell_right(at)) {
            c = cells[at] - C_GENERATOR;
            if (c >= 15)
                continue;
            if (world.now & W_MAGIC) {
                generator_less(at, world.magic_gen);
                if (!cells[at])
                    continue;
            }
            born(at, c);
        }
        row = cell_down(row);
    }
}
