
// frame_time.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#pragma once

#include <stdint.h>

typedef struct
{
    uint32_t ticks;
    float delta_s;

} FrameTime;

extern FrameTime g_frame_time;

void frame_time_begin(void);
