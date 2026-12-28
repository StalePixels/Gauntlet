/* What is always there: the interrupt, the keys, chance, the windows, and the
 * copies that must be fast. */

#include <arch/zxn.h>
#include <intrinsic.h>
#include <z80.h>

#include "irq/irq.h"
#include "game.h"

volatile uint8_t ticks;
uint8_t rows[8];
uint8_t control[2], hero[2];
scroll_t scroll[2];
volatile uint8_t set_next, set_shown, set_step, show_on;
uint8_t set_late;
uint8_t *cell_from, *cell_to;

static uint8_t slow, part;              /* at 60 Hz, 5 frames in 6 count */
static uint8_t vectors[63];

void win_a(uint8_t page) __z88dk_fastcall
{
    ZXN_WRITE_MMU0(page);
}

void win_b(uint8_t page) __z88dk_fastcall
{
    ZXN_WRITE_MMU1(page);
}

void win_end(void)
{
    ZXN_WRITE_MMU0(0xFF);
    ZXN_WRITE_MMU1(0xFF);
}

static uint8_t *send_from;

/* 128 sprites of 5 bytes. */
static void sprites_send(void) __naked
{
__asm
    ld bc,0x303b
    xor a
    out (c),a
    ld hl,(_send_from)
    ld bc,0x0057
    otir
    otir
    ld b,128
    otir
    ret
__endasm;
}

static void frame(void)
{
    uint8_t old, n;
    scroll_t *s;

    if (slow) {
        part += 5;
        if (part < 6)
            return;
        part -= 6;
    }
    ++ticks;
    if (show_on) {
        if (++set_step >= 4) {
            if (set_next != NO_SET) {
                set_shown = set_next;
                set_next = NO_SET;
                set_step = 0;
            } else {
                set_step = 3;
                if (set_late != 255)
                    ++set_late;
            }
        }
        n = set_step;
        s = &scroll[set_shown];
        ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, (uint8_t)s->x[n]);
        ZXN_NEXTREGA(0x71, (uint8_t)(s->x[n] >> 8));
        ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, s->y[n]);
        old = ZXN_READ_MMU3();
        ZXN_WRITE_MMU3(PAGE_SPRITES);
        send_from = (uint8_t *)0x6000 + (set_shown ? 2560 : 0) + 640 * n;
        sprites_send();
        ZXN_WRITE_MMU3(old);
    }
    sound_frame();
}

void machine_start(void)
{
    uint8_t *table = (uint8_t *)(((uint16_t)vectors + 31) & 0xFFE0);

    slow = sp_video_is_60hz();
    set_next = NO_SET;
    sp_irq_im2_on(table, frame);
}

void wait_ticks(uint8_t n)
{
    uint8_t from = ticks;

    while ((uint8_t)(ticks - from) < n)
        intrinsic_halt();
}

/* Once in a pass of 4 ticks. A key that was held at any of its reads counts. */
void keys_read(void)
{
    uint8_t n, row = 0xFE;

    for (n = 0; n < 8; ++n) {
        rows[n] = z80_inp(((uint16_t)row << 8) | 0xFE) | 0xE0;
        row = row << 1 | 1;
    }
}

#define HELD(row, bit) (!(rows[row] & (1 << (bit))))

uint8_t control_read(uint8_t which) __z88dk_fastcall
{
    uint8_t r = 0, n;

    switch (which) {
    case 0:                             /* Sinclair 2: 6 to 0 */
        if (HELD(4, 1)) r |= K_UP;
        if (HELD(4, 2)) r |= K_DOWN;
        if (HELD(4, 4)) r |= K_LEFT;
        if (HELD(4, 3)) r |= K_RIGHT;
        if (HELD(4, 0)) r |= K_FIRE;
        break;
    case 0x08:                          /* Sinclair 1: 1 to 5, for player 2 */
        if (HELD(3, 3)) r |= K_UP;
        if (HELD(3, 2)) r |= K_DOWN;
        if (HELD(3, 0)) r |= K_LEFT;
        if (HELD(3, 1)) r |= K_RIGHT;
        if (HELD(3, 4)) r |= K_FIRE;
        break;
    case 1:
    case 0x09:                          /* Kempston: right, left, down, up, fire */
        n = z80_inp(0x1F);
        if (n & 0x08) r |= K_UP;
        if (n & 0x04) r |= K_DOWN;
        if (n & 0x02) r |= K_LEFT;
        if (n & 0x01) r |= K_RIGHT;
        if (n & 0x10) r |= K_FIRE;
        break;
    case 2:
    case 0x0A:                          /* cursor keys and 0 */
        if (HELD(4, 3)) r |= K_UP;
        if (HELD(4, 4)) r |= K_DOWN;
        if (HELD(3, 4)) r |= K_LEFT;
        if (HELD(4, 2)) r |= K_RIGHT;
        if (HELD(4, 0)) r |= K_FIRE;
        break;
    case 3:
        if (HELD(3, 0)) r |= K_UP;
        if (HELD(2, 0)) r |= K_DOWN;
        if (HELD(1, 1)) r |= K_LEFT;
        if (HELD(1, 2)) r |= K_RIGHT;
        if (HELD(0, 1)) r |= K_FIRE;
        break;
    default:
        if (HELD(4, 2)) r |= K_UP;
        if (HELD(5, 2)) r |= K_DOWN;
        if (HELD(6, 2)) r |= K_LEFT;
        if (HELD(6, 1)) r |= K_RIGHT;
        if (HELD(7, 2)) r |= K_FIRE;
    }
    return r;
}

uint8_t orig_get(uint16_t at) __z88dk_fastcall
{
    at -= ORIG_FIRST;
    return sp_peek(at, DATA_GAME);
}

void cell_send(void) __naked
{
__asm
    push ix
    ld hl,(_cell_from)
    ld de,(_cell_to)
    ld ixl,16
cell_column:
    ld a,d
    ld ixh,e
    REPT 16
    ldi
    ENDR
    ld d,a
    inc d
    ld e,ixh
    dec ixl
    jp nz,cell_column
    pop ix
    ret
__endasm;
}

/* The interrupt uses the same port, so it waits. */
void pattern_send(uint8_t n, uint8_t *from) __z88dk_callee __naked
{
    (void)n; (void)from;
__asm
    pop hl
    dec sp
    pop af              ; n
    pop de              ; from
    push hl
    rrca                ; the half goes to bit 7, n / 2 to bits 0 to 5
    di
    ld bc,0x303b
    out (c),a
    ex de,hl
    ld bc,0x805b
    otir
    ei
    ret
__endasm;
}
