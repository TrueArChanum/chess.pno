
// chess_renderer_config.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

//#include "framebuffer.h"

#ifndef CHESS_RENDERER_CONFIG_H
#define CHESS_RENDERER_CONFIG_H

#define CHESS_SCREEN_WIDTH       320 //FB_WIDTH
#define CHESS_SCREEN_HEIGHT      240 //FB_HEIGHT

//#define CHESS_TILE_SIZE          24

#define CHESS_ATLAS_WIDTH        216
#define CHESS_ATLAS_HEIGHT       216
#define CHESS_ATLAS_GRID         9
#define CHESS_ATLAS_CELL_SIZE    24

#define CHESS_SPRITE_FRAMES      6

#define CHESS_ATLAS_TRANSPARENT  0

// 86..96   Starfield;  and 208..231    ArChanum
#define CHESS_PALETTE_BASE       97
#define CHESS_PALETTE_COUNT      111u

#define CHESS_PALETTE_8BIT_RGB   1

//#define SCALE                    1

enum {
    CHESS_TILE_SIZE   = 24,
    CHESS_BOARD_SIZE  = 8,
    CHESS_BOARD_WIDTH = CHESS_BOARD_SIZE * CHESS_TILE_SIZE,
    CHESS_BOARD_HEIGHT = CHESS_BOARD_SIZE * CHESS_TILE_SIZE
};

#endif

