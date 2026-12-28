/* Text on the tilemap: the panel, the box of a message, the card of a level.
 * The words are the original's, from the player's file. */

#include <string.h>
#include "view.h"
#include "ramps.h"
#include "words.h"

#define DEFS_AT ((uint8_t *)0x6A00)
#define T_BIG 108                       /* 14 of 2 x 2, only with the font of the game */

static const uint8_t *ramps_at = &text_ramps[0][0];       /* WORKAROUND(z88dk #3217), as below */

static void tile_make(uint8_t n, uint8_t *from, uint8_t line)
{
    uint8_t *to = DEFS_AT + ((uint16_t)n << 5), x, y, c;

    for (y = 8; y; --y) {
        for (x = 4; x; --x) {
            c = *from++;
            *to = c == PIC_TRANSPARENT ? 0x10 : (c & 15) << 4;
            c = *from++;
            *to++ |= c == PIC_TRANSPARENT ? 1 : c & 15;
        }
        from += line - 8;
    }
}

/* A letter has no hole: what is not ink is colour 1, black. */
static void solid(uint8_t n)
{
    uint8_t *p = DEFS_AT + ((uint16_t)n << 5), i;

    for (i = 32; i; --i, ++p) {
        if (!(*p & 0xF0))
            *p |= 0x10;
        if (!(*p & 0x0F))
            *p |= 0x01;
    }
}

static void digits_make(void)
{
    pic_t pic;
    uint8_t n, i, *from;

    for (n = 0; n < 14; ++n) {
        pic_get(PIC_DIGITS_0 + n, &pic);
        win_a(pic.page);
        from = WIN_A + pic.off;
        for (i = 0; i < 4; ++i) {
            tile_make(T_BIG + (n << 2) + i, from + (i & 1 ? 8 : 0) + (i & 2 ? 128 : 0), 16);
            solid(T_BIG + (n << 2) + i);
        }
    }
}

/* 106 characters and the large digits, or the 128 of the front end. */
void *text_font(void *front)
{
    pic_t pic;
    uint8_t n;

    pic_get(front ? PIC_PAGE_FONT : PIC_TEXT_GAME, &pic);
    win_a(pic.page);
    for (n = front ? 128 : 106; n; ) {
        --n;
        tile_make(T_FONT + n, WIN_A + pic.off + ((uint16_t)n << 6), 8);
        solid(T_FONT + n);
    }
    if (!front)
        digits_make();
    return 0;
}

void text_start(void)
{
    ZXN_NEXTREG(0x6B, 0x00);
    memset(MAP_AT, 0, 2560);
    memset(DEFS_AT, 0, 32);
    memset(DEFS_AT + 32, 0x11, 32);
    text_font(0);
    text_colours();
    ZXN_NEXTREG(0x6E, 0x20);                    /* the map at 0x6000 */
    ZXN_NEXTREG(0x6F, 0x2A);                    /* the pictures at 0x6A00 */
    ZXN_NEXTREG(0x4C, 0x00);                    /* colour 0 is transparent */
    ZXN_NEXTREG(0x1C, 0x08);
    ZXN_NEXTREG(0x1B, 0);
    ZXN_NEXTREG(0x1B, 159);
    ZXN_NEXTREG(0x1B, 0);
    ZXN_NEXTREG(0x1B, 255);
    ZXN_NEXTREG(0x30, 0);
    ZXN_NEXTREG(0x2F, 0);
    ZXN_NEXTREG(0x31, 0);
    ZXN_NEXTREG(0x6B, 0x81);                    /* on, 40 x 32, over the rest */
}

void text_colours(void)
{
    uint8_t c, n;
    const uint8_t *p = ramps_at;

    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x30);     /* the first palette of the tilemap */
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    for (c = 0; c < 8; ++c)
        for (n = 0; n < 16; ++n)
            ZXN_NEXTREGA(REG_PALETTE_VALUE_8, *p++);
    p = ramps_at + 10;
    for (c = 0; c < 8; ++c, p += 16)            /* 8 to 15: black on the colour */
        for (n = 0; n < 16; ++n)
            ZXN_NEXTREGA(REG_PALETTE_VALUE_8, n == 1 ? *p : 0);
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x00);
}

static void big(uint8_t x, uint8_t y, uint8_t n)
{
    uint8_t *p = text_at(x, y), t = T_BIG + (n << 2);

    p[0] = t;
    p[2] = t + 1;
    p[80] = t + 2;
    p[82] = t + 3;
    p[1] = p[3] = p[81] = p[83] = 7 << 4;
}

/* A length and then the text, in the middle of the line. */
static uint16_t middle(uint8_t y, uint16_t at, uint8_t colour)
{
    uint8_t n = orig_get(at++);

    return text_orig((32 - n) >> 1, y, n, at, colour);
}

/* --- the panel ------------------------------------------------------------- */

static uint8_t left(uint8_t who)
{
    return who ? 17 : 0;
}

/* The colours of the characters: red, cyan, yellow, green. */
/* WORKAROUND(z88dk #3217): plain arrays, and not a pointer to each. An index
 * into an array of a bank makes z80asm warn "integer range". */
static const uint8_t colour_body[4] = { 2, 5, 6, 4 };
static const uint8_t *hero_colour = colour_body;
static const uint8_t col_body[6] = { 0, 1, 2, 12, 13, 14 };
static const uint8_t *power_col = col_body;
static const uint8_t ink_body[6] = { 6, 3, 4, 2, 7, 5 };
static const uint8_t *power_ink = ink_body;
static const uint8_t word_body[7] = { 10, 11, 12, 11, 10, NOBODY, 13 };
static const uint8_t *level_word = word_body;     /* LEVEL :, in the large digits */
static const uint16_t name_body[4] = { 0x7E21, 0x7E29, 0x7E33, 0x7E3B };
static const uint16_t *hero_name = name_body;

static void digits(uint8_t x, uint8_t y, uint8_t *p, uint8_t n, uint8_t colour)
{
    uint8_t c, shown = 0;

    for (n <<= 1; n; --n) {
        c = n & 1 ? *p++ & 15 : *p >> 4;
        if (c || n == 1)
            shown = 1;
        text_put(x++, y, shown ? c + '0' : ' ', colour);
    }
}

static void powers(uint8_t who)
{
    uint8_t n;

    for (n = 0; n < 6; ++n)
        text_put(left(who) + power_col[n], 20, player[who].powers & (1 << n) ? orig_get(0x7DF4 + power_col[n]) : ' ', power_ink[n]);
}

static void things(uint8_t who)
{
    player_t *p = &player[who];
    uint8_t n, x = left(who);

    for (n = 0; n < 15; ++n)
        text_put(x + n, 23, n < p->door_keys ? 0x21 : n >= 15 - p->potions ? 0x22 : ' ', n < p->door_keys ? 6 : 5);
}

static void panel_one(uint8_t who)
{
    player_t *p = &player[who];
    uint8_t x = left(who), y, colour = hero_colour[hero[who]], n;
    uint16_t at;

    if (p->powers & P_DEAD) {
        if (p->state)
            return;                     /* he writes his name */
        at = 0x7DB8;
        for (y = 20; y < 24; ++y)
            at = text_orig(x, y, 15, at, colour);
        return;
    }
    at = 0x7DF4;
    for (y = 20; y < 23; ++y)
        at = text_orig(x, y, 15, at, colour);
    at = hero_name[hero[who]];
    n = orig_get(at);
    text_orig(x + ((16 - n) >> 1), 20, n, at + 1, colour);
    powers(who);
    things(who);
    digits(x + 1, 22, p->score, 3, colour);
    digits(x + 9, 22, p->health, 2, colour);
}

void *panel_all(void)
{
    text_window(0, 20, 32, 4);
    panel_one(0);
    panel_one(1);
    return 0;
}

/* The numbers change in each pass, so they are cheap to write always. What the
 * player has changes seldom. */
static uint8_t dead_was, was_body[6];
static uint8_t *power_was = was_body, *key_was = was_body + 2, *potion_was = was_body + 4;

void *panel_pass(void)
{
    uint8_t who, dead, x, colour;
    player_t *p = player;

    dead = (player[0].powers & P_DEAD) | (player[1].powers & P_DEAD) >> 1;
    if (dead != dead_was) {
        dead_was = dead;
        panel_all();
    }
    for (who = 0; who < 2; ++who, ++p) {
        if (p->powers & P_DEAD)
            continue;
        x = left(who);
        colour = hero_colour[hero[who]];
        digits(x + 1, 22, p->score, 3, colour);
        digits(x + 9, 22, p->health, 2, colour);
        if (p->powers != power_was[who]) {
            power_was[who] = p->powers;
            powers(who);
        }
        if (p->door_keys != key_was[who] || p->potions != potion_was[who]) {
            key_was[who] = p->door_keys;
            potion_was[who] = p->potions;
            things(who);
        }
    }
    if (world.now & W_TREASURE) {
        text_put(15, 21, (world.clock >> 4) + '0', 7);
        text_put(16, 21, (world.clock & 15) + '0', 7);
    }
    return 0;
}

/* --- cards and messages ---------------------------------------------------- */

void *view_intro(void)
{
    uint8_t n = world.level, x, i;

    text_window(0, 0, 32, 20);
    if (world.goes & G_POWER_HERE)
        middle(2, 0x7EDD, 7);
    if (world.now & (W_STUN | W_HURT)) {
        middle(17, 0x7EEE, 7);
        middle(16, world.now & W_STUN ? 0x7EFD : 0x7F0C, 7);
    }
    if (world.now & W_TREASURE) {
        middle(8, 0x7EBD, 7);
        middle(10, 0x7ECE, 7);
        return 0;
    }
    for (i = 0, x = 6; i < 7; ++i, x += 2)
        if (level_word[i] != NOBODY)
            big(x, 8, level_word[i]);
    x += 2;
    if (n >= 100) {
        big(x, 8, n / 100);
        x += 2;
    }
    if (n >= 10) {
        big(x, 8, n / 10 % 10);
        x += 2;
    }
    big(x, 8, n % 10);
    return 0;
}

void *view_message(void)
{
    static const uint16_t power[6] = { 0x7E3F, 0x7E46, 0x7E53, 0x7E60, 0x7E6B, 0x7E76 };
    uint8_t who, y, n;
    player_t *p;

    text_window(7, 6, 18, 7);
    if (world.told & 0x80 || world.told & 0x3F) {
        who = world.message_by;
        middle(7, hero_name[hero[who]], hero_colour[hero[who]]);
        if (world.told & 0x80) {
            middle(9, 0x7E92, 7);
            middle(11, 0x7EA1, 7);
        } else {
            middle(9, 0x7E83, 7);
            for (n = 0; !(world.told & (1 << n)); ++n)
                ;
            middle(11, power[n], 7);
        }
        return 0;
    }
    y = 7;
    for (who = 0; who < 2; ++who, y += 3) {
        p = &player[who];
        if (p->powers & P_DEAD)
            continue;
        middle(y, hero_name[hero[who]], hero_colour[hero[who]]);
        middle(y + 1, 0x7EB0, 7);
        n = p->news & N_LEAVES ? p->level : 0;
        text_put(10, y + 1, (n >> 4) + '0', 7);
        text_put(11, y + 1, (n & 15) + '0', 7);
    }
    return 0;
}

void *view_message_end(void)
{
    uint8_t y, x;

    for (y = 0; y < 20; ++y)
        for (x = 0; x < 32; ++x)
            text_put(x, y, TEXT_NONE, 0);
    return 0;
}
