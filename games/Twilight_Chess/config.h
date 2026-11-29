
// config.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

/*
 *
TODO: make this "global?"
 *
 *
TODO
This:

#define WINDOW_WIDTH  (g_cfg.window_width)
#define WINDOW_HEIGHT (g_cfg.window_height)
#define SCALE         (g_cfg.scale)

is still PC-oriented.

Especially:

WINDOW_WIDTH
WINDOW_HEIGHT
SCALE
fullscreen

Those should eventually be divided.

The game really wants:

renderer_get_width()
renderer_get_height()

and perhaps:

GAME_LOGICAL_WIDTH
GAME_LOGICAL_HEIGHT

The PC platform can have:

logical resolution = 320×224
window = 960×672
scale = 3

while Genesis simply has:

    logical resolution = 320×224

    This is important because 320×224 is a real Genesis-oriented logical resolution, not merely a convenient PC window size.
    H40 mode provides 320-pixel-wide output and the documented 320×224 mode is directly relevant to your target.

    final architecture:
                          GAME
                           │
                           │
              ┌────────────┴────────────┐
              │                         │
              ▼                         ▼
        renderer.h                renderer_assets.h
              │                         │
              │                         │
              └────────────┬────────────┘
                           │
                 platform-independent
                           │
              ┌────────────┴────────────┐
              │                         │
              ▼                         ▼
       renderer_sdl_gl.c        renderer_genesis.cpp
              │                         │
       ┌──────┼───────┐                 │
       │      │       │                 │
      SDL    GL     GLEW           ClownMDSDK
       │      │       │                 │
       └──────┴───────┘                 │
              │                         │
       PC texture atlas              VDP
       GL batches                    VRAM
       shaders                       CRAM
       SDL_ttf                       planes
       FBO                           sprites
                                     DMA

    */


#pragma once

#include <stdbool.h>
#include <stdint.h>

// Compile-time game constants
enum {  SUBTILE_SIZE = 8,   }; // 🎯 Subtile & rendering parameters

#ifndef MAX
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#endif

// Runtime configuration
#define WINDOW_WIDTH    (g_cfg.window_width)
#define WINDOW_HEIGHT   (g_cfg.window_height)
#define SCALE           (g_cfg.scale)
#define TILE_SIZE       (g_cfg.tile_size)

#define MODE_X_WINDOW_WIDTH  320
#define MODE_X_WINDOW_HEIGHT 240


typedef struct RuntimeConfig
{
    int window_width;
    int window_height;
    int scale;
    int tile_size;
    bool fullscreen;

    int sound_volume_steps;   // 0–4
    int music_volume_steps;   // 0–4

    // NOTE: renderer mode switch
    bool use_depth;   // false = 2D, true = 2.5D

} RuntimeConfig;

extern RuntimeConfig g_cfg;              // 🖥️

// Clamp/validate configuration values.
void config_validate(void);
