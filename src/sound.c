/* The effects and the tunes of the original on the AY, from the player's file.
 * No hardware here but ay_write, so the test can compile it. */

#include <string.h>
#include "sound.h"

#ifdef __SDCC
#include <z80.h>
#include "game.h"
static void ay_write(uint8_t reg, uint8_t v)
{
    z80_outp(0xFFFD, reg);
    z80_outp(0xBFFD, v);
}
#else
extern volatile uint8_t ticks;
void ay_write(uint8_t reg, uint8_t v);
#endif

/* The original's data, copied to main memory: the interrupt needs no page. */
#define EFFECTS 984
#define TUNES 728
#define TITLE 476                       /* the notes and rates, then the tune */
#ifdef __SDCC                           /* in the screen of the ULA, see rules.h */
#define effect_data ((uint8_t *)0x4900)
#define tune_data ((uint8_t *)0x4D00)   /* 0x6A00 in the original */
#define title_data ((uint8_t *)0x5000)  /* 0xCC62 in the front end */
#else
static uint8_t effect_data[EFFECTS];
static uint8_t tune_data[TUNES];
static uint8_t title_data[TITLE];
#endif

typedef struct {
    uint8_t *at;                        /* 0: free */
    uint8_t what, age;
} channel_t;
static channel_t channel[3];

typedef struct {
    uint8_t *at, *mark;
    uint16_t period, volume;            /* volume: the title has 8 bits below */
    uint8_t length, more;               /* frames or steps, and 255 of them each */
    uint8_t again, marked;
    uint8_t shape, hold;                /* title: attack and decay, sustain and release */
    uint8_t step;                       /* in the shape; title: the parts to come */
    uint8_t drum, slide, beat;
} voice_t;
static voice_t voice[3];

static uint8_t tune, speed, wait;
static uint8_t louder;
static uint16_t drum_period;
static uint8_t drum_wait, drum_every, drum_fall, cut;

#define ATTACK 4
#define DECAY 2
#define SUSTAIN 1
#define SILENT 8

static uint16_t word(uint8_t *p)
{
    return p[0] | (uint16_t)p[1] << 8;
}

static void quiet(void)
{
    ay_write(7, 0x38);
    ay_write(8, 0);
    ay_write(9, 0);
    ay_write(10, 0);
}

void sound_stop(void)
{
    memset(channel, 0, sizeof channel);
    tune = TUNE_NONE;
    quiet();
}

/* An effect goes to the channel that had it last. Else it takes a free channel,
 * or the one that has run longest. With the tune of a treasure room it takes the first. */
void sound(uint8_t n)
{
    uint8_t i, to = 3;
    channel_t *c = channel;

    if (tune == TUNE_LEVEL || tune == TUNE_TITLE)
        return;
    if (tune == TUNE_ROOM)
        to = 0;
    for (i = 0; to == 3 && i < 3; ++i)
        if (c[i].what == n)
            to = i;
    for (i = 0; to == 3 && i < 3; ++i)
        if (!c[i].at)
            to = i;
    if (to == 3) {
        to = 0;
        for (i = 1; i < 3; ++i)
            if (c[i].age >= c[to].age)
                to = i;
    }
    c += to;
    if (!n)
        n = ticks & 1;
    c->at = 0;                          /* the interrupt can come here */
    c->what = n;
    c->age = 0;
    c->at = effect_data + word(effect_data + (n << 1));
}

static void effects_frame(void)
{
    uint8_t i, a, mixer = 0x38;
    uint16_t period;
    channel_t *c = channel;

    for (i = 0; i < 3; ++i, ++c) {
        if (!c->at)
            continue;
        a = *c->at;
        if (!a) {
            c->at = 0;
            ay_write(8 + i, 0);
            continue;
        }
        ay_write(8 + i, a >> 4);
        a = (a & 15) << 1;
        if (a)
            mixer &= ~(8 << i);
        ay_write(6, a);
        a = c->at[1] + 1;               /* no tone is a period of 0 */
        period = (uint16_t)a << 2;
        ay_write(i << 1, (uint8_t)period);
        ay_write((i << 1) + 1, period >> 8);
        c->at += 2;
        ++c->age;
    }
    ay_write(7, mixer);
}

static void voice_start(uint8_t n, uint8_t *at)
{
    memset(&voice[n], 0, sizeof(voice_t));
    voice[n].at = at;
    voice[n].length = 1;
}

void tune_play(uint8_t n)
{
    uint8_t *t = title_data + 256;

    sound_stop();
    louder = 0;
    if (n == TUNE_LEVEL) {
        voice_start(0, tune_data + 0x282);
        voice_start(1, tune_data + 0x2A0);
        voice_start(2, tune_data + 0x2BC);
        speed = 7;
    } else if (n == TUNE_ROOM) {
        voice_start(0, tune_data + 0x10E);
        voice_start(1, tune_data + 0x118);
        voice_start(2, tune_data + 0x146);
        speed = 8;
    } else {
        voice_start(0, t + 4);
        voice_start(1, t + 4 + word(t));
        voice_start(2, t + 6 + word(t + 2));
    }
    wait = speed;
    drum_period = 0;
    drum_wait = drum_every = drum_fall = cut = 0;
    tune = n;
}

uint8_t tune_playing(void)
{
    return tune;
}

/* The commands that both kinds of tune have. Returns 1 when it was one. */
static uint8_t command(voice_t *v, uint8_t a, uint8_t c)
{
    if (a == 0x11) {
        v->mark = v->at;
        v->marked = 1;
    } else if (a == 0x10) {
        if (v->marked) {
            v->marked = 0;
            v->again = c;
        }
        if (--v->again)
            v->at = v->mark;
    } else if (a == 0x1E) {
        tune = TUNE_NONE;
        voice[0].volume = voice[1].volume = voice[2].volume = 0;
    } else
        return 0;
    return 1;
}

static uint8_t due(voice_t *v)
{
    if (--v->length)
        return 0;
    if (v->more) {
        --v->more;
        v->length = 255;
        return 0;
    }
    return 1;
}

static void voice_step(voice_t *v)
{
    uint8_t a, c;

    if (!due(v))
        return;
    for (;;) {
        a = *v->at++;
        c = *v->at++;
        if (a & 0x80) {
            v->period = word(tune_data + 0x4E + (uint8_t)(a << 1));
            v->step = 1;
            v->length = c;
            return;
        }
        if (a == 0 || a == 0x19) {
            v->volume = 0;
            v->step = 0;
            v->length = c;
            if (a) {
                v->more = c - 1;
                v->length = 255;
            }
            return;
        }
        if (command(v, a, c)) {
            if (tune == TUNE_NONE)
                return;
        } else if (a == 0x02) {
            v->shape = c >> 4;
            v->step = 1;
        } else if (a == 0x1D) {
            if (speed != 5)
                --speed;
            wait = speed;
        } else if (a == 0x1B)
            louder += c;
    }
}

static void voice_shape(voice_t *v)
{
    uint8_t c;

    if (!v->step)
        return;
    c = louder + tune_data[word(tune_data + (v->shape << 1)) - 0x6A00 + v->step];
    if (c & 0x10) {
        v->step = 0;
        c = 0;
    } else
        ++v->step;
    v->volume = c & 15;
}

static void title_step(voice_t *v)
{
    uint8_t a, c;
    uint16_t p;

    if (!due(v))
        return;
    for (;;) {
        a = *v->at++;
        c = *v->at++;
        if (a & 0x80) {
            p = word(title_data + 0x40 + (uint8_t)(a << 1));
            if (c == 0xFF) {
                drum_period = p;
                continue;
            }
            v->period = p;
            v->step = ATTACK | DECAY | SUSTAIN;
            v->length = c;
            v->volume = 0;
            return;
        }
        if (a == 0 || a == 0x19) {
            v->volume &= 0xFF;
            v->step = SILENT;
            v->length = c;
            if (a) {
                v->more = c;
                v->length = 255;
            }
            return;
        }
        if (command(v, a, c)) {
            if (tune == TUNE_NONE)
                return;
            continue;
        }
        switch (a) {
        case 0x02: v->shape = c; break;
        case 0x0A: v->hold = c; break;
        case 0x05: cut = c - 0x64; break;
        case 0x06: drum_wait = drum_every = c; break;
        case 0x08: v->drum = c; break;
        case 0x0D: drum_fall = c; break;
        case 0x0F: v->slide = c; break;
        }
    }
}

/* The rates of the title tune are 16 bits, and the original subtracts the
 * volume from the rate, not the other way: so each part is over at once. */
static void title_shape(voice_t *v)
{
    uint16_t n;

    if (v->step & SILENT)
        return;
    if (cut && cut == v->length) {
        v->step = 0;
        goto release;
    }
    if (v->drum && !--drum_wait) {
        v->beat = 1;
        drum_wait = drum_every;
    }
    if (v->slide)
        drum_period += drum_fall;
    if (v->step & ATTACK) {
        n = v->volume + word(title_data + (v->shape >> 4 << 1));
        if (n >= 0x1000) {
            v->volume = n;
            return;
        }
        v->volume = 0x0F00;
        v->step &= ~ATTACK;
    }
    if (v->step & DECAY) {
        n = word(title_data + 0x20 + ((v->shape & 15) << 1)) - v->volume;
        if ((v->hold >> 4) >= (n >> 8)) {
            v->volume = n;
            return;
        }
        v->volume = (uint16_t)(v->hold >> 4) << 8;
        v->step &= ~DECAY;
    }
    if (v->step & SUSTAIN)
        return;
release:
    n = word(title_data + 0x20 + ((v->hold & 15) << 1));
    if (n < v->volume) {
        n = 0;
        v->step |= SILENT;
    } else
        n -= v->volume;
    v->volume = n;
}

static void tune_frame(void)
{
    uint8_t i;
    uint16_t p;
    voice_t *v;

    if (tune == TUNE_TITLE) {
        for (i = 0; i < 3 && tune; ++i)
            title_step(&voice[i]);
        for (i = 0; i < 3; ++i)
            title_shape(&voice[i]);
    } else if (--wait) {
        for (i = 0; i < 3; ++i)
            voice_shape(&voice[i]);
    } else {
        wait = speed;
        for (i = 0; i < 3 && tune; ++i)
            voice_step(&voice[i]);
    }
    for (i = 0, v = voice; i < 3; ++i, ++v) {
        p = v->period;
        if (v->beat) {
            v->beat = 0;
            p = drum_period;
        }
        ay_write(i << 1, (uint8_t)p);
        ay_write((i << 1) + 1, p >> 8);
        ay_write(8 + i, tune == TUNE_TITLE ? v->volume >> 8 : v->volume);
    }
}

void sound_frame(void)
{
    uint8_t was = tune;

    if (was) {
        tune_frame();
        if (was != TUNE_ROOM && tune)
            return;
    }
    if (was != TUNE_TITLE)
        effects_frame();
}

#ifdef __SDCC
static void copy(uint8_t *to, uint8_t page, uint16_t from, uint16_t n)
{
    for (; n; --n)
        *to++ = sp_peek(from++, page);
}

void sound_load(void)
{
    copy(effect_data, DATA_GAME, DAT_SOUND_EFFECTS - 1, EFFECTS);
    effect_data[0] = sp_peek(0x87B4 - ORIG_FIRST, DATA_GAME);   /* docs/map.md */
    copy(tune_data, DATA_GAME, DAT_SOUND_TUNES, TUNES);
    copy(title_data, DATA_FRONT, DAT_FRONT_NOTES, TITLE);
}
#endif
