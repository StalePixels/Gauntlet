/* Before and between the games: the title, the pages, the choices, the best
 * scores, and the names. All words are from the player's file. */

#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "../game.h"

#define FRONT(at) ((at) - 0x8600)       /* an address of the front end */

static uint8_t front_get(uint16_t at)
{
    return sp_peek(FRONT(at), DATA_FRONT);
}

#define SPACE_HELD (!(rows[7] & 0x01))
#define LEFT_HELD (!(rows[3] & 0x10))
#define RIGHT_HELD (!(rows[4] & 0x04))
#define UP_HELD (!(rows[4] & 0x08))
#define DOWN_HELD (!(rows[4] & 0x10))

static void space_up(void)
{
    do {
        wait_ticks(1);
        keys_read();
    } while (SPACE_HELD);
}

static void space_down(void)
{
    do {
        wait_ticks(1);
        keys_read();
    } while (!SPACE_HELD);
}

/* 24 lines of 32 characters, each with its colour after it. */
static void page_show(uint16_t at)
{
    uint8_t x, y, ink;

    for (y = 0; y < 24; ++y) {
        ink = front_get(at + 32) & 7;
        for (x = 0; x < 32; ++x)
            text_put(x, y, front_get(at++), ink);
        ++at;
    }
}

/* --- the choice of character ------------------------------------------------ */

static void picture_show(void)
{
    uint8_t n;

    for (n = 0; n < 6; ++n) {
        win_a(112 + n);
        win_b(PAGE_L2 + n);
        memcpy(WIN_B, WIN_A, 8192);
    }
    win_end();
    load_palette(SET_CHOICE, RPC_SELECT_LAYER_2_PALETTE_0);
    ZXN_NEXTREG(0x70, 0x00);
    ZXN_NEXTREG(REG_LAYER_2_OFFSET_X, 0);
    ZXN_NEXTREG(0x71, 0);
    ZXN_NEXTREG(REG_LAYER_2_OFFSET_Y, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x01);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 255);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 191);
    ZXN_NEXTREG(REG_SPRITE_LAYER_SYSTEM, 0x10);  /* the text in front of the picture */
    ZXN_NEXTREG(REG_DISPLAY_CONTROL, 0x80);
}

/* Two lines of 12 characters in a window over the picture. */
static void window(uint16_t first, uint16_t second)
{
    uint8_t n;

    text_window(10, 9, 12, 6);
    for (n = 0; n < 12; ++n) {
        text_put(10 + n, 10, front_get(first + n), 7);
        text_put(10 + n, 13, front_get(second + n), 7);
    }
}

static void window_end(void)
{
    uint8_t x, y;

    for (y = 9; y < 15; ++y)
        for (x = 10; x < 22; ++x)
            text_put(x, y, TEXT_NONE, 0);
}

static void mark(uint8_t x, uint8_t y, uint8_t n, uint8_t ink)
{
    uint8_t *p = (uint8_t *)0x6000 + ((uint16_t)(y + 4) * 80) + ((x + 4) << 1) + 1;

    for (; n; --n, p += 2)
        *p = ink << 4;
}

static uint8_t players_choose(void)
{
    uint8_t n = 1;

    window(0xC320, 0xC359);
    space_up();
    for (;;) {
        mark(11, 10, 3, n == 1 ? 15 : 7);
        mark(18, 10, 3, n == 2 ? 15 : 7);
        wait_ticks(1);
        keys_read();
        if (SPACE_HELD)
            return n;
        if (RIGHT_HELD)
            n = 2;
        if (LEFT_HELD)
            n = 1;
    }
}

/* WORKAROUND(z88dk #3217): plain arrays, and not a pointer to each. An index
 * into an array of a bank makes z80asm warn "integer range". */
static const uint8_t col_body[4] = { 8, 8, 21, 22 }, row_body[4] = { 9, 13, 13, 9 }, ink_body[4] = { 2, 5, 6, 4 };
static const uint8_t *col = col_body, *row = row_body, *ink = ink_body;

/* The knots between the pictures light up, 2 x 2 characters. */
static uint8_t hero_choose(uint8_t n, uint8_t taken)
{
    uint8_t t, i, x, y;

    space_up();
    for (;;) {
        for (t = 0; t < 14; ++t) {
            i = t > 3 && t < 11 ? ink[n] + 8 : 15;
            for (y = 0; y < 2; ++y)
                for (x = 0; x < 2; ++x)
                    text_put(col[n] + x, row[n] + y, ' ', i);
            wait_ticks(1);
        }
        keys_read();
        if (SPACE_HELD)
            break;
        i = n;
        if (LEFT_HELD) {
            n = (n + 1) & 3;
            if (n == taken)
                n = (n + 1) & 3;
        } else if (RIGHT_HELD) {
            n = (n - 1) & 3;
            if (n == taken)
                n = (n - 1) & 3;
        }
        if (i != n)
            for (y = 0; y < 2; ++y)
                for (x = 0; x < 2; ++x)
                    text_put(col[i] + x, row[i] + y, TEXT_NONE, 0);
    }
    return n;
}

/* The page of the controls: 4 lines from row 8, player 2 is 15 columns on. */
static uint8_t control_choose(uint8_t who)
{
    uint8_t n = 0, x = who ? 19 : 4, ink = ((uint8_t *)0x6000)[(8 + 4) * 80 + 8 * 2 + 1] >> 4;

    space_up();
    for (;;) {
        mark(x, 8 + n, 8, 15);
        wait_ticks(10);
        keys_read();
        if (SPACE_HELD)
            return n;
        mark(x, 8 + n, 8, ink);
        if (DOWN_HELD)
            n = (n + 1) & 3;
        else if (UP_HELD)
            n = (n - 1) & 3;
    }
}

void *front_title(void)
{
    uint8_t two;

    space_up();
    do {
        wait_ticks(1);
        keys_read();
    } while (tune_playing() && !SPACE_HELD);
    sound_stop();
    ZXN_NEXTREG(REG_DISPLAY_CONTROL, 0x00);
    sp_far16_ptr(text_font, (void *)1, BANK_VIEW);
    win_end();
    page_show(0xCE71);
    space_up();
    space_down();
    page_show(0xD189);
    space_up();
    space_down();
    text_clear();
    picture_show();
    wait_ticks(50);
    two = players_choose();
    window(0xC3AF, 0xC3E8);
    wait_ticks(75);
    window_end();
    hero[0] = hero_choose(0, NOBODY);
    if (two == 2) {
        window(0xC46B, 0xC4A4);
        wait_ticks(75);
        window_end();
        hero[1] = hero_choose((hero[0] + 1) & 3, hero[0]);
    } else {
        hero[1] = chance() & 3;
        if (hero[1] == hero[0])
            hero[1] = (hero[1] + 1) & 3;
    }
    ZXN_NEXTREG(REG_DISPLAY_CONTROL, 0x00);
    page_show(0xD4C2);
    control[0] = control_choose(0);
    control[1] = control_choose(1);
    space_up();
    text_clear();
    sp_far16_ptr(text_font, 0, BANK_VIEW);
    win_end();
    return 0;
}

/* --- the best scores -------------------------------------------------------- */

/* 10 for each character: 3 letters, each with 2 bits of the first digits of the
 * score in its top bits, then 6 digits. The start is the original's list. */
typedef struct { uint8_t letter[3], score[3]; } best_t;
static best_t best[4][10];
static uint8_t best_ready;

static void best_load(void)
{
    uint8_t n, *p = (uint8_t *)best;

    for (n = 0; n < 240; ++n)
        *p++ = orig_get(0x8826 + n);
    best_ready = 1;
}

static uint8_t over_of(best_t *b)
{
    return (b->letter[0] >> 6) << 4 | (b->letter[1] >> 6) << 2 | b->letter[2] >> 6;
}

static uint8_t higher(best_t *a, best_t *b)
{
    uint8_t n;

    if (over_of(a) != over_of(b))
        return over_of(a) > over_of(b);
    for (n = 0; n < 3; ++n)
        if (a->score[n] != b->score[n])
            return a->score[n] > b->score[n];
    return 0;
}

static void best_add(uint8_t who, best_t *b)
{
    best_t *list = best[who];
    uint8_t n;

    for (n = 10; n && higher(b, &list[n - 1]); --n)
        if (n < 10)
            list[n] = list[n - 1];
    if (n < 10)
        list[n] = *b;
}

static void best_show(uint8_t who)
{
    static const uint16_t name[4] = { 0x7E21, 0x7E29, 0x7E33, 0x7E3B };
    uint8_t n, i, x, c, y, len = orig_get(name[who]), shown;
    best_t *b = best[who];

    text_window(0, 0, 32, 20);
    for (n = 0; n < len; ++n)
        text_put(((32 - len) >> 1) + n, 1, orig_get(name[who] + 1 + n), ink[who]);
    for (n = 0, y = 4; n < 10; ++n, ++y, ++b) {
        if (n == 9)
            text_put(7, y, '1', ink[who]);
        text_put(8, y, n == 9 ? '0' : '1' + n, ink[who]);
        text_put(9, y, 0x80, ink[who]);
        for (i = 0; i < 3; ++i) {
            c = (b->letter[i] & 0x3F) + 0x40;
            text_put(11 + i, y, c == 0x40 ? ' ' : c, ink[who]);
        }
        c = over_of(b) & 15;
        shown = c;
        x = 15;
        text_put(x++, y, shown ? '0' + c : ' ', ink[who]);
        for (i = 0; i < 6; ++i) {
            c = i & 1 ? b->score[i >> 1] & 15 : b->score[i >> 1] >> 4;
            if (c || i == 5)
                shown = 1;
            text_put(x++, y, shown ? '0' + c : ' ', ink[who]);
        }
    }
}

static void controls_read(void)
{
    uint8_t n;

    keys_read();
    for (n = 0; n < 2; ++n)
        player[n].keys = control_read(control[n] | (n << 3));
}

void *front_scores(void)
{
    uint8_t who = 0, t;

    if (!best_ready)
        best_load();
    text_clear();
    sp_far16(panel_all, BANK_VIEW);
    for (;;) {
        best_show(who);
        for (t = 0; t < 128; ++t) {
            controls_read();
            sp_far16(rules_joins_far, BANK_PLAY);
            if (!(player[0].powers & player[1].powers & P_DEAD))
                return 0;
            wait_ticks(2);
        }
        who = (who + 1) & 3;
    }
}

/* --- the names -------------------------------------------------------------- */

static best_t entry_body[2];            /* a pointer to each: as above */
static best_t *entry = entry_body;
static uint8_t letter_body[4];
static uint8_t *at_letter = letter_body, *moved = letter_body + 2;

#define S_NAME 2

static void name_step(uint8_t who)
{
    player_t *p = &player[who];
    best_t *b = &entry[who];
    uint8_t x = who ? 23 : 6, n, c, k = p->keys;

    if (p->state & 0x80) {
        p->state = S_NAME;
        at_letter[who] = 0;
        moved[who] = ticks;
        text_window(who ? 17 : 0, 20, 15, 4);
        c = world.over[who];
        for (n = 0; n < 3; ++n) {
            b->letter[n] = 'A';
            b->score[n] = p->score[n];
        }
    } else if (k & K_MAGIC) {
        c = world.over[who];
        for (n = 3; n; --n) {
            b->letter[n - 1] = ((b->letter[n - 1] == ' ' ? 0 : b->letter[n - 1] - 0x40) & 0x3F) | (c & 3) << 6;
            c >>= 2;
        }
        best_add(hero[who], b);
        world.over[who] = 0;
        p->state = 0;
        sp_far16(panel_all, BANK_VIEW);
        return;
    } else if ((uint8_t)(ticks - moved[who]) >= 8) {
        n = at_letter[who];
        c = b->letter[n];
        if (k & 0x0F)
            moved[who] = ticks;
        if ((k & K_LEFT) && n)
            --at_letter[who];
        if ((k & K_RIGHT) && n != 2)
            ++at_letter[who];
        if (c == ' ')
            c = 0x40;
        if (k & K_UP)
            c = c == 'Z' ? 0x40 : c + 1;
        if (k & K_DOWN)
            c = c == 0x40 ? 'Z' : c - 1;
        b->letter[n] = c == 0x40 ? ' ' : c;
    }
    for (n = 0; n < 3; ++n)
        text_put(x + n, 20, b->letter[n], n == at_letter[who] ? 15 : 7);
}

void *front_names(void)
{
    uint8_t who;

    for (who = 0; who < 2; ++who)
        if ((player[who].powers & P_DEAD) && player[who].state)
            name_step(who);
    return 0;
}

/* --- the next level --------------------------------------------------------- */

void *front_level(void)
{
    chance_stir(ticks);                 /* the time of the player */
    level_choose();
    win_a(PAGE_LEVELS + ((world.map - 1) >> 4));
    level_make(WIN_A + ((uint16_t)((world.map - 1) & 15) << 9));
    return 0;
}
