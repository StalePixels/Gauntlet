/* The map on Layer 2.
 *
 * Layer 2 is 320 x 256, and the play window is 256 x 160 of it. The rest is out
 * of sight, so a cell that comes into view is drawn before it shows. It is used
 * as a ring of 20 x 16 cells. Down, a row of the map is always in the same row
 * of the ring. Across, `ring_x` goes on with the view, because 32 columns do not
 * divide by 20. */

#include <string.h>
#include "view.h"
#include "ramps.h"

#define COLS 20
#define ROWS 16
#define NOTHING 0xFF

/* Pictures of cells that are no number of a cell. */
#define PIC_SECOND 0x39                 /* transporter 2 and 3, trap 2 and 3 */

static uint8_t drawn[ROWS * COLS];      /* the picture in each cell of the ring */
/* WORKAROUND(z88dk #3217): plain arrays, and not a pointer to each. An index
 * into an array of a bank makes z80asm warn "integer range". */
static uint8_t picture_body[128];       /* by the number of the cell */
static uint8_t *picture_of = picture_body;
static const uint8_t *floor_at = floor_picture;
static uint16_t ring_x;                 /* pixels, 0 to 319: the left edge of the window */

/* 0x01 to 0x38, then 0x39 to 0x3C. */
static uint16_t picture(uint8_t n)
{
    static const uint16_t thing[] = {
        PIC_THINGS_DOOR_ACROSS, PIC_THINGS_DOOR_DOWN, PIC_THINGS_TREASURE, PIC_THINGS_CIDER, PIC_THINGS_FOOD,
        PIC_THINGS_POTION, PIC_THINGS_POTION_HARD, PIC_THINGS_HIDE, PIC_THINGS_ARMOUR, PIC_THINGS_PICKUP,
        PIC_THINGS_MAGIC, PIC_THINGS_SHOT_POWER, PIC_THINGS_SHOT_SPEED, PIC_THINGS_FIGHT, PIC_THINGS_KEY,
        PIC_THINGS_BONES1, PIC_THINGS_BONES2, PIC_THINGS_BONES3, PIC_THINGS_HOUSE1, PIC_THINGS_HOUSE2, PIC_THINGS_HOUSE3
    };
    static const uint16_t rest[] = {
        PIC_THINGS_TRAP1, PIC_THINGS_TRANSPORTER1, PIC_THINGS_POISON, PIC_THINGS_KEYS, PIC_THINGS_SOFT1, PIC_THINGS_SOFT2,
        PIC_THINGS_SOFT3, PIC_THINGS_EXIT, PIC_THINGS_EXIT4, PIC_THINGS_EXIT8, PIC_THINGS_TRANSPORTER2,
        PIC_THINGS_TRANSPORTER3, PIC_THINGS_TRAP2, PIC_THINGS_TRAP3
    };
    static const uint16_t walls[] = {
        PIC_WALLS0_0000, PIC_WALLS1_0000, PIC_WALLS2_0000, PIC_WALLS3_0000, PIC_WALLS4_0000
    };

    if (n <= C_WALL_ALONE)
        return walls[world.flags >> 3 & 7] + (n & 15);
    if (n < C_TRAP)
        return thing[n - C_DOOR];
    return rest[n - C_TRAP];
}

/* A picture over the floor, by columns, to its place in PAGE_STORE. */
static void store(uint8_t n)
{
    pic_t pic;
    uint8_t *from, *to = WIN_B + ((uint16_t)(n & 31) << 8);
    const uint8_t *ground = floor_at;
    uint8_t x, y, c;

    from = 0;
    if (n) {
        pic_get(picture(n), &pic);
        win_a(pic.page);
        from = WIN_A + pic.off;
    }
    win_b(PAGE_STORE + (n >> 5));
    for (y = 0; y < 16; ++y) {
        for (x = 0; x < 16; ++x) {
            c = PIC_TRANSPARENT;
            if (n)
                c = *from++;
            if (c == PIC_TRANSPARENT)
                c = *ground;
            ++ground;
            *to = c;
            to += 16;
        }
        to -= 255;
    }
}

static void numbers(void)
{
    uint8_t n;

    for (n = 0; n < 128; ++n)
        picture_of[n] = n < PIC_SECOND ? n : C_EXIT;
    for (n = C_GENERATOR + 6; n < C_TRAP; ++n)
        picture_of[n] = picture_of[n - 3];
}

void *view_start(void)
{
    numbers();
    sprites_make();
    text_start();
    return 0;
}

void *view_level(void)
{
    uint8_t n;

    for (n = 0; n < 0x3D; ++n)
        if (n < C_GENERATOR + 6 || n >= C_TRAP)
            store(n);
    win_end();
    load_palette(SET_TILES, RPC_SELECT_LAYER_2_PALETTE_0);
    walls_colour(world.colours >> 3 & 7);
    return 0;
}

static void cell_draw(uint8_t row, uint8_t col, uint8_t n)
{
    win_a(PAGE_STORE + (n >> 5));
    win_b(PAGE_L2 + (col >> 1));
    cell_from = WIN_A + ((uint16_t)(n & 31) << 8);
    cell_to = WIN_B + (col & 1 ? 0x1000 : 0) + (row << 4);
    cell_send();
}

/* Draws what is not there yet, of the cells in the window. */
static void cells_draw(void)
{
    uint8_t r, c, n, col, x, left = world.view_x >> 2, top = world.view_y >> 2, first = ring_x >> 4;
    uint8_t *d, *line;

    for (r = 0; r < 11; ++r, ++top) {
        line = cells + ((uint16_t)(top & 31) << 5);
        d = drawn + (uint16_t)(top & 15) * COLS;
        x = left;
        col = first;
        for (c = 17; c; --c) {
            n = picture_of[line[x & 31] & 0x7F];
            if (d[col] != n) {
                d[col] = n;
                cell_draw(top & 15, col, n);
            }
            ++x;
            if (++col == COLS)
                col = 0;
        }
    }
}

static void scroll_make(uint8_t set)
{
    int8_t dx = (int8_t)((world.view_x - view_was.x) << 1), dy = (int8_t)((world.view_y - view_was.y) << 1);
    uint8_t n;
    int16_t x;
    scroll_t *s = &scroll[set];

    /* dx is 2 places at most, so 8 pixels: it is pixels for each frame, times 2 */
    dx >>= 1;
    dy >>= 1;
    x = (int16_t)ring_x + 288 - 3 * dx;
    for (n = 0; n < 4; ++n) {
        s->x[n] = (uint16_t)x % 320;
        s->y[n] = (uint8_t)((world.view_y << 2) - 32 - (3 - n) * dy);
        x += dx;
    }
}

static void ring_move(void)
{
    int8_t d = (int8_t)((world.view_x - view_was.x) << 1) >> 1;
    int16_t x = (int16_t)ring_x + d * 4;

    if (x < 0)
        x += 320;
    if (x >= 320)
        x -= 320;
    ring_x = x;
}

static void animate(void)
{
    static const uint8_t step[4] = { 0, 1, 2, 1 };
    uint8_t n = step[world.pass >> 1 & 3];

    picture_of[C_TRANSPORT] = n ? PIC_SECOND - 1 + n : C_TRANSPORT;
    picture_of[C_TRAP] = n ? PIC_SECOND + 1 + n : C_TRAP;
}

void *view_first(void)
{
    uint8_t n;

    ZXN_NEXTREG(REG_LAYER_2_RAM_BANK, L2_BANK);
    ZXN_NEXTREG(0x70, 0x10);                    /* 320 x 256, 8 bits */
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x01);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 16);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 143);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 32);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 191);
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x02);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 16);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 143);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 32);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, 191);
    ZXN_NEXTREG(REG_SPRITE_LAYER_SYSTEM, 0x73); /* sprites on, clipped over the border, 0 in front; text, sprites, map */
    memset(drawn, NOTHING, sizeof drawn);
    view_was.x = world.view_x;
    view_was.y = world.view_y;
    ring_x = (world.view_x & 3) << 2;
    for (n = 0; n < 2; ++n) {
        player_was[n].x = player[n].x;
        player_was[n].y = player[n].y;
    }
    memset(monster_went, 0, MONSTERS);
    animate();
    cells_draw();
    scroll_make(0);
    sprites_pass(0);
    set_next = NO_SET;
    set_shown = 0;
    set_step = 3;
    show_on = 1;
    ZXN_NEXTREG(REG_DISPLAY_CONTROL, 0x80);   /* Layer 2 on */
    return 0;
}

void *view_off(void)
{
    show_on = 0;
    ZXN_NEXTREG(REG_DISPLAY_CONTROL, 0x00);
    ZXN_NEXTREG(REG_SPRITE_LAYER_SYSTEM, 0x10);
    return 0;
}

/* The next set must be free: main.c waits for that. */
void *view_pass(void)
{
    uint8_t set = set_shown ^ 1;

    animate();
    ring_move();
    cells_draw();
    scroll_make(set);
    sprites_pass(set);
    set_next = set;
    return 0;
}
