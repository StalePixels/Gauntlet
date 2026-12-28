#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "mem/mem.h"
#include "spooge.h"
#include "rules/rules.h"
#include "sound.h"

/* Code. Call it with sp_far16. */
#define BANK_PLAY SP_BANK16(16)         /* the rules */
#define BANK_VIEW SP_BANK16(17)
#define BANK_FRONT SP_BANK16(18)        /* title, choice, names, and rules/level.c */

/* Pages. gfx/pictures.json has 48 to 56 for the original's bytes and 96 to 117
 * for the finished pictures. */
#define L2_BANK 9
#define PAGE_L2 18                      /* to 27: 320 x 256 */
#define PAGE_STORE 118                  /* 2 pages: the cells of this level, by columns */
#define PAGE_PATTERNS 120               /* 5 pages: 64 sprite patterns of 4 bits in each */
#define PAGE_SPRITES 125                /* the attributes: 2 sets of 4 frames */
#define PAGE_LEVELS 126                 /* 8 pages: the 128 levels, 512 bytes each */

/* Windows for data in MMU0 and MMU1. The ROM is not there during play. */
#define WIN_A ((uint8_t *)0x0000)
#define WIN_B ((uint8_t *)0x2000)
void win_a(uint8_t page) __z88dk_fastcall;
void win_b(uint8_t page) __z88dk_fastcall;
void win_end(void);                     /* puts the ROM back, for the card */

/* --- machine.c, main memory ------------------------------------------------ */

extern volatile uint8_t ticks;          /* 50 in a second, also at 60 Hz */
void machine_start(void);
void wait_ticks(uint8_t n);
void keys_read(void);                   /* fills `rows` */
extern uint8_t rows[8];                 /* half rows, from CAPS SHIFT, 0 = held */
uint8_t control_read(uint8_t which) __z88dk_fastcall;    /* K_ bits of a kind of control */
extern uint8_t control[2];              /* 0 Sinclair, 1 Kempston, 2 cursor keys, 3 keys */
extern uint8_t hero[2];                 /* the character of each player */

/* The picture of a pass: what the interrupt shows in 4 frames. */
typedef struct { uint16_t x[4]; uint8_t y[4]; } scroll_t;
extern scroll_t scroll[2];
extern volatile uint8_t set_next, set_shown, set_step;
extern volatile uint8_t show_on;        /* the interrupt sends scroll and sprites */
#define NO_SET 0xFF
extern uint8_t set_late;                /* passes that came too late */

void cell_send(void);                   /* 16 x 16 from cell_from to cell_to, by columns */
extern uint8_t *cell_from, *cell_to;
void pattern_send(uint8_t n, uint8_t *from) __z88dk_callee;

/* --- bank view ------------------------------------------------------------- */

void *view_start(void);                 /* once: makes tiles and patterns */
void *view_level(void);                 /* the tiles and colours of a level */
void *view_first(void);                 /* the whole screen, at once */
void *view_pass(void);                  /* the picture of the pass that is done */
void *view_message(void);               /* the box for world.told */
void *view_message_end(void);
void *view_intro(void);                 /* "LEVEL : n" */
void *view_off(void);
void *panel_all(void);
void *panel_pass(void);

/* Text on the tilemap: columns and rows of 8 pixels in the 256 x 192 screen.
 * Colours 0 to 7 are the Spectrum's, 8 to 15 black on those. These are in main
 * memory. */
void text_put(uint8_t x, uint8_t y, uint8_t c, uint8_t colour);
void text_window(uint8_t x, uint8_t y, uint8_t w, uint8_t h);   /* black */
void text_clear(void);
void *text_font(void *front);           /* 0 the game's, else that of the front end */
#define TEXT_NONE 0xFF

/* --- bank play: rules.h, as main memory calls it ---------------------------- */

void *rules_start_far(void);
void *rules_new_game_far(void);
void *rules_joins_far(void);
void *rules_pass_far(void);             /* a pass, and its 4 frames */
void *level_begin_far(void);
void *panel_news_far(void);

/* --- bank front ------------------------------------------------------------ */

void *front_title(void);
void *front_scores(void);               /* until a player joins */
void *front_names(void);                /* the dead players write their names: one step */
void *front_level(void);                /* the next level: which one, and its map */

/* --- main memory ----------------------------------------------------------- */

extern tables_t tables;
uint8_t orig_get(uint16_t at) __z88dk_fastcall;          /* a byte of the region `game` */
#define ORIG_FIRST 0x73DA

#endif
