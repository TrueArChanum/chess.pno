
// chess_renderer.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;

} RendererColor;

typedef enum
{
    RENDERER_FLIP_NONE       = 0,
    RENDERER_FLIP_HORIZONTAL = 1 << 0,
    RENDERER_FLIP_VERTICAL   = 1 << 1

} RendererFlip;

typedef enum
{
    RENDERER_LAYER_BACKGROUND = 0,
    RENDERER_LAYER_BOARD,
    RENDERER_LAYER_HIGHLIGHT,
    RENDERER_LAYER_EFFECT,
    RENDERER_LAYER_SPRITE,
    RENDERER_LAYER_DIALOG,
    RENDERER_LAYER_CURSOR,
    RENDERER_LAYER_TEXT,

    RENDERER_LAYER_COUNT

} RendererLayer;

typedef int RendererTileId;
typedef int RendererSpriteId;

enum {
    RENDERER_TILE_NONE   = -1,
    RENDERER_SPRITE_NONE = -1
};

typedef struct
{
    int width;
    int height;

} RendererSize;

bool chess_renderer_init(int width, int height);
void renderer_shutdown(void);

void renderer_begin_frame(void);
void renderer_end_frame(void);

void renderer_clear(RendererColor color);

RendererSize renderer_get_size(void);
int renderer_get_width(void);
int renderer_get_height(void);

void chess_renderer_draw_rect(RendererLayer layer,
                        int x,
                        int y,
                        int width,
                        int height,
                        RendererColor color);

void renderer_draw_tile(RendererLayer layer,
                        RendererTileId tile,
                        int x,
                        int y,
                        RendererColor color);

void renderer_draw_sprite(RendererLayer layer,
                          RendererSpriteId sprite,
                          int frame,
                          int x,
                          int y,
                          RendererFlip flip,
                          RendererColor color);

void chess_renderer_draw_text(RendererLayer layer,
                        const char* text,
                        int x,
                        int y,
                        RendererColor color);

void renderer_draw_text_box(RendererLayer layer,
                            int x,
                            int y,
                            int width,
                            int height,
                            RendererColor background,
                            RendererColor border);

void renderer_draw_cursor(int x, int y);

void renderer_draw_dialog_frame(
    int x,
    int y,
    int width,
    int height);

void renderer_draw_chessboard(int x, int y, int tile_size,
                              RendererColor light,
                              RendererColor dark);
