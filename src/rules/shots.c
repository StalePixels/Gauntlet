/* The shots of the players, the fire of the demons and the rocks. */

#include "rules.h"


static uint8_t x, y;            /* where the shot of this moment is */

/* As ADC and DAA do it, also for a byte that is not BCD: see score_add. */
static uint8_t bcd_add(uint8_t *to, uint8_t n, uint8_t carry)
{
    uint8_t low = (*to & 15) + (n & 15) + carry;
    uint16_t sum = (uint16_t)*to + n + carry;
    uint8_t over = sum > 0x99;

    if (low > 9)
        sum += 6;
    if (over)
        sum += 0x60;
    *to = sum;
    return over;
}

/* The score is before the shot in player_t. When the fire of a demon hits a
 * generator, this writes over other shots: a fault of the original. */
void score_add(uint8_t *shot, uint8_t low)
{
    uint8_t carry = bcd_add(shot - 10, low, 0);

    carry = bcd_add(shot - 11, 0, carry);
    if (bcd_add(shot - 12, 0, carry)) {
        if (shot == &player[0].shot.x)
            ++world.over[0];
        else if (shot == &player[1].shot.x)
            ++world.over[1];
    }
    shot[-5] |= N_SCORE;
}

void score_give(uint8_t who, uint8_t high, uint8_t low)
{
    player_t *p = &player[who];
    uint8_t carry = bcd_add(p->score + 2, low, 0);

    carry = bcd_add(p->score + 1, high, carry);
    if (bcd_add(p->score, 0, carry))
        ++world.over[who];
    p->news |= N_SCORE;
}

/* The power of a shot. A shot that is not of player 1 has that of player 2. */
static uint8_t power(shot_t *s, uint8_t from)
{
    player_t *p = &player[(s->dir & 0xF8) != player[0].shot.flags];
    uint8_t n = p->stats & 3;

    if (p->powers & P_SHOT)
        n += 2;
    return tables.shot_power[from + (n << 1)];
}

static void hurt_monster(shot_t *s, uint8_t n)
{
    monster_t *m = &monster[n];
    uint8_t less = 8, half;

    if (!(s->flags & F_MONSTER)) {
        less = power(s, 0);
        half = (less & 1) && (world.pass & 1) ? 8 : 0;
        less = (less + half) & 0x18;
    }
    if ((m->look & 0x18) < less)
        monster_remove(n);
    else
        m->look -= less;
}

/* A cell stops the shot, and the shot changes the cell. */
static uint8_t hits_cell(shot_t *s)
{
    uint8_t way, c, less, cx = x, cy = y;
    uint16_t at;

    if (s->dir & 1) {
        way = s->dir & 7;
        if (way == 1 || way == 3)
            cx += 2;
        if (way == 3 || way == 5)
            cy += 2;
    }
    at = AT(cx, cy);
    c = cells[at] & 0x7F;
    if (!c)
        return 0;
    /* Over a thing that does not stop it, a shot is where it looked: the
     * original forgets to go back. */
    x = cx;
    y = cy;
    if (c == C_HIDE || c == C_KEY || c == C_TRAP || c == C_TRANSPORT || c == C_KEYS || c >= C_EXIT)
        return 0;
    x &= ~2;
    y &= ~2;
    if (c == C_CIDER) {
        cells[at] = 0;
        return 1;
    }
    if (c == C_POTION || (c >= C_POWER && c < C_KEY)) {
        world.now |= W_PLAY_MAGIC;
        world.magic_gen = 0;
        world.magic_ghost = world.magic_other = 1;
        sound(5);
        cells[at] = 0;
        return 1;
    }
    if (c < C_HIDE)
        return 1;
    if (c < C_TRAP) {
        score_add(&s->x, 0x0A);       /* 10, as the original has it */
        less = power(s, 1);
        c = less >> 1;
        if ((less & 1) && !(world.pass & 1))
            ++c;
        generator_less(at, c);
        return 1;
    }
    if (c == C_POISON || ++cells[at] == C_EXIT)
        cells[at] = 0;
    return 1;
}

static uint8_t hit_monster(void)
{
    uint8_t n;
    monster_t *m = monster;

    for (n = 0; n < monsters; ++n, ++m)
        if (((m->x + 2 - x) & 0x7F) < 5 && ((m->y + 2 - y) & 0x7F) < 5 && !(m->flags & MF_HIDDEN))
            return n;
    return NOBODY;
}

static uint8_t hits_player(shot_t *s)
{
    uint8_t who, less;
    player_t *p = player;

    for (who = 0; who < 2; ++who, ++p) {
        if ((p->news & N_LEAVES) || ((p->x + 2 - x) & 0x7F) >= 5 || ((p->y + 2 - y) & 0x7F) >= 5)
            continue;
        less = 0;
        if (s->flags & F_MONSTER)
            less = s->flags & F_LOB ? 3 : 10;
        else if (world.now & W_STUN) {
            p->powers |= P_STUNNED;
            p->met = 30;
        } else if (world.now & W_HURT)
            less = 5;
        if (less) {
            health_less(who, less);
            world.quiet = 0;
        }
        sound(8);
        return 1;
    }
    return 0;
}

/* A rock in the air: bits 4 and 5 of flags are its height. Returns 1 when it
 * is too high to hit, or when it comes down: then it ends. */
static uint8_t rock_high(shot_t *s)
{
    uint8_t f = s->flags - 1, left = f & 15;

    if (left == 15) {
        s->flags &= ~F_LOB;
        s->dir = SHOT_ENDS;
        ++y;
        return 1;
    }
    if (f & 1) {
        if (left >= 5) {
            if (f < 0xE0) {
                --y;
                f += 0x10;
            }
        } else if (f >= 0xCF) {
            ++y;
            f -= 0x10;
        }
    }
    s->flags = f;
    return left >= 3;
}

/* Moves a shot. Returns 0 when it is gone. w is for the picture. */
static uint8_t shot_pass(shot_t *s, player_t *p, was_t *w)
{
    uint8_t steps, d, n;

    if (s->dir == SHOT_ENDS) {
        s->dir = SHOT_NONE;
        if (!p)
            return 0;
    }
    if (p && s->dir == SHOT_NONE) {
        if (!(p->keys & K_FIRE) || (p->powers & P_STUNNED) || (p->state & 3) || (p->news & N_LEAVES))
            return 1;
        world.quiet = 0;
        s->x = p->x;
        s->y = p->y;
        s->dir = (s->flags + p->look) | 0x80;
        w->x = s->x;
        w->y = s->y;
        sound(4);
    }
    d = s->dir;
    if (d == SHOT_NONE)
        return 1;
    steps = 1;
    if (!(s->flags & F_LOB))
        steps = !(s->flags & F_MONSTER) && (p->powers & P_SPEED) ? 3 : 2;
    for (;;) {
        if (s->flags & F_LOB) {
            n = d >> 1 & 3;
            if ((d & 1) && !(s->flags & 1))
                ++n;
            x = d & 0x08 ? s->x - n : s->x + n;
            n = d >> 5 & 3;
            if ((d & 0x10) && !(s->flags & 1))
                ++n;
            y = d & 0x80 ? s->y - n : s->y + n;
            n = rock_high(s);
        } else {
            n = (d & 7) << 1;
            x = s->x + tables.shot_step[n];
            y = s->y + tables.shot_step[n + 1];
            n = 0;
        }
        x &= 0x7F;
        y &= 0x7F;
        s->x = x;
        s->y = y;
        if (!n) {
            if (hits_cell(s))
                goto ends;
            if (!(s->flags & F_MONSTER) || !(s->flags & F_LOB)) {
                if (s->dir & 0x80) {
                    s->dir = d &= 0x7F;
                    goto seen;
                }
            }
            n = hit_monster();
            if (n != NOBODY) {
                x = monster[n].x;
                y = monster[n].y;
                d = monster[n].look & 0xE0;
                if (d != M_DEATH)
                    hurt_monster(s, n);
                if (!(s->flags & F_MONSTER)) {
                    if (d == M_DEATH) {
                        world.death_score = (chance() & 0x70) + 0x10;
                        score_add(&s->x, 0x01);
                    } else
                        score_add(&s->x, d == M_GHOST ? 0x10 : 0x05);
                }
                goto ends;
            }
            if (hits_player(s)) {
ends:
                s->dir = SHOT_ENDS;
                s->flags &= ~F_LOB;
            }
        }
seen:
        n = (y - world.view_y) & 0x7F;
        if (n >= 0x25)
            return 0;
        n = (x - world.view_x) & 0x7F;
        if (n >= 0x3D)
            return 0;
        if (s->dir == SHOT_ENDS) {
            w->x = x;                   /* the picture of a hit is on what it hit */
            w->y = y;
            return 1;
        }
        if (!--steps)
            return 1;
        d = s->dir;
    }
}

/* What a potion hit counts for the player who played it. */
static void magic_score(void)
{
    uint8_t n, low = 0, high = 0;

    for (n = 10; n; --n)
        high += bcd_add(&low, world.magic_hits, 0);
    score_give(world.magic_by, high, low);
    n = world.magic_deaths;
    while (n--)
        score_give(world.magic_by, world.death_score, 0);
}

void shots_pass(void)
{
    uint8_t n, i;
    shot_t *w, *s;

    if ((world.now & W_MAGIC) && !(world.now & W_PLAY_MAGIC))
        magic_score();
    world.now &= ~W_PLAY_MAGIC;
    for (i = 0; i < 2; ++i) {
        shot_was[i].x = player[i].shot.x;
        shot_was[i].y = player[i].shot.y;
    }
    for (i = 0; i < shots; ++i) {
        shot_was[i + 2].x = SHOT(i)->x;
        shot_was[i + 2].y = SHOT(i)->y;
    }
    if (!shot_pass(&player[0].shot, &player[0], shot_was))
        player[0].shot.dir = SHOT_NONE;
    if (!shot_pass(&player[1].shot, &player[1], shot_was + 1))
        player[1].shot.dir = SHOT_NONE;
    w = &wish[(world.pass & 7) << 1];
    for (n = 2; n && shots < SHOTS; --n, ++w)
        if (w->x != 0xFF) {
            s = SHOT(shots++);
            s->x = shot_was[shots + 1].x = w->y + 1;
            s->y = shot_was[shots + 1].y = w->dir + 1;
            s->dir = (w->flags & 7) | 0x90;
            s->flags = F_MONSTER;
        }
    for (i = 0, n = shots; n; --n)
        if (shot_pass(SHOT(i), 0, shot_was + 2 + i))
            ++i;
        else {
            *SHOT(i) = *SHOT(--shots);
            shot_was[i + 2] = shot_was[shots + 2];
        }
}
