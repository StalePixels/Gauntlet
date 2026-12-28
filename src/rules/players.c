/* The players: walking, taking, doors, transporters, exits, potions. */

#include "rules.h"

/* Transporters in view with a free cell beside them, found in the last pass. */
static struct { uint8_t x, y, bits; } pad[8];
static uint8_t pads;

static uint8_t x, y;            /* the place that the player wants */

void health_less(uint8_t who, uint8_t n)
{
    uint8_t *h = player[who].health;
    int8_t low = (h[1] & 15) - (n & 15), high = (h[1] >> 4) - (n >> 4);

    player[who].news |= N_HEALTH;
    if (low < 0) {
        low += 10;
        --high;
    }
    if (high < 0) {
        high += 10;
        if (!h[0]) {
            h[1] = 0;
            return;
        }
        h[0] = h[0] & 15 ? h[0] - 1 : h[0] - 7;
    }
    h[1] = high << 4 | low;
}

static void health_100(player_t *p)
{
    if (p->health[0] == 0x99)
        p->health[1] = 0x99;
    else
        p->health[0] += (p->health[0] & 15) == 9 ? 7 : 1;
    p->news |= N_HEALTH;
}

static uint8_t has_room(player_t *p)
{
    return p->door_keys + p->potions < (p->powers & P_PICKUP ? 15 : 10);
}

static uint8_t near3(uint8_t who, uint8_t ax, uint8_t ay)
{
    return ((player[who].x + 3 - ax) & 0x7F) < 7 && ((player[who].y + 3 - ay) & 0x7F) < 7;
}

/* 1 when the other player would be out of the view. */
static uint8_t too_far_x(uint8_t who)
{
    return !(player[who ^ 1].news & N_GONE) && distance(player[who ^ 1].x, x) >= 0x3D;
}

static uint8_t too_far_y(uint8_t who)
{
    return !(player[who ^ 1].news & N_GONE) && distance(player[who ^ 1].y, y) >= 0x25;
}

/* 1 when the cell stops him. Else it can be a thing, in met. */
static uint8_t stops(player_t *p, uint16_t at)
{
    uint8_t c = cells[at] & 0x7F;

    if (!c)
        return 0;
    if (c < C_DOOR)
        return 1;
    if (c < C_TREASURE) {
        if (!p->door_keys)
            return 1;
        c = C_DOOR + 1;
    } else if (c >= C_GENERATOR && c < C_TRAP) {
        if (!(p->powers & P_FIGHT) && !(p->stats & 8))
            return 1;
    } else if (c >= C_SOFT && c < C_EXIT)
        return 1;
    p->met_at = at;
    p->met = c;
    return 0;
}

/* One step of 2 in one direction. A step into a new cell looks at that cell,
 * and at the one beside it when he is on the line between two. */
static uint8_t step(uint8_t who, uint8_t bit)
{
    player_t *p = &player[who];
    uint8_t was_x = x, was_y = y;
    uint16_t at = AT(x, y);

    if (bit & (K_UP | K_DOWN)) {
        y = (bit == K_UP ? y - 2 : y + 2) & 0x7F;
        if (too_far_y(who))
            goto no;
        if (!(y & 2))
            return 1;
        at = bit == K_UP ? cell_up(at) : cell_down(at);
        if (stops(p, at))
            goto no;
        if (!(x & 2) || !stops(p, cell_right(at)))
            return 1;
    } else {
        x = (bit == K_LEFT ? x - 2 : x + 2) & 0x7F;
        if (too_far_x(who))
            goto no;
        if (!(x & 2))
            return 1;
        at = bit == K_LEFT ? cell_left(at) : cell_right(at);
        if (stops(p, at))
            goto no;
        if (!(y & 2) || !stops(p, cell_down(at)))
            return 1;
    }
no:
    x = was_x;
    y = was_y;
    p->met = 0;
    return 0;
}

static void message(uint8_t who, uint8_t what)
{
    world.message = what;
    world.message_by = who;
}

static void hurts_make(player_t *p)
{
    uint8_t n, at = p->stats >> 3 & 0x18;

    if (p->powers & P_ARMOUR)
        at += 0x10;
    for (n = 0; n < 6; ++n)
        p->hurt[n] = tables.hurt[at + n];
}

void exit_take(uint8_t who, uint8_t exit)
{
    player_t *p = &player[who];

    p->news |= N_LEAVES;
    p->state = 0;
    p->look = 0;
    p->timer = 24;
    if (!(world.now & W_TREASURE)) {
        if (exit)
            p->level = exit << 2;
        else
            ++p->level;
    }
    sound(6);
}

/* He has the thing: 100 points, and the cell is free. */
static void taken(uint8_t who, uint16_t at, uint8_t n)
{
    if (n)
        sound(n);
    score_give(who, 1, 0);
    cells[at] = 0;
    world.quiet = 0;
}

static void potion_take(uint8_t who, uint16_t at)
{
    player_t *p = &player[who];

    if (!has_room(p) || (p->news & N_POTION_MORE))
        return;
    ++p->potions;
    p->news |= N_POTION_MORE;
    taken(who, at, 17);
}

static uint8_t potion_less(player_t *p)
{
    if (!p->potions || (p->news & N_POTION_LESS))
        return 0;
    --p->potions;
    p->news |= N_POTION_LESS;
    return 1;
}

static void trap(void)
{
    uint16_t at;

    sound(9);
    for (at = 0; at < MAP; ++at) {
        if (cells[at] == C_TRAP)
            cells[at] = 0;
        if (cells[at] & C_TRAPPED)
            wall_remove(at);
    }
}

static void poison(uint8_t who, uint16_t at)
{
    player_t *p = &player[who];
    uint8_t n, bit;

    message(who, world.message | T_POISON);
    if (!(p->powers & 0x3F)) {
        potion_less(p);
        taken(who, at, 17);
        health_less(who, 0x99);
        return;
    }
    do
        n = chance() & 7;
    while (n >= 6);
    bit = 1 << n;
    while (!(p->powers & bit))
        bit = bit << 1 | bit >> 7;
    p->powers ^= bit;
    hurts_make(p);
    taken(who, at, 17);
}

static void meets(uint8_t who)
{
    player_t *p = &player[who];
    uint16_t at = p->met_at;
    uint8_t c = p->met, n;

    if (c < C_TREASURE) {
        if ((world.door_way & 0x88) || (p->news & N_KEY_LESS))
            return;
        --p->door_keys;
        p->news |= N_KEY_LESS;
        world.door_at[0] = world.door_at[1] = at;
        world.door_way = 0xFD;
        sound(14);
    } else if (c >= C_EXIT) {
        p->x = x;
        p->y = y;
        exit_take(who, c - C_EXIT);
    } else if (c >= C_GENERATOR && c < C_TRAP) {
        if (!(world.pass & 1))
            return;
        n = tables.fight_power[(p->stats >> 1 & 6) + (p->powers & P_FIGHT ? 4 : 0)];
        generator_less(at, (n >> 1) + ((n & 1) && (world.pass & 2) ? 1 : 0));
    } else if (c == C_TREASURE) {
        if (world.now & W_TREASURE)
            p->level += (p->level & 15) == 9 ? 7 : 1;
        taken(who, at, 17);
    } else if (c < C_POTION) {
        health_100(p);
        taken(who, at, 17);
    } else if (c < C_HIDE) {
        potion_take(who, at);
    } else if (c == C_HIDE) {
        p->hidden = 140;
        sound(4);
        cells[at] = 0;
        world.quiet = 0;
    } else if (c < C_KEY) {
        n = 1 << (c - C_POWER);
        if (p->powers & n) {
            potion_take(who, at);
            return;
        }
        message(who, n);
        p->powers |= n;
        hurts_make(p);
        taken(who, at, 17);
    } else if (c == C_KEY) {
        if (!has_room(p) || (p->news & N_KEY_MORE))
            return;
        ++p->door_keys;
        p->news |= N_KEY_MORE;
        taken(who, at, 7);
    } else if (c == C_TRAP) {
        trap();
    } else if (c == C_TRANSPORT) {
        p->state |= S_WANTS_MOVE;
    } else if (c == C_POISON) {
        poison(who, at);
    } else if (c == C_KEYS) {
        for (n = 0; n < world.bags - 1 && world.bag[n].at != at; ++n)
            ;
        world.pending[who] = world.bag[n].keys;
        taken(who, at, 17);
    }
}

/* A cell is free for him: empty with no player near, or the cell `also`. */
static uint8_t is_free(uint16_t at, uint8_t also)
{
    uint8_t c = cells[at], ax = (at & 31) << 2, ay = (at >> 5) << 2;

    if (c == also)
        return 1;
    if (c)
        return 0;
    return !(!(player[0].news & N_LEAVES) && near3(0, ax, ay)) && !(!(player[1].news & N_LEAVES) && near3(1, ax, ay));
}

/* The free neighbours, one bit each, clockwise from the one above. */
uint8_t free_beside(uint8_t ax, uint8_t ay, uint8_t also)
{
    uint8_t bit, r = 0;

    for (bit = 1; bit; bit <<= 1)
        if (is_free(cell_beside(AT(ax, ay), bit), also))
            r |= bit;
    return r;
}

static void pad_look(uint8_t cx, uint8_t cy)
{
    uint16_t at = AT(cx, cy);
    uint8_t bits;

    if (cells[at] != C_TRANSPORT || pads == 8)
        return;
    bits = free_beside(cx, cy, C_EXIT);
    pad[pads].x = cx & 0x7C;
    pad[pads].y = cy & 0x7C;
    pad[pads].bits = bits;
    if (bits)
        ++pads;
}

/* The transporters in view, in the order in which the original draws them: it
 * takes one of the nearest by chance, and the order decides which. */
void players_pads(void)
{
    uint8_t vx = world.view_x, vy = world.view_y, i, j;
    uint8_t fx = vx & 2 ? 1 : 0, fy = vy & 2 ? 1 : 0;

    if (!((player[0].state | player[1].state) & S_WANTS_MOVE))
        return;
    for (j = fy; j < 10; ++j)
        for (i = fx; i < 16; ++i)
            pad_look(vx + (i << 2), vy + (j << 2));
    if (fy)
        for (j = 0; j < 11; j += 10)
            for (i = fx; i < 16; ++i)
                pad_look(vx + (i << 2), vy + (j << 2));
    if (fx)
        for (i = 0; i < 17; i += 16)
            for (j = fy; j < 10; ++j)
                pad_look(vx + (i << 2), vy + (j << 2));
    if (fx && fy) {
        pad_look(vx, vy);
        pad_look(vx + 64, vy);
        pad_look(vx + 64, vy + 40);
        pad_look(vx, vy + 40);
    }
}

static void transports(uint8_t who)
{
    player_t *p = &player[who];
    uint8_t n, i, best = 0xFF, count = 0, tie[8], bit;
    uint16_t away, at;
    uint8_t cx = (p->met_at & 31) << 2, cy = (p->met_at >> 5) << 2;

    if (p->state & S_IN_MOVE) {
        if (--p->timer)
            return;
        p->state &= ~(S_IN_MOVE | S_WANTS_MOVE);
        monsters_clear(p->x, p->y);
        if (p->met == C_EXIT)
            exit_take(who, 0);
        return;
    }
    for (n = 0; n < pads; ++n) {
        away = tables.squares[distance(pad[n].x, cx) >> 2] + tables.squares[distance(pad[n].y, cy) >> 2];
        if (!away || away > 255 || away > best)
            continue;
        if (away == best) {
            tie[count++] = n;
            continue;
        }
        best = away;
        tie[0] = n;
        count = 1;
    }
    if (!count)
        goto no;
    n = 0;
    if (count > 1)
        do
            n = chance() & 7;
        while (n >= count);
    n = tie[n];
    bit = 0x80;
    for (i = (p->look & 7) + 1; i; --i)
        bit = bit << 1 | bit >> 7;
    while (!(pad[n].bits & bit))
        bit = bit << 1 | bit >> 7;
    at = cell_beside(AT(pad[n].x, pad[n].y), bit);
    x = (at & 31) << 2;
    y = (at >> 5) << 2;
    if (too_far_x(who) || too_far_y(who))
        goto no;
    p->met = cells[at];
    p->x = x;
    p->y = y;
    p->state |= S_IN_MOVE;
    p->timer = 4;
    sound(11);
    return;
no:
    p->state &= ~S_WANTS_MOVE;
}

static void magic_play(uint8_t who)
{
    player_t *p = &player[who];
    uint8_t *t;

    if (!(p->keys & K_MAGIC) || world.wait_magic || (world.now & W_MAGIC))
        return;
    if (!p->potions) {
        sound(13);
        return;
    }
    if (!potion_less(p))
        return;
    t = tables.magic + (p->stats >> 2 & 0x0C) + (p->powers & P_MAGIC ? 4 : 0);
    world.magic_gen = t[0];
    world.magic_ghost = t[1];
    world.magic_other = t[2];
    world.magic_by = who;
    world.now |= W_MAGIC;
    world.magic_hits = world.magic_deaths = 0;
    world.wait_magic = 5;
    sound(5);
}

static void player_pass(uint8_t who)
{
    player_t *p = &player[who];
    uint8_t e, n, met;
    monster_t *m;

    if (world.pending[who] && !(p->news & N_KEY_MORE)) {
        --world.pending[who];
        if (has_room(p)) {
            p->news |= N_KEY_MORE;
            ++p->door_keys;
        }
    }
    if (p->news & N_LEAVES)
        return;
    if (p->state & S_APPEARS) {
        if (!++p->look)
            sound(3);
        else if (p->look == 6) {
            p->look = 4;
            p->state &= ~S_APPEARS;
        }
        return;
    }
    if (p->state & S_WANTS_MOVE) {
        transports(who);
        return;
    }
    if (p->powers & P_STUNNED) {
        if (--p->met)
            return;
        p->powers &= ~P_STUNNED;
    }
    p->met = 0;
    magic_play(who);
    e = p->keys;
    if ((e & K_FIRE) && !(p->state & S_PUSHED))
        return;
    e &= 15;
    if (!e)
        return;
    x = p->x;
    y = p->y;
    n = e & (K_UP | K_DOWN);
    if (n == K_UP || n == K_DOWN)
        if (!step(who, n))
            e &= ~n;
    n = e & (K_LEFT | K_RIGHT);
    if (p->met != C_EXIT && (n == K_LEFT || n == K_RIGHT)) {
        met = p->met;
        p->met = 0;
        if (!step(who, n))
            e &= ~n;
        if (!p->met)
            p->met = met;
    }
    if (e && (world.pass & 1) && !(p->state & S_PUSHED))
        p->state += 0x40;
    n = monster_at(x, y);
    if (n != NOBODY) {
        m = &monster[n];
        if (m->look < M_GRUNT) {
            health_less(who, p->hurt[m->look & 8 ? 1 : m->look & 0x10 ? 2 : 0]);
            sound(0);
            monster_remove(n);
            return;
        }
        if (m->look >= M_DEATH && m->look < 0xC0)
            return;
        if (world.pass & 3)
            return;
        m->look -= 8;
        if ((m->look & 0x18) == 0x18)
            monster_remove(n);
        score_give(who, 0, 0x25);
        return;
    }
    if (!(player[who ^ 1].news & N_LEAVES) && near3(who ^ 1, x, y)) {
        p->state |= S_TOUCHES;
        return;
    }
    if (p->met)
        meets(who);
    else {
        p->x = x;
        p->y = y;
    }
}

/* A player who stands still goes along when the other one walks against him. */
static void push(uint8_t from)
{
    player_t *a = &player[from], *b = &player[from ^ 1];
    uint8_t e = a->keys & 15;

    a->state &= ~S_TOUCHES;
    if ((world.pass & 1) || !e || (b->keys & 15))
        return;
    b->state |= S_PUSHED;
    if ((e & K_UP) && ((a->y - 4) & 0x7F) == b->y)
        b->keys |= K_UP;
    if ((e & K_DOWN) && ((a->y + 4) & 0x7F) == b->y)
        b->keys |= K_DOWN;
    if ((e & K_LEFT) && ((a->x - 4) & 0x7F) == b->x)
        b->keys |= K_LEFT;
    if ((e & K_RIGHT) && ((a->x + 4) & 0x7F) == b->x)
        b->keys |= K_RIGHT;
}

/* Puts a player in the level, beside the other one or at the start. */
static uint8_t place(uint8_t who)
{
    player_t *p = &player[who], *o = &player[who ^ 1];
    uint8_t cx, cy, bits;
    uint16_t at;

    p->level = world.now & W_TREASURE ? 0 : world.level;
    p->look = 0xFF;
    p->state = S_APPEARS;
    hurts_make(p);
    cx = o->x & 0x7C;
    cy = o->y & 0x7C;
    if (!(cx | cy)) {
        cx = world.start_x;
        cy = world.start_y;
    }
    if (!is_free(AT(cx, cy), 0x80)) {
        bits = free_beside(cx, cy, 0x80) & 0x55;
        if (!bits)
            return 0;
        at = cell_beside(AT(cx, cy), bits & 4 ? 4 : bits);
        cx = (at & 31) << 2;
        cy = (at >> 5) << 2;
        monsters_clear(cx, cy);
    }
    p->x = cx;
    p->y = cy;
    p->news &= 0x3F;
    return 1;
}

void rules_join(uint8_t who)
{
    if (!(player[who].powers & P_DEAD))
        place(who);
}

void rules_joins(uint8_t who)
{
    player_t *p = &player[who];

    if (!(p->powers & P_DEAD) || p->state || !(p->keys & K_FIRE))
        return;
    p->powers &= ~P_DEAD;
    if (!place(who) && world.level != 1) {
        p->powers |= P_DEAD;
        p->state = 0;
        sound(13);
        return;
    }
    p->health[0] = 0x20;
    p->health[1] = p->score[0] = p->score[1] = p->score[2] = 0;
    p->door_keys = p->potions = p->hidden = 0;
    p->shot.x = 0xFF;
    p->powers &= P_DEAD;
}

/* Which way he looks, and the end of being hidden. */
static void looks(player_t *p)
{
    uint8_t e;

    if ((p->news & (N_GONE | N_LEAVES)) || (p->state & S_APPEARS)) {
        if (!(p->news & N_GONE))
            p->state &= ~S_PUSHED;
        return;
    }
    if ((world.pass & 1) && p->hidden) {
        --p->hidden;
        if (p->hidden >= 50 || (world.pass & 2))
            return;
    }
    e = p->keys & 15;
    if (!(p->powers & P_STUNNED) && !(p->state & S_PUSHED) && e)
        p->look = tables.look_of[e];
    p->state &= ~S_PUSHED;
}

void players_pass(void)
{
    rules_joins(0);
    rules_joins(1);
    world.now &= ~W_MAGIC;
    if (world.now & W_PLAY_MAGIC)
        world.now |= W_MAGIC;
    if (!(player[0].state & S_TOUCHES)) {
        if (player[1].state & S_TOUCHES)
            push(1);
        player_pass(0);
        player_pass(1);
    } else {
        push(0);
        player_pass(1);
        push(1);
        player_pass(0);
    }
    pads = 0;
}

void players_look(void)
{
    looks(&player[0]);
    looks(&player[1]);
}
