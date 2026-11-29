
// chess_audio.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_audio.h"
#include "chess_platform.h"
#include <stdint.h>
#include <stdbool.h>

#include "PNO_ABI.h"

typedef struct
{
    uint16_t frequency;
    uint8_t duration;

} ChessAudioStep;

typedef struct
{
    const char *name;
    const ChessAudioStep *steps;
    uint8_t count;

} ChessAudioSound;

static const ChessAudioStep s_open[]        = {{392,2},{494,2},{659,3}};
static const ChessAudioStep s_hit[]         = {{220,2},{277,2},{330,3}};
static const ChessAudioStep s_footsteps[]   = {{165,1},{0,1},{147,1},{0,1}};
static const ChessAudioStep s_crit[]        = {{784,2},{622,2},{466,3},{330,4}};
static const ChessAudioStep s_victory[]     = {{523,2},{659,2},{784,2},{1047,3},{0,1},{1319,4}};
static const ChessAudioStep s_defeat[]      = {{392,3},{330,3},{262,3},{196,5}};

static const ChessAudioSound s_sounds[] =
{
    {"menu_open", s_open, 3},
    {"hit", s_hit, 3},
    {"footsteps", s_footsteps, 4},
    {"crit", s_crit, 4},
    {"victory_2", s_victory, 6},
    {"defeat_2", s_defeat, 4},
    {"defeat_1", s_defeat, 4}
};


static const ChessAudioSound *s_current;
static uint32_t s_step;
static uint32_t s_step_end;
static bool s_initialized;
static bool s_music_was_playing;
static char s_current_music[32];


bool chess_audio_init(void)
{
    s_initialized = true;
    s_music_was_playing = false;
    s_current_music[0] = '\0';
    return true;
}

void chess_audio_shutdown(void)
{
    if (!s_initialized)
        return;

    (void)chess_platform_audio_asset_stop(
        NULL,
        PNO_AUDIO_ASSET_MUSIC);

    s_music_was_playing = false;
    s_current_music[0] = '\0';
    s_initialized = false;
}

static void chess_audio_stop_sequence(void)
{
    chess_platform_audio_stop_tone();
    s_current = 0;
    s_step = 0;
    s_step_end = 0;
}

static void chess_audio_start_step(void)
{
    const ChessAudioStep *step;
    uint32_t duration;

    if (s_current == 0 || s_step >= s_current->count)
    {
        chess_audio_stop_sequence();
        return;
    }

    step = &s_current->steps[s_step];
    duration = step->duration ? step->duration : 1u;

    if (step->frequency == 0u)
        chess_platform_audio_stop_tone();
    else
        chess_platform_audio_play_tone(step->frequency, duration);

    s_step_end = chess_platform_ticks() + duration;
}

void chess_audio_update(void)
{
    uint32_t now;

    if (!s_initialized || s_current == 0)
        return;

    now = chess_platform_ticks();

    if ((int32_t)(now - s_step_end) < 0)
        return;

    ++s_step;
    chess_audio_start_step();
}

static bool chess_audio_equal(const char *a, const char *b)
{
    if (a == 0 || b == 0)
        return false;

    while (*a && *b)
    {
        if (*a++ != *b++)
            return false;
    }

    return *a == *b;
}

static const ChessAudioSound *chess_audio_find(const char *name)
{
    uint32_t i;

    if (name == 0)
        return 0;

    for (i = 0; i < sizeof(s_sounds) / sizeof(s_sounds[0]); ++i)
        if (chess_audio_equal(name, s_sounds[i].name))
            return &s_sounds[i];

    return 0;
}

void chess_audio_play(const char *name)
{
    const ChessAudioSound *sound;

    if (!s_initialized || name == NULL)
        return;

    chess_audio_stop_sequence();

    if (chess_platform_audio_asset_play(name, 0u))
        return;

    sound = chess_audio_find(name);

    if (sound == NULL || !chess_platform_audio_enabled())
        return;

    s_current = sound;
    s_step = 0;
    chess_audio_start_step();
}

void chess_audio_play_music_looping(const char *name)
{
    uint32_t i;

    if (!s_initialized || name == NULL || name[0] == '\0')
        return;

    for (i = 0u; i < sizeof(s_current_music) - 1u && name[i] != '\0'; ++i)
        s_current_music[i] = name[i];

    s_current_music[i] = '\0';

    if (name[i] != '\0')
        return;

    s_music_was_playing = true;

    (void)chess_platform_audio_asset_play(
        s_current_music,
        PNO_AUDIO_ASSET_MUSIC | PNO_AUDIO_ASSET_LOOP);
}

void chess_audio_suspend_music(void)
{
    chess_audio_stop_sequence();

    if (!s_initialized || !s_music_was_playing)
        return;

    (void)chess_platform_audio_asset_stop(
        NULL,
        PNO_AUDIO_ASSET_MUSIC);
}

void chess_audio_resume_music(void)
{
    if (!s_initialized || !s_music_was_playing || s_current_music[0] == '\0')
        return;

    (void)chess_platform_audio_asset_play(
        s_current_music,
        PNO_AUDIO_ASSET_MUSIC | PNO_AUDIO_ASSET_LOOP);
}

void chess_audio_stop_music(void)
{
    if (!s_initialized)
        return;

    (void)chess_platform_audio_asset_stop(
        NULL,
        PNO_AUDIO_ASSET_MUSIC);

    s_music_was_playing = false;
    s_current_music[0] = '\0';
}

void chess_audio_stop(void)
{
    chess_audio_stop_sequence();
    chess_audio_stop_music();
}
