
// chess_platform.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_platform.h"
#include "libc_compat.h" // IWYU pragma: keep


ChessSurface g_backbuffer;

static struct
{
    const KernelServices *services;
    PNO_Surface pno_surface;
    ChessPlatformInput input;
    uint32_t ticks;
    bool initialized;
    bool audio_enabled;

} g_chess_platform;


bool chess_platform_init(const KernelServices *services)
{
    if (services == NULL || PNO_ABI_ValidateServices(services) != PNO_ABI_OK)                   return false;
    if ((services->capabilities & PNO_CAP_VIDEO) == 0u || services->video_get_surface == NULL)  return false;

    memset(&g_chess_platform, 0, sizeof(g_chess_platform));

    g_chess_platform.services = services;
    g_chess_platform.pno_surface.struct_size = sizeof(g_chess_platform.pno_surface);

    if (services->video_get_surface(services->context, &g_chess_platform.pno_surface) != 0)     goto fail;

    if (g_chess_platform.pno_surface.pixels == NULL || g_chess_platform.pno_surface.width != 320u ||
        g_chess_platform.pno_surface.height != 240u || g_chess_platform.pno_surface.pixel_format != PNO_PIXEL_INDEX8 ||
        g_chess_platform.pno_surface.pitch < g_chess_platform.pno_surface.width)
        goto fail;

    chess_surface_init(&g_backbuffer, g_chess_platform.pno_surface.pixels,
                       g_chess_platform.pno_surface.width, g_chess_platform.pno_surface.height,
                       g_chess_platform.pno_surface.pitch);

    g_chess_platform.audio_enabled = services->audio_get_enabled != NULL && services->audio_get_enabled(services->context) != 0;
    g_chess_platform.initialized = true;

    return true;

    fail:
    memset(&g_chess_platform, 0, sizeof(g_chess_platform));
    return false;
}

void chess_platform_shutdown(void)
{
    if (g_chess_platform.services != NULL)
        chess_platform_audio_pcm_stop();

    memset(&g_chess_platform, 0, sizeof(g_chess_platform));
}

void chess_platform_begin_frame(uint32_t delta_ticks)
{
    if (!g_chess_platform.initialized) return;

    g_chess_platform.ticks += delta_ticks;
}

void chess_platform_end_frame(void)
{
    uint32_t i;

    if (!g_chess_platform.initialized) return;

    for (i = 0u; i < PNO_KEY_COUNT; ++i)
    {
        g_chess_platform.input.key_pressed[i] = false;
        g_chess_platform.input.key_released[i] = false;
    }

    for (i = 0u; i < 4u; ++i)
    {
        g_chess_platform.input.mouse_pressed[i] = false;
        g_chess_platform.input.mouse_released[i] = false;
    }
}

uint32_t chess_platform_ticks(void)
{
    if (g_chess_platform.services != NULL && g_chess_platform.services->get_ticks != NULL)
        return g_chess_platform.services->get_ticks(g_chess_platform.services->context);

    return g_chess_platform.ticks;
}

void chess_platform_handle_event(const PNO_Event *event)
{
    uint32_t code;
    bool down;

    if (!g_chess_platform.initialized || event == NULL) return;

    switch (event->type)
    {
        case PNO_EVENT_KEY_DOWN:
            code = event->code;
            if (code == 0u || code >= PNO_KEY_COUNT) break;
            if (!g_chess_platform.input.keys[code]) g_chess_platform.input.key_pressed[code] = true;
            g_chess_platform.input.keys[code] = true;
            break;
        case PNO_EVENT_KEY_UP:
            code = event->code;
            if (code == 0u || code >= PNO_KEY_COUNT) break;
            if (g_chess_platform.input.keys[code]) g_chess_platform.input.key_released[code] = true;
            g_chess_platform.input.keys[code] = false;
            break;
        case PNO_EVENT_POINTER_MOVE:
            g_chess_platform.input.mouse_x = event->x;
            g_chess_platform.input.mouse_y = event->y;
            break;
        case PNO_EVENT_POINTER_BUTTON:
            code = event->code;
            down = event->value != 0;
            if (code >= 1u && code <= 3u) {
                if (down && !g_chess_platform.input.mouse_buttons[code])
                    g_chess_platform.input.mouse_pressed[code] = true;
                if (!down && g_chess_platform.input.mouse_buttons[code])
                    g_chess_platform.input.mouse_released[code] = true;
                g_chess_platform.input.mouse_buttons[code] = down;
            }
            break;
        case PNO_EVENT_QUIT:
            g_chess_platform.input.quit_requested = true;
            break;
        default:
            break;
    }
}

const ChessPlatformInput *chess_platform_input(void)
{
    return &g_chess_platform.input;
}
bool chess_platform_key_down(uint32_t k)
{
    return g_chess_platform.initialized && k < PNO_KEY_COUNT && g_chess_platform.input.keys[k];
}
bool chess_platform_key_pressed(uint32_t k)
{
    return g_chess_platform.initialized && k < PNO_KEY_COUNT && g_chess_platform.input.key_pressed[k];
}
bool chess_platform_key_released(uint32_t k)
{
    return g_chess_platform.initialized && k < PNO_KEY_COUNT && g_chess_platform.input.key_released[k];
}
bool chess_platform_mouse_down(uint32_t b)
{
    return g_chess_platform.initialized && b < 4u && g_chess_platform.input.mouse_buttons[b];
}
bool chess_platform_mouse_pressed(uint32_t b)
{
    return g_chess_platform.initialized && b < 4u && g_chess_platform.input.mouse_pressed[b];
}
bool chess_platform_mouse_released(uint32_t b)
{
    return g_chess_platform.initialized && b < 4u && g_chess_platform.input.mouse_released[b];
}
int32_t chess_platform_mouse_x(void)
{
    return g_chess_platform.input.mouse_x;
}
int32_t chess_platform_mouse_y(void)
{
    return g_chess_platform.input.mouse_y;
}
bool chess_platform_quit_requested(void)
{
    return g_chess_platform.input.quit_requested;
}

void chess_platform_clear(uint8_t color)
{
    if (g_chess_platform.services != NULL && g_chess_platform.services->video_clear != NULL)
        g_chess_platform.services->video_clear(g_chess_platform.services->context, color);
}
void chess_platform_palette_set(uint8_t i, uint8_t r, uint8_t g, uint8_t b)
{
    if (g_chess_platform.services != NULL && g_chess_platform.services->video_set_palette != NULL)
        g_chess_platform.services->video_set_palette(g_chess_platform.services->context, i, r, g, b);
}
void chess_platform_audio_enable(bool enabled)
{
    if (g_chess_platform.services == NULL) return;

    g_chess_platform.audio_enabled = enabled;

    if (g_chess_platform.services->audio_set_enabled != NULL)
        g_chess_platform.services->audio_set_enabled(g_chess_platform.services->context, enabled);

    if (!enabled) chess_platform_audio_pcm_stop();
}
bool chess_platform_audio_enabled(void)
{
    if (g_chess_platform.services != NULL && g_chess_platform.services->audio_get_enabled != NULL)
        return g_chess_platform.services->audio_get_enabled(g_chess_platform.services->context) != 0;

    return g_chess_platform.audio_enabled;
}
void chess_platform_audio_play_tone(uint32_t f, uint32_t d)
{
    if (!g_chess_platform.initialized || !chess_platform_audio_enabled() || f == 0u || d == 0u) return;

    if (g_chess_platform.services->audio_tone_play != NULL)
        g_chess_platform.services->audio_tone_play(g_chess_platform.services->context, f, d);
}
void chess_platform_audio_stop_tone(void)
{
    if (g_chess_platform.services != NULL && g_chess_platform.services->audio_tone_stop != NULL)
        g_chess_platform.services->audio_tone_stop(g_chess_platform.services->context);
}
bool chess_platform_audio_pcm_start(PNO_AudioPCMFillFn cb, void *data)
{
    return g_chess_platform.initialized && chess_platform_audio_enabled() && cb != NULL && g_chess_platform.services->audio_pcm_start != NULL && g_chess_platform.services->audio_pcm_start(g_chess_platform.services->context, cb, data) == 0;
}
void chess_platform_audio_pcm_stop(void)
{
    if (g_chess_platform.services != NULL && g_chess_platform.services->audio_pcm_stop != NULL)
        g_chess_platform.services->audio_pcm_stop(g_chess_platform.services->context);
}
void *chess_platform_alloc(uint32_t size, uint32_t alignment)
{
    if (!g_chess_platform.initialized || size == 0u)    return NULL;

    return g_chess_platform.services->mem_alloc(g_chess_platform.services->context, size, alignment);
}

void chess_platform_free(void *ptr)
{
    if (ptr == NULL || !g_chess_platform.initialized)   return;

    g_chess_platform.services->mem_free(g_chess_platform.services->context, ptr);
}

bool chess_platform_audio_asset_play(const char *name, uint32_t flags)
{
    const KernelServices *s = g_chess_platform.services;

    if (!g_chess_platform.initialized || !chess_platform_audio_enabled() || name == NULL || s == NULL || s->audio_asset_play == NULL)   return false;

    return s->audio_asset_play(s->context, name, flags) == 0;
}

bool chess_platform_audio_asset_stop(const char *name, uint32_t flags)
{
    const KernelServices *s = g_chess_platform.services;

    if (!g_chess_platform.initialized || s == NULL || s->audio_asset_stop == NULL)  return false;

    return s->audio_asset_stop(s->context, name, flags) == 0;
}

void chess_surface_init(ChessSurface *surface, uint8_t *pixels, uint32_t width, uint32_t height, uint32_t pitch)
{
    if (surface == NULL) return;

    surface->pixels = pixels;
    surface->width = width;
    surface->height = height;
    surface->pitch = pitch;
}

static void chess_video_fill8(uint8_t *dst, uint8_t value, uint32_t pixels)
{
    const KernelServices *s = g_chess_platform.services;

    if (pixels == 0u || dst == NULL) return;

    if (s != NULL && (s->capabilities & PNO_CAP_VIDEO_ACCEL) != 0u) s->video_fill8(s->context, dst, value, pixels);
    else memset(dst, value, pixels);
}

static void chess_video_blit8(uint8_t *dst, const uint8_t *src, uint32_t pixels)
{
    const KernelServices *s = g_chess_platform.services;

    if (pixels == 0u || dst == NULL || src == NULL) return;

    if (s != NULL && (s->capabilities & PNO_CAP_VIDEO_ACCEL) != 0u) s->video_blit8(s->context, dst, src, pixels);
    else memcpy(dst, src, pixels);
}

static void chess_video_blit8_key(uint8_t *dst, const uint8_t *src, uint8_t transparent, uint32_t pixels)
{
    const KernelServices *s = g_chess_platform.services;
    uint32_t i;

    if (pixels == 0u || dst == NULL || src == NULL) return;

    if (s != NULL && (s->capabilities & PNO_CAP_VIDEO_ACCEL) != 0u)
    {
        s->video_blit8_key(s->context, dst, src, transparent, pixels);
        return;
    }

    for (i = 0u; i < pixels; ++i) if (src[i] != transparent) dst[i] = src[i];
}

void chess_surface_clear(ChessSurface *surface, uint8_t color)
{
    uint32_t y;

    if (surface == NULL || surface->pixels == NULL || surface->pitch < surface->width) return;

    for (y = 0u; y < surface->height; ++y)
        chess_video_fill8(surface->pixels + y * surface->pitch, color, surface->width);
}

void chess_surface_clear_rect(ChessSurface *surface, int32_t x, int32_t y, uint32_t width, uint32_t height, uint8_t color)
{
    uint32_t row;
    int32_t left = x < 0 ? 0 : x;
    int32_t top = y < 0 ? 0 : y;
    int64_t right = (int64_t)x + width;
    int64_t bottom = (int64_t)y + height;

    if (surface == NULL || surface->pixels == NULL || surface->pitch < surface->width || width == 0u || height == 0u) return;

    if (right > (int64_t)surface->width) right = surface->width;
    if (bottom > (int64_t)surface->height) bottom = surface->height;

    if (left >= right || top >= bottom) return;

    for (row = (uint32_t)top; row < (uint32_t)bottom; ++row)
        chess_video_fill8(surface->pixels + row * surface->pitch + (uint32_t)left, color, (uint32_t)(right - left));
}

void chess_surface_putpixel(ChessSurface *surface, int32_t x, int32_t y, uint8_t color)
{
    if (surface == NULL || surface->pixels == NULL || x < 0 || y < 0 ||(uint32_t)x >= surface->width || (uint32_t)y >= surface->height || surface->pitch < surface->width) return;

    surface->pixels[(uint32_t)y * surface->pitch + (uint32_t)x] = color;
}

uint8_t chess_surface_getpixel(const ChessSurface *surface, int32_t x, int32_t y)
{
    if (surface == NULL || surface->pixels == NULL || x < 0 || y < 0 || (uint32_t)x >= surface->width || (uint32_t)y >= surface->height || surface->pitch < surface->width) return 0u;

    return surface->pixels[(uint32_t)y * surface->pitch + (uint32_t)x];
}

void chess_surface_blit_opaque(const ChessSurface *src, ChessSurface *dst, uint32_t src_x, uint32_t src_y, uint32_t width, uint32_t height, int32_t dst_x, int32_t dst_y)
{
    uint32_t row;

    if (src == NULL || dst == NULL || src->pixels == NULL || dst->pixels == NULL || src->pitch < src->width || dst->pitch < dst->width || src_x >= src->width || src_y >= src->height) return;

    if (width > src->width - src_x) width = src->width - src_x;
    if (height > src->height - src_y) height = src->height - src_y;

    for (row = 0u; row < height; ++row)
    {
        int64_t dy = (int64_t)dst_y + row;
        int64_t left = dst_x < 0 ? -(int64_t)dst_x : 0;
        int64_t right = (int64_t)width;

        if (dy < 0 || dy >= dst->height) continue;

        if (right > (int64_t)dst->width - dst_x) right = (int64_t)dst->width - dst_x;

        if (left >= right) continue;

        chess_video_blit8(dst->pixels + (uint32_t)dy * dst->pitch + (uint32_t)((int64_t)dst_x + left), src->pixels + (src_y + row) * src->pitch + src_x + (uint32_t)left, (uint32_t)(right - left));
    }
}

void chess_surface_blit_key(const uint8_t *src, ChessSurface *dst, int32_t dst_x, int32_t dst_y, uint32_t width, uint8_t transparent)
{
    int64_t left = dst_x < 0 ? -(int64_t)dst_x : 0;
    int64_t right = (int64_t)width;
    int64_t end_x = (int64_t)dst_x + width;

    if (src == NULL || dst == NULL || dst->pixels == NULL || dst->pitch < dst->width || dst_y < 0 || (uint32_t)dst_y >= dst->height || width == 0u) return;

    if (end_x > (int64_t)dst->width) right = (int64_t)dst->width - dst_x;

    if (left >= right) return;

    chess_video_blit8_key(dst->pixels + (uint32_t)dst_y * dst->pitch + (uint32_t)((int64_t)dst_x + left), src + (uint32_t)left, transparent, (uint32_t)(right - left));
}

bool chess_platform_request_exit(void)
{
    const KernelServices *services = g_chess_platform.services;

    if (services == NULL || services->request_exit == NULL)
        return false;

    return services->request_exit(services->context) == 0;
}
