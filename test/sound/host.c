/* The sound player on this computer, for test/sound/sounds.py. */
#include "../../src/sound.c"

uint8_t regs[16];
volatile uint8_t ticks;
void ay_write(uint8_t reg, uint8_t v) { regs[reg & 15] = v; }
void data_set(const uint8_t *e, const uint8_t *t, const uint8_t *f)
{
    memcpy(effect_data, e, EFFECTS);
    memcpy(tune_data, t, TUNES);
    memcpy(title_data, f, TITLE);
    memset(channel, 0, sizeof channel);
    tune = 0;
}
