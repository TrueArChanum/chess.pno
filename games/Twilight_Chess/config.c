
// config.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "config.h"

RuntimeConfig g_cfg =
{
    .window_width  = MODE_X_WINDOW_WIDTH,
    .window_height = MODE_X_WINDOW_HEIGHT,
    .scale         = 1,
    .tile_size     = 24,
    .sound_volume_steps = 1,
    .music_volume_steps = 1,
    .fullscreen = true,   // main game default          NOTE: not needed
    .use_depth  = false   // main game is 2D by default NOTE: not needed
};

static int clamp_int(int value, int min, int max)
{
    if (value < min)
        return min;

    if (value > max)
        return max;

    return value;
}

void config_validate(void)
{
    g_cfg.scale = clamp_int(g_cfg.scale, 1, 10);
    g_cfg.sound_volume_steps = clamp_int(g_cfg.sound_volume_steps, 0, 4);
    g_cfg.music_volume_steps = clamp_int(g_cfg.music_volume_steps, 0, 4);

    if (g_cfg.window_width <= 0)    g_cfg.window_width = MODE_X_WINDOW_WIDTH;
    if (g_cfg.window_height <= 0)   g_cfg.window_height = MODE_X_WINDOW_HEIGHT;
    if (g_cfg.tile_size <= 0)       g_cfg.tile_size = 24;
}
