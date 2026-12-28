/* The rules, as main memory calls them. */

#include "../game.h"

void *rules_start_far(void)
{
    uint8_t n;

    player[0].shot.flags = hero[0] << 3;
    player[1].shot.flags = hero[1] << 3;
    for (n = 0; n < 2; ++n)
        player[n].stats = orig_get(0xBED7 + (hero[n] << 1));
    rules_start();
    return 0;
}

void *rules_new_game_far(void)
{
    rules_new_game();
    return 0;
}

void *level_begin_far(void)
{
    level_begin();
    return 0;
}

void *rules_pass_far(void)
{
    chance_stir(ticks);
    rules_pass();
    rules_frames(4);
    return 0;
}

void *panel_news_far(void)
{
    panel_news();
    return 0;
}

void *rules_joins_far(void)
{
    rules_joins(0);
    rules_joins(1);
    return 0;
}
