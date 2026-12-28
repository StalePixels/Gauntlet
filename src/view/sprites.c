/* Everything that moves, as hardware sprites of 16 x 16 with 16 colours.
 *
 * A pass of the rules is 4 frames. For each of them there is a list of 128
 * sprites, and the interrupt sends one list in each frame, so a thing that went
 * 8 pixels in the pass goes 2 in each frame. The pattern RAM has the 128
 * pictures that were used last. */

#include <string.h>
#include "view.h"

#define FULL 128
#define NOWHERE 0xFF
#define UNSEEN 0x40                     /* byte 3: not shown, but 5 bytes as all others */

/* WORKAROUND(z88dk #3217): plain arrays, and not a pointer to each. An index
 * into an array of a bank makes z80asm warn "integer range". */
static uint8_t slot_body[PATTERNS];
static uint8_t *slot_of = slot_body;
static uint16_t in_slot[FULL];
static uint8_t used_body[FULL];         /* the pass that used it */
static uint8_t *used = used_body;
static uint8_t now, hand;

static uint8_t *line;                   /* the first of the 4 lists, at this sprite */
static uint8_t count;
static uint8_t turn;                    /* who goes first, when there are too many */
static uint8_t shown_0, shown_1;        /* how many sprites each set had */
static int8_t view_dx, view_dy;         /* the view, in pixels for a frame */

/* One picture to 128 bytes: 2 pixels in a byte, from row `down`. */
static void pattern_make(uint16_t n, uint16_t picture, uint8_t down)
{
    pic_t pic;
    uint8_t *from, *to, x, y, c;

    pic_get(picture, &pic);
    win_a(pic.page);
    win_b(PAGE_PATTERNS + (uint8_t)(n >> 6));
    from = WIN_A + pic.off;
    to = WIN_B + ((n & 63) << 7);
    memset(to, 0, 128);
    to += down << 3;
    for (y = pic.h; y; --y)
        for (x = 8; x; --x) {
            c = *from++;
            if (c == PIC_TRANSPARENT)
                c = 0;
            *to = c << 4;
            c = *from++;
            if (c != PIC_TRANSPARENT)
                *to |= c & 15;
            ++to;
        }
}

/* The colours of a player with less than 200 health, every second blink: all
 * dark. The colours of the others come from the palette file. */
static void dark_slice(void)
{
    uint8_t n;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x20);     /* the first palette of the sprites */
    ZXN_NEXTREG(REG_PALETTE_INDEX, 240);
    for (n = 0; n < 16; ++n)
        ZXN_NEXTREGA(REG_PALETTE_VALUE_8, n & 3 ? 0x24 : 0x49);
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x00);
}

void sprites_make(void)
{
    static const uint16_t first[] = {
        PIC_GHOST_WALK0_0, PIC_GRUNT_WALK0_0, PIC_DEMON_WALK0_0, 0, PIC_SORCERER_WALK0_0, PIC_DEATH_WALK0_0
    };
    uint8_t k, n;

    for (k = 0; k < 6; ++k)
        for (n = 0; n < 24; ++n)
            pattern_make(k * 24 + n, k == 3 ? PIC_LOBBER_WALK0_0 + (n >> 3) : first[k] + n, 0);
    for (n = 0; n < 128; ++n)
        pattern_make(P_HERO + n, PIC_HERO_WARRIOR_WALK0_0 + n, 0);
    for (n = 0; n < 6; ++n)
        pattern_make(P_APPEAR + n, PIC_HERO_COMMON_APPEAR1 + n, 0);
    for (n = 0; n < 36; ++n)
        pattern_make(P_FLY + n, PIC_SHOTS_AXE0 + n, n < 33 ? 2 : 0);
    dark_slice();
    memset(slot_of, NOWHERE, PATTERNS);
    memset(in_slot, 0xFF, sizeof in_slot);
    memset(used, 128, FULL);
    shown_0 = shown_1 = FULL;           /* the lists have nothing yet */
}

static uint8_t slot(uint16_t picture)
{
    uint8_t s = slot_of[picture];

    if (s == NOWHERE) {
        do
            hand = (hand + 1) & (FULL - 1);
        while ((uint8_t)(now - used[hand]) < 2);
        s = hand;
        if (in_slot[s] != 0xFFFF)
            slot_of[in_slot[s]] = NOWHERE;
        in_slot[s] = picture;
        slot_of[picture] = s;
        win_b(PAGE_PATTERNS + (uint8_t)(picture >> 6));
        pattern_send(s, WIN_B + ((picture & 63) << 7));
        win_b(PAGE_SPRITES);
    }
    used[s] = now;
    return s;
}

/* The four entries of one sprite, for `lists_write`. */
static int16_t at_x, at_y;
static uint8_t go_x, go_y, byte_2, byte_3, byte_4;

/* In C, with uint8_t *p = line, and x, y from at_x, at_y:
 *
 *     for (n = 4; n; --n) {
 *         *p++ = (uint8_t)x;
 *         *p++ = (uint8_t)y;
 *         *p++ = byte_2 | (x >> 8 & 1);
 *         *p++ = x < 0 || y < 0 ? UNSEEN : byte_3;
 *         *p = byte_4;
 *         p += 640 - 4;
 *         x += (int8_t)go_x;
 *         y += (int8_t)go_y;
 *     }
 */
static void lists_write(void) __preserves_regs(iyl,iyh) __naked
{
__asm
    ld hl,(_line)
    ld de,(_at_x)
    ld bc,(_at_y)
    ld a,4
lists_next:
    ex af,af'
    ld (hl),e
    inc hl
    ld (hl),c
    inc hl
    ld a,d
    and 1
    push hl
    ld hl,_byte_2
    or (hl)
    pop hl
    ld (hl),a
    inc hl
    ld a,b
    or d
    ld a,0x40
    jp m,lists_unseen
    ld a,(_byte_3)
lists_unseen:
    ld (hl),a
    inc hl
    ld a,(_byte_4)
    ld (hl),a
    add hl,636
    ld a,(_go_x)
    add de,a
    or a
    jp p,lists_right
    dec d
lists_right:
    ld a,(_go_y)
    add bc,a
    or a
    jp p,lists_down
    dec b
lists_down:
    ex af,af'
    dec a
    jp nz,lists_next
    ret
__endasm;
}

/* A thing at a place at the end of the pass. gx and gy are the pixels that it
 * goes in each frame. */
static void put(uint16_t picture, uint8_t slice, uint8_t px, uint8_t py, int8_t gx, int8_t gy)
{
    uint8_t s;

    px = (px - world.view_x + 8) & 0x7F;
    py = (py - world.view_y + 8) & 0x7F;
    if (px >= 76 || py >= 52 || count == FULL)
        return;
    gx -= view_dx;
    gy -= view_dy;
    s = slot(picture);
    byte_3 = 0xC0 | s >> 1;
    byte_4 = s & 1 ? 0xC0 : 0x80;
    byte_2 = slice << 4;
    at_x = ((int16_t)px << 2) - 3 * (int16_t)gx;
    at_y = ((int16_t)py << 2) - 3 * (int16_t)gy;
    go_x = gx;
    go_y = gy;
    lists_write();
    line += 5;
    ++count;
}

/* The way from a to b in a pass, in pixels for a frame. */
static int8_t way(uint8_t b, uint8_t a)
{
    int8_t d = (int8_t)((b - a) << 1) >> 1;

    return d > 6 || d < -6 ? 0 : d;     /* a jump is no way */
}

static void heroes(void)
{
    uint8_t who, pass = world.pass - 1;
    uint16_t n;
    player_t *p = player;
    was_t *w = player_was;

    for (who = 0; who < 2; ++who, ++p, ++w) {
        if ((p->news & N_GONE) || (p->state & S_IN_MOVE))
            continue;
        if (p->hidden && (pass & 1) && (p->hidden >= 50 || (pass & 2)))
            continue;
        if ((p->state & S_APPEARS) && p->look < 6) {
            put(P_APPEAR + p->look, SLICE_APPEAR, p->x, p->y, 0, 0);
            continue;
        }
        n = P_HERO + ((uint16_t)hero[who] << 5) + (p->look & 7);
        if (p->news & N_LEAVES) {
            if (p->timer <= 7)
                n += 24;
        } else if (p->state & 0x40)
            n += p->state & 0x80 ? 16 : 8;
        put(n, p->health[0] < 2 && (world.frames & 16) ? SLICE_DARK : SLICE_HERO + hero[who], p->x, p->y, way(p->x, w->x), way(p->y, w->y));
    }
}

static void fly(shot_t *s, was_t *w)
{
    uint8_t d = s->dir;

    if (d == SHOT_NONE)
        return;
    if (d == SHOT_ENDS) {
        put(P_HIT, SLICE_SHOT, w->x, w->y, 0, 0);
        return;
    }
    if (s->flags & F_LOB)
        d = P_ROCK - P_FLY + (s->flags >> 4 & 3);
    else {
        d &= 0x7F;
        if (d < 8)
            d = world.pass & 7;         /* an axe turns */
    }
    if (d > 35)
        d = 35;
    put(P_FLY + d, SLICE_SHOT, s->x, s->y, way(s->x, w->x), way(s->y, w->y));
}

static void crowd(void)
{
    uint8_t n, i, k, d, x = world.view_x - 8, y = world.view_y - 8;
    int8_t gx, gy;
    monster_t *m;

    if (!monsters)
        return;
    turn = count + monsters > FULL ? turn + 16 : 0;
    i = turn % monsters;
    m = &monster[i];
    for (n = monsters; n; --n) {
        if (((m->x - x) & 0x7F) < 76 && ((m->y - y) & 0x7F) < 52 && !(m->flags & MF_HIDDEN)) {
            k = m->look >> 5;
            if (k > 5)
                k = 5;
            d = (m->look & 7) + (m->flags & 0x40 ? m->flags & 0x80 ? 16 : 8 : 0);
            gx = gy = 0;
            if (monster_went[i]) {
                gx = tables.dir_bits[monster_went[i] & 7];
                gy = gx & K_UP ? -2 : gx & K_DOWN ? 2 : 0;
                gx = gx & K_LEFT ? -2 : gx & K_RIGHT ? 2 : 0;
            }
            put(k * 24 + d, k, m->x, m->y, gx, gy);
        }
        ++m;
        if (++i == monsters) {
            i = 0;
            m = monster;
        }
    }
}

void sprites_pass(uint8_t set)
{
    uint8_t n, i, most, *p;

    ++now;
    view_dx = (int8_t)((world.view_x - view_was.x) << 1) >> 1;
    view_dy = (int8_t)((world.view_y - view_was.y) << 1) >> 1;
    count = 0;
    win_b(PAGE_SPRITES);
    line = WIN_B + (set ? 2560 : 0);
    heroes();
    for (n = 0; n < 2; ++n)
        fly(&player[n].shot, &shot_was[n]);
    for (n = 0; n < shots; ++n)
        fly(SHOT(n), &shot_was[n + 2]);
    crowd();
    most = set ? shown_1 : shown_0;
    if (set)
        shown_1 = count;
    else
        shown_0 = count;
    for (n = count; n < most; ++n) {
        p = line + 3;
        for (i = 4; i; --i) {
            *p = UNSEEN;
            p += 640;
        }
        line += 5;
    }
}
