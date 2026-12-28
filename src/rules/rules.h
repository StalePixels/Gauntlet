#ifndef RULES_H
#define RULES_H

/* The rules of the game. They change the state and never draw. They have no
 * hardware in them, so they compile for the computer too (test/rules/). */

#include <stdint.h>

#ifndef __SDCC                          /* as on the Next: no gaps in a struct */
#pragma pack(push, 1)
#endif

/* A map is 32 x 32 cells and joins at its edges. A place is 0 to 127: 4 to a
 * cell, so 1 is 4 pixels. */
#define MAP 1024
#define AT(x, y) (((uint16_t)((y) & 0x7C) << 3) | (((x) & 0x7F) >> 2))

/* Cells. A wall has a bit for each side that joins another wall. */
#define C_WALL_ALONE 0x10
#define C_DOOR 0x11
#define C_TREASURE 0x13
#define C_CIDER 0x14
#define C_FOOD 0x15
#define C_POTION 0x16
#define C_POTION_HARD 0x17
#define C_HIDE 0x18
#define C_POWER 0x19            /* and the five after it */
#define C_KEY 0x1F
#define C_GENERATOR 0x20        /* 15 of them: 5 kinds, 3 strengths */
#define C_TRAP 0x2F
#define C_TRANSPORT 0x30
#define C_POISON 0x31
#define C_KEYS 0x32
#define C_SOFT 0x33             /* a wall that shots break, in 3 states */
#define C_EXIT 0x36
#define C_TRAPPED 0x80

/* player_t.keys */
#define K_UP 0x01
#define K_DOWN 0x02
#define K_LEFT 0x04
#define K_RIGHT 0x08
#define K_FIRE 0x10
#define K_MAGIC 0x20

/* player_t.news: what changed. The panel takes one at a time, and until then
 * the same thing cannot change again. */
#define N_HEALTH 0x01
#define N_SCORE 0x02
#define N_KEY_MORE 0x04
#define N_KEY_LESS 0x08
#define N_POTION_MORE 0x10
#define N_POTION_LESS 0x20
#define N_LEAVES 0x40           /* is on an exit */
#define N_GONE 0x80             /* is not in the level */

/* player_t.state. Bits 6 and 7 count the steps of the walk. */
#define S_APPEARS 0x01
#define S_WANTS_MOVE 0x02       /* stepped on a transporter */
#define S_IN_MOVE 0x04
#define S_TOUCHES 0x08          /* walks against the other player */
#define S_PUSHED 0x10

/* player_t.powers */
#define P_ARMOUR 0x01
#define P_PICKUP 0x02
#define P_MAGIC 0x04
#define P_SHOT 0x08
#define P_SPEED 0x10
#define P_FIGHT 0x20
#define P_STUNNED 0x40
#define P_DEAD 0x80

/* A shot. dir: SHOT_NONE, SHOT_ENDS, or the direction, with bit 7 before its
 * first step. The shot of a player has his character in dir and flags. */
#define SHOT_NONE 0xFF
#define SHOT_ENDS 0x20
typedef struct { uint8_t x, y, dir, flags; } shot_t;
#define F_MONSTER 0x80
#define F_LOB 0x40              /* a rock: the low half of flags counts down */

/* 32 bytes, in the order of the original. */
typedef struct {
    uint8_t x, y;
    uint8_t health[2];          /* BCD, high byte first, as all numbers here */
    uint8_t score[3];
    uint8_t keys;               /* what is held */
    uint8_t door_keys, potions;
    uint8_t hidden;             /* passes that nobody sees him */
    uint8_t news;
    uint8_t level;              /* the level he goes to; treasures in a treasure room */
    uint8_t look;               /* direction, or the step of an appearance */
    uint8_t state;
    uint8_t picture;
    shot_t shot;                /* shot.flags is the character * 8 */
    uint8_t powers;
    uint8_t stats;
    uint8_t timer;
    uint8_t hurt[6];            /* damage from a touch: ghosts, then others */
    uint8_t met;                /* the cell in the way */
    uint16_t met_at;
} player_t;

/* look: kind in bits 5 to 7, strength in 3 and 4, direction in 0 to 2. */
typedef struct { uint8_t x, y, look, flags; } monster_t;
#define M_GHOST 0x00
#define M_GRUNT 0x20
#define M_DEMON 0x40
#define M_LOBBER 0x60
#define M_SORCERER 0x80
#define M_DEATH 0xA0
#define MF_HIDDEN 0x08
#define MF_MADE 0x04            /* by a generator */
#define MF_TURN 0x10            /* which way round an obstacle */
#define MF_BLOCKED 0x20
#define MONSTERS 200
#define SHOTS 16

/* world.now, for the level */
#define W_PLAY_MAGIC 0x01       /* a shot hit a potion */
#define W_TICK 0x04             /* the walk of the monsters steps */
#define W_MAGIC 0x08
#define W_STUN 0x10
#define W_HURT 0x20
#define W_TREASURE 0x40
/* world.goes */
#define G_NO_DOORS 0x01         /* the doors went */
#define G_NO_WALLS 0x02         /* the walls are exits */
#define G_MESSAGE 0x04
#define G_TIME_OUT 0x08
#define G_POWER_HERE 0x10       /* a power is hidden in this level */
#define G_ENDS 0x80

/* world.message */
#define T_TREASURES 0x40
#define T_POISON 0x80

typedef struct {
    uint8_t level;              /* the number that the player sees */
    uint8_t map;                /* the map of the disk that is loaded, 1 to 128 */
    uint8_t now, goes, pass;
    uint8_t view_x, view_y, mid_x, mid_y;
    uint8_t start_x, start_y;
    uint8_t frames;             /* of 50 Hz */
    uint8_t tick, tick_due;     /* frames to the next W_TICK */
    uint8_t health_at;
    uint8_t quiet;              /* 64 frames each: no hit and nothing taken */
    uint8_t births;             /* the chance of a generator */
    uint8_t wait_magic;         /* passes to the next potion */
    uint8_t magic_gen, magic_ghost, magic_other;
    uint8_t magic_hits, magic_deaths, death_score;      /* BCD */
    uint8_t magic_by;
    uint8_t message, message_by;
    uint8_t told;               /* the last message, for the picture */
    uint8_t treasure_in;        /* levels to the next treasure room */
    uint8_t clock, clock_part;  /* of a treasure room: BCD, passes */
    uint8_t power_chance, things_most, poison_chance;
    uint8_t turned;
    uint8_t last_map, first_map;
    uint8_t flags;              /* byte 1 of the level */
    uint8_t colours;            /* byte 2 of the level */
    uint8_t recent[16];
    uint8_t door_way;           /* of the two ends of a door that opens */
    uint16_t door_at[2];
    uint8_t over[2];            /* times that a score went past its end */
    uint8_t pending[2];         /* keys from a bag, still to come */
    uint8_t bags;
    struct { uint16_t at; uint8_t keys; } bag[8];
} world_t;

/* On the Next these are in the screen of the ULA, which is off: 0x4000 to
 * 0x57FF. sound.c has the part from 0x4900 on. */
#ifdef __SDCC
#define cells ((uint8_t *)0x4000)
#define monster ((monster_t *)0x4400)
#define drained ((uint8_t *)0x4720)
#define monster_went ((uint8_t *)0x47A0)
#else
extern uint8_t cells[MAP];
extern monster_t monster[MONSTERS];
extern uint8_t drained[128];
extern uint8_t monster_went[MONSTERS];
#endif
/* drained: what each Death took, 2 for each, one a player.
 * monster_went, for the picture: a direction + 8 when it moved in this pass. */
extern player_t player[2];
extern world_t world;
extern uint8_t monsters;
/* The shots that the demons ask for: a place and a look for each direction,
 * for player 1 and then for player 2. x is 0xFF when there is none. */
extern shot_t wish[16];
extern uint8_t shot_room[12 + 4 * (SHOTS + 2)];
#define SHOT(n) ((shot_t *)(shot_room + 12) + (n))
extern uint8_t shots;

/* The tables of the original, which the game copies from the player's file. */
typedef struct {
    uint8_t dir_bits[8];        /* 0x8418 */
    uint8_t slide[9];           /* 0x8460 */
    uint8_t squares[17];        /* 0x8469: by distance / 4 */
    uint8_t look_of[16];        /* 0x7D0C */
    uint8_t magic[24];          /* 0x7D1C */
    uint8_t hurt[48];           /* 0x7D34 */
    uint8_t shot_power[12];     /* 0x7D64 */
    uint8_t fight_power[12];    /* 0x7D70 */
    int8_t shot_step[16];       /* 0x7D7C */
    uint8_t born[16];           /* 0x7CFE */
    int16_t line_step[8];       /* 0x7DA4 */
    uint8_t edges[4];           /* 0x7DB4 */
    uint8_t chances[3];         /* 0x84BD: for the first level of all */
    uint8_t death_score;        /* 0x84B3: until a Death is hit */
} tables_t;
extern tables_t tables;

/* level.c */
void level_choose(void);                    /* sets world.map */
void level_make(const uint8_t *sector);     /* the 512 bytes of world.map */

/* pass.c */
void rules_start(void);                     /* once, when the tables are there */
void rules_new_game(void);
void level_begin(void);                     /* places the players and the view */
void rules_pass(void);
void rules_frames(uint8_t n);               /* time that went by */
void rules_join(uint8_t who);
void rules_joins(uint8_t who);              /* a dead player who holds fire */
uint8_t panel_news(void);                   /* one thing for the panel, as the original */

/* Shared by the files of the rules. */
uint8_t distance(uint8_t a, uint8_t b);     /* |a - b| on the map. Sets `ahead` */
/* For the picture: where things were before the pass. */
typedef struct { uint8_t x, y; } was_t;
extern was_t player_was[2], shot_was[SHOTS + 2], view_was;     /* shots: the players' first */
extern uint8_t ahead;                       /* 1 when a - b was not negative */
uint16_t cell_up(uint16_t at);
uint16_t cell_down(uint16_t at);
uint16_t cell_left(uint16_t at);
uint16_t cell_right(uint16_t at);
uint16_t cell_beside(uint16_t at, uint8_t bits);    /* the first of 8 neighbours */
uint16_t cell_side(uint16_t at, uint8_t n);   /* n: up, right, down, left */
uint8_t is_wall(uint8_t c);
void cell_put(uint16_t at, uint8_t c);
extern const uint8_t wall_bits[6];
uint8_t free_beside(uint8_t x, uint8_t y, uint8_t also);
void wall_remove(uint16_t at);
/* The number of the monster there, or NOBODY. */
#ifdef __SDCC
uint8_t monster_search(uint16_t yx) __z88dk_fastcall __preserves_regs(iyl,iyh);
#define monster_at(x, y) monster_search((uint16_t)(uint8_t)(y) << 8 | (uint8_t)(x))
#else
uint8_t monster_at(uint8_t x, uint8_t y);
#endif
#define NOBODY 0xFF
void monster_remove(uint8_t n);
void monsters_clear(uint8_t x, uint8_t y);
void score_add(uint8_t *shot, uint8_t low);
void score_give(uint8_t who, uint8_t high, uint8_t low);
void health_less(uint8_t who, uint8_t n);
void monsters_pass(void);
void generators_pass(void);
void far_monsters_go(void);
void shots_pass(void);
void view_follow(void);
void view_middle(void);
void players_pass(void);
void players_look(void);
void players_pads(void);
void exit_take(uint8_t who, uint8_t exit);
void generator_less(uint16_t at, uint8_t n);

/* chance.c. The test has its own, to give the original the same numbers. */
uint8_t chance(void);                       /* 0 to 255 */
uint8_t chance_r(void);                     /* 0 to 127 */
void chance_stir(uint8_t n);
extern uint16_t chance_a, chance_b;

/* Given by the program, or by the test. */
void sound(uint8_t n);

#ifndef __SDCC
#pragma pack(pop)
#endif

#endif
