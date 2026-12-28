/* The start, and the loop of the game. */

#include <string.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "game.h"

/* The interrupt must not come while a file is read: it uses MMU3. show_on is 0
 * then, and the sound needs no page. */

static void tables_load(void)
{
    static const struct { uint16_t at; void *to; uint8_t n; } part[] = {
        { 0x8418, tables.dir_bits, 8 }, { 0x8460, tables.slide, 9 }, { 0x8469, tables.squares, 17 },
        { 0x7D0C, tables.look_of, 16 }, { 0x7D1C, tables.magic, 24 }, { 0x7D34, tables.hurt, 48 },
        { 0x7D64, tables.shot_power, 12 }, { 0x7D70, tables.fight_power, 12 }, { 0x7D7C, tables.shot_step, 16 },
        { 0x7CFE, tables.born, 16 }, { 0x7DA4, tables.line_step, 16 }, { 0x7DB4, tables.edges, 4 },
        { 0x84BD, tables.chances, 3 }, { 0x84B3, &tables.death_score, 1 }
    };
    uint8_t i, n, *to;
    uint16_t at;

    for (i = 0; i < sizeof part / sizeof part[0]; ++i) {
        to = part[i].to;
        at = part[i].at;
        for (n = part[i].n; n; --n)
            *to++ = orig_get(at++);
    }
}

static orig_read_t track;

/* All 128 levels stay in RAM. */
static uint8_t levels_load(void)
{
    uint8_t t;

    track.file = 0;
    track.pos = 5376;
    track.len = 4096;
    for (t = 0; t < 16; ++t) {
        track.page = PAGE_LEVELS + (t >> 1);
        track.off = t & 1 ? 4096 : 0;
        if ((uint8_t)(uint16_t)sp_far8_ptr(orig_read, &track, SPO_PAGE_DISK) != SPO_OK)
            return SPO_READ;
        track.pos += 4352;
    }
    return SPO_OK;
}

/* The card gave no data after the start-up: nothing can go on. */
static void failed(void)
{
    ZXN_NEXTREG(REG_FALLBACK_COLOR, 0xE0);
    intrinsic_di();
    for (;;)
        ;
}

static void load(void)
{
    if (load_group(GROUP_TILES) || load_group(GROUP_SPRITES) || load_group(GROUP_TEXT) || load_group(GROUP_PAGE)
        || load_group(GROUP_CHOICE) || levels_load())
        failed();
    load_palette(SET_SPRITES, RPC_SELECT_SPRITES_PALETTE_0);
    tables_load();
    sound_load();
}

static void controls(void)
{
    uint8_t n;

    keys_read();
    for (n = 0; n < 2; ++n)
        player[n].keys = control_read(control[n] | (n << 3));
    if (!(rows[0] & 0x01))
        player[0].keys |= K_MAGIC;              /* CAPS SHIFT */
    if (!(rows[7] & 0x01))
        player[1].keys |= K_MAGIC;              /* SPACE */
}

#define ALL_DEAD (player[0].powers & player[1].powers & P_DEAD)
#define P_HELD (!(rows[5] & 0x01))

static void pause(void)
{
    if (!P_HELD)
        return;
    while (P_HELD)
        keys_read();
    while (!P_HELD)
        keys_read();
    while (P_HELD)
        keys_read();
}

/* Time for the players to read, while a dead one can join or write. */
static void hold(uint8_t passes)
{
    for (; passes; --passes) {
        controls();
        sp_far16(front_names, BANK_FRONT);
        sp_far16(rules_joins_far, BANK_PLAY);
        sp_far16(panel_pass, BANK_VIEW);
        wait_ticks(2);
    }
}

#define READ_AT 1               /* AGENTS.md, Time: test/next/sprites.py measures the work */

static void level_play(void)
{
    sp_far16(view_off, BANK_VIEW);
    sp_far16(front_level, BANK_FRONT);
    sp_far16(level_begin_far, BANK_PLAY);
    world.frames = 0;
    world.health_at = 0x40;
    sp_far16(view_level, BANK_VIEW);
    sp_far16(view_intro, BANK_VIEW);
    sp_far16(panel_all, BANK_VIEW);
    tune_play(TUNE_LEVEL);
    hold(130);
    sp_far16(view_first, BANK_VIEW);
    sp_far16(view_message_end, BANK_VIEW);
    if (world.now & W_TREASURE)
        tune_play(TUNE_ROOM);
    for (;;) {
        /* The keys as late as the work allows: the pass shows 4 - READ_AT frames
         * after them. */
        while (set_next != NO_SET || set_step < READ_AT)
            intrinsic_halt();
        controls();
        pause();
        sp_far16(front_names, BANK_FRONT);
        sp_far16(rules_pass_far, BANK_PLAY);
        sp_far16(view_pass, BANK_VIEW);
        sp_far16(panel_pass, BANK_VIEW);
        if (world.goes & G_MESSAGE) {
            world.goes &= ~G_MESSAGE;
            sp_far16(view_message, BANK_VIEW);
            sound(16);
            hold(50);
            sp_far16(view_message_end, BANK_VIEW);
        }
        if (world.goes & G_ENDS)
            break;
    }
    do {
        ++world.pass;
        sp_far16(panel_news_far, BANK_PLAY);
    } while ((player[0].news | player[1].news) & 0x3F);
    sp_far16(panel_pass, BANK_VIEW);
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);          /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    load();
    ZXN_NEXTREG(REG_FALLBACK_COLOR, 0);
    ZXN_NEXTREG(REG_SPRITE_TRANSPARENCY_INDEX, 0);
    machine_start();
    tune_play(TUNE_TITLE);
    sp_far16(view_start, BANK_VIEW);
    sp_far16(front_title, BANK_FRONT);
    sp_far16(rules_start_far, BANK_PLAY);
    player[0].powers = player[1].powers = P_DEAD;
    player[0].news = player[1].news = N_GONE | N_LEAVES;
    for (;;) {
        sp_far16(rules_new_game_far, BANK_PLAY);
        sp_far16(view_off, BANK_VIEW);
        sp_far16(front_scores, BANK_FRONT);
        do
            level_play();
        while (!ALL_DEAD);
        while ((player[0].state | player[1].state) & 0xFE) {
            controls();
            sp_far16(front_names, BANK_FRONT);
            sp_far16(panel_pass, BANK_VIEW);
            wait_ticks(4);
        }
        world.first_map = world.last_map;
    }
}
