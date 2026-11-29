
// renderer_penetrizzel.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_renderer.h"

#include "config.h"
#include "renderer_assets.h"
#include "chess_renderer_config.h"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "chess_platform.h"
#include "font.h"

#include "Atlas_Chess.h"
#include "Atlas_Chess_palette.h"


#define CHESS_BOARD_PIXELS (8 * TILE_SIZE)

static uint8_t g_chessboard_cache[CHESS_BOARD_WIDTH * CHESS_BOARD_HEIGHT];
static ChessSurface g_chessboard_surface;
static bool g_chessboard_cache_valid = false;

static bool g_renderer_initialized = false;

static const RendererColor g_dialog_colors[4] =
{
    { 48,  32,  24, 255 },
    { 91,  62,  35, 255 },
    {145, 106,  55, 255 },
    {112, 108,  91, 255 }
};

static uint8_t g_dialog_palette[4];

static uint8_t g_dialog_frame[24 * 24];


static uint8_t color_to_palette(RendererColor color)
{
    uint32_t best_distance = 0xFFFFFFFFu;
    uint32_t best_index = 0u;
    uint32_t i;

    for (i = 0; i < CHESS_PALETTE_COUNT; ++i)
    {
        const uint8_t *rgb = &Atlas_Chess_palette_rgb[i * 3u];

        int32_t dr = (int32_t)rgb[0] - (int32_t)color.r;
        int32_t dg = (int32_t)rgb[1] - (int32_t)color.g;
        int32_t db = (int32_t)rgb[2] - (int32_t)color.b;

        uint32_t distance =
        (uint32_t)(dr * dr) +
        (uint32_t)(dg * dg) +
        (uint32_t)(db * db);

        if (distance < best_distance)
        {
            best_distance = distance;
            best_index = i;
        }
    }

    return (uint8_t)(CHESS_PALETTE_BASE + best_index);
}

static void dialog_frame_init(void)
{
    int x;
    int y;

    for (y = 0; y < 24; ++y)
    {
        for (x = 0; x < 24; ++x)
        {
            int dx;
            int dy;
            int d;
            int color_index;

            dx = x < 23 - x ? x : 23 - x;
            dy = y < 23 - y ? y : 23 - y;

            d = dx < dy ? dx : dy;

            // 0 means transparent.
            if (d >= 4)
            {
                g_dialog_frame[y * 24 + x] = 0;
                continue;
            }

            // Cut the four rounded corners.
            if ((x == 0 && y == 0) ||
                (x == 1 && y == 0) ||
                (x == 0 && y == 1) ||
                (x == 23 && y == 0) ||
                (x == 22 && y == 0) ||
                (x == 23 && y == 1) ||
                (x == 0 && y == 23) ||
                (x == 1 && y == 23) ||
                (x == 0 && y == 22) ||
                (x == 23 && y == 23) ||
                (x == 22 && y == 23) ||
                (x == 23 && y == 22))
            {
                g_dialog_frame[y * 24 + x] = 0;
                continue;
            }

            color_index = d;

            // Highlighted corner pixels.
            if ((x == 3 && y == 3) ||
                (x == 20 && y == 3) ||
                (x == 3 && y == 20) ||
                (x == 20 && y == 20))
            {
                color_index = 3;
            }

            g_dialog_frame[y * 24 + x] =
            g_dialog_palette[color_index];
        }
    }
}

static void dialog_palette_init(void)
{
    for (int i = 0; i < 4; ++i)
        g_dialog_palette[i] =
        color_to_palette(g_dialog_colors[i]);
}

static const uint16_t g_tile_cells[RENDERER_TILE_COUNT] =
{
    72,
    73,

    0xFFFF,
    0xFFFF,
    0xFFFF,
    0xFFFF,
    0xFFFF,
    0xFFFF,
    0xFFFF,
    0xFFFF,
    0xFFFF,

    74,
    74,
    74,
    74,
    74
};

static const uint16_t g_sprite_cells[RENDERER_SPRITE_COUNT] =
{
    24,
    30,
    18,
    18,
    12,
    12,
    6,
    6,
    0,

    60,
    66,
    54,
    54,
    48,
    48,
    42,
    42,
    36,

    74,
    80
};

static uint8_t rgb_to_vga(uint8_t value)
{
    return (uint8_t)(((uint32_t)value * 63u + 127u) / 255u);
}

static void chess_palette_load(void)
{
    uint32_t i;

    for (i = 0; i < CHESS_PALETTE_COUNT; ++i)
    {
        const uint8_t *rgb =
            &Atlas_Chess_palette_rgb[i * 3u];

        chess_platform_palette_set(
            (uint8_t)(CHESS_PALETTE_BASE + i),
            rgb_to_vga(rgb[0]),
            rgb_to_vga(rgb[1]),
            rgb_to_vga(rgb[2]));
    }
}

static void draw_atlas_cell(uint16_t cell, int x, int y, RendererFlip flip)
{
    uint32_t cell_x;
    uint32_t cell_y;
    uint32_t src_x;
    uint32_t src_y;
    uint32_t row;
    uint32_t col;

    if (cell >= 81u)    return;

    cell_x = cell % CHESS_ATLAS_GRID;
    cell_y = cell / CHESS_ATLAS_GRID;

    src_x = cell_x * CHESS_ATLAS_CELL_SIZE;
    src_y = cell_y * CHESS_ATLAS_CELL_SIZE;

    for (row = 0; row < CHESS_ATLAS_CELL_SIZE; ++row)
    {
        uint8_t mapped_row[CHESS_ATLAS_CELL_SIZE];
        uint32_t source_y = (flip & RENDERER_FLIP_VERTICAL) ? CHESS_ATLAS_CELL_SIZE - 1u - row : row;

        for (col = 0; col < CHESS_ATLAS_CELL_SIZE; ++col)
        {
            uint32_t source_x = (flip & RENDERER_FLIP_HORIZONTAL) ? CHESS_ATLAS_CELL_SIZE - 1u - col : col;
            uint8_t pixel = Atlas_Chess_216x216[(src_y + source_y) * CHESS_ATLAS_WIDTH + (src_x + source_x)];
            mapped_row[col] = pixel == CHESS_ATLAS_TRANSPARENT ? CHESS_ATLAS_TRANSPARENT : (uint8_t)(CHESS_PALETTE_BASE + pixel - 1u);
        }
        chess_surface_blit_key(mapped_row, &g_backbuffer, x, y + (int)row, CHESS_ATLAS_CELL_SIZE, CHESS_ATLAS_TRANSPARENT);
    }
}

static uint16_t sprite_cell(RendererSpriteId sprite, int frame)
{
    uint16_t base;

    if (sprite < 0 || sprite >= RENDERER_SPRITE_COUNT)
        return 0xFFFF;

    if (frame < 0)
        frame = 0;

    if (frame >= CHESS_SPRITE_FRAMES)
        frame = CHESS_SPRITE_FRAMES - 1;

    base = g_sprite_cells[sprite];

    if (base == 0xFFFF)
        return 0xFFFF;

    return (uint16_t)(base + (uint16_t)frame);
}

bool chess_renderer_init(int width, int height)
{
    if (width != CHESS_SCREEN_WIDTH)    return false;
    if (height != CHESS_SCREEN_HEIGHT)  return false;

    chess_palette_load();
    dialog_palette_init();
    dialog_frame_init();

    chess_surface_init(
        &g_chessboard_surface,
        g_chessboard_cache,
        CHESS_BOARD_PIXELS,
        CHESS_BOARD_PIXELS,
        CHESS_BOARD_PIXELS
    );
    g_chessboard_cache_valid = false;


    g_renderer_initialized = true;

    return true;
}

void renderer_shutdown(void)
{
    g_renderer_initialized = false;
}

void renderer_begin_frame(void)
{
    if (!g_renderer_initialized)    return;

    chess_surface_clear(&g_backbuffer, (uint8_t)CHESS_PALETTE_BASE);
}

void renderer_end_frame(void)
{
    // 💩
}

void renderer_clear(RendererColor color)
{
    uint8_t palette_index;

    if (!g_renderer_initialized)    return;

    palette_index = color_to_palette(color);

    chess_surface_clear(&g_backbuffer, palette_index);
}

RendererSize renderer_get_size(void)
{
    RendererSize size;

    size.width = CHESS_SCREEN_WIDTH;
    size.height = CHESS_SCREEN_HEIGHT;

    return size;
}

int renderer_get_width(void)
{
    return CHESS_SCREEN_WIDTH;
}

int renderer_get_height(void)
{
    return CHESS_SCREEN_HEIGHT;
}

void chess_renderer_draw_rect(
    RendererLayer layer,
    int x,
    int y,
    int width,
    int height,
    RendererColor color)
{
    uint8_t palette_index;

    (void)layer;

    if (width <= 0 || height <= 0)
        return;

    palette_index = color_to_palette(color);

    chess_surface_clear_rect(
        &g_backbuffer,
        x,
        y,
        (uint32_t)width,
        (uint32_t)height,
        palette_index);
}

void renderer_draw_tile(
    RendererLayer layer,
    RendererTileId tile,
    int x,
    int y,
    RendererColor color)
{
    uint16_t cell;

    (void)layer;
    (void)color;

    if (tile < 0 || tile >= RENDERER_TILE_COUNT)
        return;

    cell = g_tile_cells[tile];

    if (cell == 0xFFFF)
        return;

    draw_atlas_cell(
        cell,
        x,
        y,
        RENDERER_FLIP_NONE);
}

void renderer_draw_sprite(
    RendererLayer layer,
    RendererSpriteId sprite,
    int frame,
    int x,
    int y,
    RendererFlip flip,
    RendererColor color)
{
    uint16_t cell;

    (void)layer;
    (void)color;

    cell = sprite_cell(sprite, frame);

    if (cell == 0xFFFF)
        return;

    draw_atlas_cell(
        cell,
        x,
        y,
        flip);
}

void chess_renderer_draw_text(
    RendererLayer layer,
    const char *text,
    int x,
    int y,
    RendererColor color)
{
    uint8_t palette_index;

    (void)layer;

    if (text == NULL)
        return;

    palette_index = color_to_palette(color);

    while (*text != '\0')
    {
        char c = *text++;

        if ((unsigned char)c >= FONT_FIRST_CHAR && (unsigned char)c <= FONT_LAST_CHAR)
        {
            const uint8_t *glyph = &font_table[((unsigned char)c - FONT_FIRST_CHAR) * FONT_GLYPH_SIZE];

            uint32_t row;

            for (row = 0; row < FONT_GLYPH_SIZE; ++row)
            {
                uint8_t bits = glyph[row];
                uint32_t col;

                for (col = 0; col < FONT_GLYPH_SIZE; ++col)
                {
                    if (bits & 0x80u)
                    {
                        chess_surface_putpixel(
                            &g_backbuffer,
                            (x + (int)col),
                            (y + (int)row),
                            palette_index);
                    }

                    bits <<= 1;
                }
            }
        }

        x += 8;
    }
}

void renderer_draw_text_box(
    RendererLayer layer,
    int x,
    int y,
    int width,
    int height,
    RendererColor background,
    RendererColor border)
{
    uint8_t background_index;
    uint8_t border_index;

    (void)layer;

    background_index = color_to_palette(background);
    border_index = color_to_palette(border);

    chess_surface_clear_rect(
        &g_backbuffer,
        x,
        y,
        (uint32_t)width,
        (uint32_t)height,
        background_index);

    chess_surface_clear_rect(
        &g_backbuffer,
        x,
        y,
        (uint32_t)width,
        1u,
        border_index);

    chess_surface_clear_rect(
        &g_backbuffer,
        x,
        (y + height - 1),
        (uint32_t)width,
        1u,
        border_index);

    chess_surface_clear_rect(
        &g_backbuffer,
        x,
        y,
        1u,
        (uint32_t)height,
        border_index);

    chess_surface_clear_rect(
        &g_backbuffer,
        (x + width - 1),
        y,
        1u,
        (uint32_t)height,
        border_index);
}

void renderer_draw_cursor(int x, int y)
{
    draw_atlas_cell(
        80,
        x,
        y,
        RENDERER_FLIP_NONE);
}

static void draw_dialog_part(
    int src_x,
    int src_y,
    int src_w,
    int src_h,
    int dst_x,
    int dst_y,
    int dst_w,
    int dst_h)
{
    int y;
    int x;

    if (src_w <= 0 || src_h <= 0)
        return;

    if (dst_w <= 0 || dst_h <= 0)
        return;

    for (y = 0; y < dst_h; ++y)
    {
        int source_y = src_y + ((y * src_h) / dst_h);

        for (x = 0; x < dst_w; ++x)
        {
            int source_x = src_x + ((x * src_w) / dst_w);

            uint8_t palette_index = g_dialog_frame[source_y * 24 + source_x];

            if (palette_index == 0)
                continue;

            if (dst_x + x < 0 ||
                dst_y + y < 0 ||
                dst_x + x >= CHESS_SCREEN_WIDTH ||
                dst_y + y >= CHESS_SCREEN_HEIGHT)
            {
                continue;
            }

            chess_surface_putpixel(
                &g_backbuffer,
                (dst_x + x),
                (dst_y + y),
                palette_index);
        }
    }
}

void renderer_draw_dialog_frame(
    int x,
    int y,
    int width,
    int height)
{
    const int border = 4;
    const int inner_width = width - border * 2;
    const int inner_height = height - border * 2;

    if (width < border * 2 || height < border * 2)
    {
        return;
    }

    draw_dialog_part(
        0, 0, border, border,
        x, y,
        border, border);

    draw_dialog_part(
        border, 0,
        24 - border * 2, border,
        x + border, y,
        inner_width, border);

    draw_dialog_part(
        24 - border, 0,
        border, border,
        x + width - border, y,
        border, border);

    draw_dialog_part(
        0, border,
        border, 24 - border * 2,
        x, y + border,
        border, inner_height);

    draw_dialog_part(
        24 - border, border,
        border, 24 - border * 2,
        x + width - border,
        y + border,
        border, inner_height);

    draw_dialog_part(
        0, 24 - border,
        border, border,
        x, y + height - border,
        border, border);

    draw_dialog_part(
        border, 24 - border,
        24 - border * 2, border,
        x + border,
        y + height - border,
        inner_width, border);

    draw_dialog_part(
        24 - border, 24 - border,
        border, border,
        x + width - border,
        y + height - border,
        border, border);
}

//BEGIN Board Cache
static void draw_atlas_cell_to_surface(
    ChessSurface* dst,
    uint16_t cell,
    int x,
    int y,
    RendererFlip flip)
{
    uint32_t cell_x;
    uint32_t cell_y;
    uint32_t src_x;
    uint32_t src_y;
    uint32_t row;
    uint32_t col;

    if (!dst)           return;
    if (cell >= 81u)    return;

    cell_x = cell % CHESS_ATLAS_GRID;
    cell_y = cell / CHESS_ATLAS_GRID;

    src_x = cell_x * CHESS_ATLAS_CELL_SIZE;
    src_y = cell_y * CHESS_ATLAS_CELL_SIZE;

    for (row = 0; row < CHESS_ATLAS_CELL_SIZE; ++row)
    {
        uint8_t mapped_row[CHESS_ATLAS_CELL_SIZE];
        uint32_t source_y = (flip & RENDERER_FLIP_VERTICAL) ? CHESS_ATLAS_CELL_SIZE - 1u - row : row;

        for (col = 0; col < CHESS_ATLAS_CELL_SIZE; ++col)
        {
            uint32_t source_x = (flip & RENDERER_FLIP_HORIZONTAL) ? CHESS_ATLAS_CELL_SIZE - 1u - col : col;
            uint8_t pixel = Atlas_Chess_216x216[(src_y + source_y) * CHESS_ATLAS_WIDTH + (src_x + source_x)];

            mapped_row[col] = pixel == CHESS_ATLAS_TRANSPARENT ? CHESS_ATLAS_TRANSPARENT : (uint8_t)(CHESS_PALETTE_BASE + pixel - 1u);
        }
        chess_surface_blit_key(mapped_row, dst, x, y + (int)row, CHESS_ATLAS_CELL_SIZE, CHESS_ATLAS_TRANSPARENT);
    }
}

static void build_chessboard_cache(void)
{
    if (g_chessboard_cache_valid)
        return;

    chess_surface_clear(&g_chessboard_surface, CHESS_PALETTE_BASE);

    for (int y = 0; y < 8; ++y)
    {
        for (int x = 0; x < 8; ++x)
        {
            bool dark = ((x + y) & 1);

            RendererTileId tile = dark ? RENDERER_TILE_BOARD_DARK : RENDERER_TILE_BOARD_LIGHT;

            uint16_t cell = g_tile_cells[tile];

            if (cell == 0xFFFF)
                continue;

            // Draw directly into the cache surface. Need a version of draw_atlas_cell() that accepts a destination Surface.
            draw_atlas_cell_to_surface(
                &g_chessboard_surface,
                cell,
                x * TILE_SIZE,
                y * TILE_SIZE,
                RENDERER_FLIP_NONE
            );
        }
    }

    g_chessboard_cache_valid = true;
}

void renderer_draw_chessboard(int x, int y, int tile_size, RendererColor light, RendererColor dark)
{
    (void)light;
    (void)dark;
    (void)tile_size;

    if (!g_renderer_initialized)
        return;

    build_chessboard_cache();

    chess_surface_blit_opaque(
        &g_chessboard_surface,
        &g_backbuffer,
        0,
        0,
        CHESS_BOARD_WIDTH,
        CHESS_BOARD_HEIGHT,
        x,
        y
    );
}
//END Board Cache

