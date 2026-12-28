/* One pass of the rules, 12.5 in a second. */

#include <string.h>
#include "rules.h"

/* The middle between the players, to even places. When they are far apart the
 * short way around the map counts. */
static uint8_t between(uint8_t a, uint8_t b, uint8_t from)
{
    uint8_t m = b & 0xFE;

    a = from - m;
    if (from < m)
        a = -a;
    if ((a & 0x7F) >= 0x21)
        m ^= 0x40;
    return m & 0x7F;
}

void view_middle(void)
{
    player_t *a = &player[0], *b = &player[1];
    uint16_t sum;
    uint8_t x, y, mx, my;

    if (a->news & N_GONE) {
        a = b;
        if (b->news & N_GONE)
            return;
    }
    mx = x = a->x + 2;
    my = y = a->y + 2;
    if (!(b->news & N_GONE)) {
        sum = (uint16_t)x + (uint8_t)(b->x + 2);
        mx = (uint8_t)sum >> 1;
        my = (uint8_t)(y + (uint8_t)(b->y + 2) + (sum >> 8)) >> 1;
    }
    world.mid_x = between(0, mx, x);
    world.mid_y = between(0, my, y);
}

static uint8_t follow(uint8_t view, uint8_t middle, uint8_t half, uint8_t most, uint8_t joins)
{
    uint8_t to = middle - half;

    if (middle < half && !joins)
        to = 0;
    to = ((to & 0x7F) + 2) & 0x7F;
    if (!joins && to >= most)
        to = most;
    if (to == view)
        return view;
    return ((to - view) & 0x7F) < 0x40 ? (view + 2) & 0x7F : (view - 2) & 0x7F;
}

void view_follow(void)
{
    world.view_x = follow(world.view_x, world.mid_x, 0x22, 0x42, world.flags & 0x80);
    world.view_y = follow(world.view_y, world.mid_y, 0x16, 0x5A, world.flags & 0x40);
}

/* An open door goes cell by cell, from the first one to both sides. */
static uint8_t door_end(uint8_t n, uint8_t way)
{
    uint16_t at = world.door_at[n], to;
    uint8_t i, w;

    cells[at] = 0;
    for (i = 0; i < 2; ++i) {
        w = i ? way : (way - 1) & 3;
        to = w == 0 ? cell_up(at) : w == 1 ? cell_right(at) : w == 2 ? cell_down(at) : cell_left(at);
        if (cells[to] == C_DOOR || cells[to] == C_DOOR + 1) {
            cells[to] = 0;
            world.door_at[n] = to;
            return w;
        }
    }
    return 0xFF;
}

static void doors_pass(void)
{
    uint8_t w;

    if (world.door_way & 0x08) {
        world.door_way &= ~0x08;
        w = door_end(0, world.door_way & 3);
        if (w == 0xFF && (world.door_way & 0x04)) {
            world.door_way &= ~0x04;
            w = door_end(0, (world.door_way ^ 2) & 3);
        }
        if (w != 0xFF)
            world.door_way = (world.door_way & 0xF0) | w | 0x08;
    }
    if (world.door_way & 0x80) {
        world.door_way &= ~0x80;
        w = door_end(1, world.door_way >> 4 & 3);
        if (w == 0xFF && (world.door_way & 0x40)) {
            world.door_way &= ~0x40;
            w = door_end(1, (world.door_way >> 4 ^ 2) & 3);
        }
        if (w != 0xFF)
            world.door_way = (world.door_way & 0x0F) | w << 4 | 0x80;
    }
}

/* Health goes down by 1 in 64 frames. Then one thing for the panel: health on
 * the even passes, score on the odd ones, and else keys and potions. */
uint8_t panel_news(void)
{
    player_t *p;
    uint8_t n;

    if ((world.frames & 0xC0) == world.health_at) {
        world.health_at += 0x40;
        ++world.quiet;
        for (n = 0; n < 2; ++n)
            if (!(player[n].news & N_LEAVES))
                health_less(n, 1);
    }
    p = &player[world.pass & 2 ? 1 : 0];
    n = world.pass & 1 ? N_SCORE : N_HEALTH;
    if (p->news & n) {
        p->news &= ~n;
        return n;
    }
    if ((p->news & (N_KEY_MORE | N_KEY_LESS)) == (N_KEY_MORE | N_KEY_LESS))
        p->news &= ~(N_KEY_MORE | N_KEY_LESS);
    if ((p->news & (N_POTION_MORE | N_POTION_LESS)) == (N_POTION_MORE | N_POTION_LESS))
        p->news &= ~(N_POTION_MORE | N_POTION_LESS);
    for (n = N_KEY_MORE; n < N_LEAVES; n <<= 1)
        if (p->news & n) {
            p->news &= ~n;
            return n;
        }
    return 0;
}

/* When nothing happens for long, the doors go, and then the walls are exits. */
static void quiet_pass(void)
{
    uint16_t at;
    uint8_t c;

    if (world.now & W_TREASURE)
        return;
    if (!(world.goes & G_NO_DOORS)) {
        if (world.quiet < 23)
            return;
        world.goes |= G_NO_DOORS;
        for (at = 0; at < MAP; ++at) {
            c = cells[at];
            if (c == C_DOOR || c == C_DOOR + 1 || c == C_KEY || c == C_KEYS)
                cells[at] = 0;
        }
        world.quiet = 0;
        sound(14);
    } else if (!(world.goes & G_NO_WALLS)) {
        if (world.quiet < 140)
            return;
        for (at = 0; at < MAP; ++at) {
            c = cells[at] & 0x7F;
            if ((c && c <= C_WALL_ALONE) || (c >= C_SOFT && c < C_EXIT))
                cells[at] = C_EXIT;
        }
        world.goes |= G_NO_WALLS;
        world.quiet = 0;
        sound(16);
    }
}

static uint8_t exit_at(uint16_t at)
{
    return cells[at] >= C_EXIT;
}

/* A player on an exit turns, and slides to the middle of its cell. */
static void leaves(player_t *p)
{
    uint8_t x = p->x, y = p->y, dx = 0, dy = 0;
    uint16_t at = AT(x, y);

    if ((p->news & (N_LEAVES | N_GONE)) != N_LEAVES)
        return;
    if (exit_at(at)) {
        dx = dy = 0xFF;
    } else {
        if (x & 3) {
            at = cell_right(at);
            if (exit_at(at)) {
                dx = 1;
                dy = 0xFF;
                goto found;
            }
        }
        if (y & 3) {
            at = cell_down(at);
            if (exit_at(at)) {
                dx = dy = 1;
                goto found;
            }
            if ((x & 3) && exit_at(cell_left(at))) {
                dx = 0xFF;
                dy = 1;
            }
        }
    }
found:
    if (x & 3)
        p->x = x + dx;
    if (y & 3)
        p->y = y + dy;
    p->look = (p->look + 1) & 0xF7;
    if (!--p->timer)
        p->news |= N_GONE;
}

static void exits_pass(void)
{
    if (!(world.goes & G_TIME_OUT)) {
        if (!(player[0].news & player[1].news & N_GONE)) {
            leaves(&player[0]);
            leaves(&player[1]);
            return;
        }
        if (!(world.now & W_TREASURE))
            world.level = player[0].level < player[1].level ? player[1].level : player[0].level;
    }
    world.goes |= G_ENDS;
}

/* A dead player leaves his keys, or a generator when he has none. */
static void dies(uint8_t who)
{
    player_t *p = &player[who];
    uint8_t x = p->x & 0x7C, y = p->y & 0x7C, c;
    uint16_t at = AT(x, y);

    if ((p->powers & P_DEAD) || p->health[0] || p->health[1])
        return;
    p->state = 0x80;
    p->news |= N_GONE | N_LEAVES | N_HEALTH | N_SCORE;
    p->powers |= P_DEAD;
    monsters_clear(x, y);
    c = C_GENERATOR + 2;
    if (p->door_keys == 1)
        c = C_KEY;
    else if (p->door_keys) {
        c = C_KEYS;
        world.bag[world.bags].at = at;
        world.bag[world.bags++].keys = p->door_keys;
    }
    cells[at] = c;
    sound(15);
}

static uint8_t bcd_less(uint8_t n)
{
    return n & 15 ? n - 1 : n ? n - 7 : 0x99;
}

static void clock_pass(void)
{
    if (!(player[0].news & player[1].news & N_LEAVES) && !--world.clock_part) {
        world.clock_part = 12;
        world.clock = bcd_less(world.clock);
    }
    if (!world.clock)
        world.goes |= G_TIME_OUT | G_ENDS;
}

/* The end of a treasure room: 100 points for each treasure, for who got out. */
static void message_pass(void)
{
    uint8_t n;
    player_t *p = player;

    if ((world.now & W_TREASURE) && (world.goes & G_ENDS) && !(player[0].powers & player[1].powers & P_DEAD))
        world.message |= T_TREASURES;
    if (!world.message)
        return;
    if (!(world.message & 0x80) && !(world.message & 0x3F))
        for (n = 0; n < 2; ++n, ++p) {
            if (p->powers & P_DEAD)
                continue;
            score_give(n, p->news & N_LEAVES ? p->level : 0, 0);
        }
    world.goes |= G_MESSAGE;
    world.told = world.message;
    world.message = 0;
}

void rules_pass(void)
{
    uint8_t n;

    for (n = 0; n < 2; ++n) {
        player_was[n].x = player[n].x;
        player_was[n].y = player[n].y;
    }
    view_was.x = world.view_x;
    view_was.y = world.view_y;
    doors_pass();
    doors_pass();               /* two cells to each side in a pass */
    players_pass();
    view_middle();
    view_follow();
    players_pads();
    view_middle();
    monsters_pass();
    players_look();
    shots_pass();
    if (world.now & W_TREASURE)
        clock_pass();
    panel_news();
    quiet_pass();
    exits_pass();
    far_monsters_go();
    generators_pass();
    dies(0);
    dies(1);
    message_pass();
    if (world.wait_magic)
        --world.wait_magic;
    ++world.pass;
}

void rules_frames(uint8_t n)
{
    for (; n; --n) {
        ++world.frames;
        if (!world.tick || !--world.tick)
            world.tick_due = 1;
    }
}

/* A level uses the chances that the level before it left, also from one game to
 * the next. */
void rules_start(void)
{
    world.power_chance = tables.chances[0];
    world.things_most = tables.chances[1];
    world.poison_chance = tables.chances[2];
    world.death_score = tables.death_score;
}

void rules_new_game(void)
{
    memset(world.recent, 0, 16);
    world.over[0] = world.over[1] = 0;
    world.level = player[0].level = player[1].level = 1;
    world.treasure_in = (chance() & 3) + 2;
}

/* start plus one for each `step` levels, 255 at most. */
static uint8_t grows(uint8_t step, uint8_t start)
{
    uint16_t n = start + world.level / step;

    return n > 255 ? 255 : n;
}

void level_begin(void)
{
    uint8_t n, x, y;

    world.births = grows(2, 0x32);
    world.things_most = grows(12, 5);
    world.poison_chance = grows(2, 0x19);
    world.power_chance = grows(1, 0xB4);
    for (n = 0; n < 2; ++n) {
        player[n].x = world.start_x;
        player[n].y = world.start_y;
        if (!(player[n].powers & P_DEAD))
            player[n].news &= 0x3F;
    }
    view_middle();
    for (n = 0; n < 2; ++n)
        player[n].x = player[n].y = 0;
    do {
        x = world.view_x;
        y = world.view_y;
        view_follow();
    } while (x != world.view_x || y != world.view_y);
    rules_join(0);
    rules_join(1);
}
