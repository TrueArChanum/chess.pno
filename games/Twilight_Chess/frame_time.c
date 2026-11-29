
// frame_time.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "frame_time.h"
#include "chess_platform.h"

FrameTime g_frame_time = {0};

void frame_time_begin(void)
{
    uint32_t now = chess_platform_ticks();
    g_frame_time.ticks = (uint32_t)(((uint64_t)now * 1000ull) / 60ull);
}
