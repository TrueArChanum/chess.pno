
// chess_platform.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#ifndef CHESS_PLATFORM_H
#define CHESS_PLATFORM_H

#include <stdbool.h>
#include <stdint.h>

#include "PNO_ABI.h"


typedef struct
{
    uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;

} ChessSurface;

extern ChessSurface g_backbuffer;


void chess_surface_init(ChessSurface *surface, uint8_t *pixels, uint32_t width, uint32_t height, uint32_t pitch);
void chess_surface_clear(ChessSurface *surface, uint8_t color);
void chess_surface_clear_rect(ChessSurface *surface, int32_t x, int32_t y, uint32_t width, uint32_t height, uint8_t color);
void chess_surface_putpixel(ChessSurface *surface, int32_t x, int32_t y, uint8_t color);
uint8_t chess_surface_getpixel(const ChessSurface *surface, int32_t x, int32_t y);
void chess_surface_blit_opaque(const ChessSurface *src, ChessSurface *dst, uint32_t src_x, uint32_t src_y, uint32_t width, uint32_t height, int32_t dst_x, int32_t dst_y);
void chess_surface_blit_key(const uint8_t *src, ChessSurface *dst, int32_t dst_x, int32_t dst_y, uint32_t width, uint8_t transparent);

enum
{
    CHESS_POINTER_LEFT = 1u,
    CHESS_POINTER_RIGHT = 2u,
    CHESS_POINTER_MIDDLE = 3u
};

typedef struct
{
    bool keys[PNO_KEY_COUNT];
    bool key_pressed[PNO_KEY_COUNT];
    bool key_released[PNO_KEY_COUNT];
    int32_t mouse_x;
    int32_t mouse_y;
    bool mouse_buttons[4];
    bool mouse_pressed[4];
    bool mouse_released[4];
    bool quit_requested;

} ChessPlatformInput;

bool chess_platform_init(const KernelServices *services);
void chess_platform_shutdown(void);
void chess_platform_begin_frame(uint32_t delta_ticks);
void chess_platform_end_frame(void);
uint32_t chess_platform_ticks(void);
void chess_platform_handle_event(const PNO_Event *event);
const ChessPlatformInput *chess_platform_input(void);
bool chess_platform_key_down(uint32_t key);
bool chess_platform_key_pressed(uint32_t key);
bool chess_platform_key_released(uint32_t key);
bool chess_platform_mouse_down(uint32_t button);
bool chess_platform_mouse_pressed(uint32_t button);
bool chess_platform_mouse_released(uint32_t button);
int32_t chess_platform_mouse_x(void);
int32_t chess_platform_mouse_y(void);
bool chess_platform_quit_requested(void);
void chess_platform_clear(uint8_t color);
void chess_platform_palette_set(uint8_t index, uint8_t red, uint8_t green, uint8_t blue);
void chess_platform_audio_enable(bool enabled);
bool chess_platform_audio_enabled(void);
void chess_platform_audio_play_tone(uint32_t frequency, uint32_t duration_ticks);
void chess_platform_audio_stop_tone(void);
bool chess_platform_audio_pcm_start(PNO_AudioPCMFillFn callback, void *user_data);
void chess_platform_audio_pcm_stop(void);

void *chess_platform_alloc(uint32_t size, uint32_t alignment);
void chess_platform_free(void *ptr);

bool chess_platform_audio_asset_play(const char *name, uint32_t flags);
bool chess_platform_audio_asset_stop(const char *name, uint32_t flags);

bool chess_platform_request_exit(void);

#endif
