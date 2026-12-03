
// chess_pno.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include <stdbool.h>
#include <stdint.h>
#include "libc_compat.h"

#include "PNO_ABI.h"
#include "GameStateManager.h"
#include "chess_audio.h"
#include "chess_intro_state.h"
#include "chess_platform.h"
#include "chess_renderer.h"
#include "frame_time.h"
#include "input.h"

#define CHESS_PNO_STATE_TAG 0x43504E4Fu


typedef struct
{
    uint32_t tag;
    const KernelServices *services;
    GameStateManager manager;
    uint32_t last_tick;
    bool initialized;

} ChessPNOState;


static void chess_pno_log(const KernelServices *s, uint32_t level, const char *msg)
{
    if (s != NULL && s->log != NULL) s->log(s->context, level, msg);
}

static void chess_pno_release_states(ChessPNOState *st)
{
    if (st == NULL) return;

    while (st->manager.top >= 0)
    {
        GameStateInterface *state = st->manager.stack[st->manager.top];

        if (state != NULL && state->type == STATE_START_MENU)
        {
            ChessIntroState *intro = (ChessIntroState *)state;
            intro->cancelled = true;
            intro->start_requested = false;
        }
        pop_state(&st->manager);
    }
}

static void chess_pno_cleanup(ChessPNOState *st)
{
    const KernelServices *s;

    if (st == NULL) return;

    s = st->services;

    chess_pno_release_states(st);
    renderer_shutdown();
    input_shutdown();
    chess_audio_shutdown();
    chess_platform_shutdown();

    st->initialized = false;
    st->tag = 0u;

    if (s != NULL && s->mem_free != NULL) s->mem_free(s->context, st);
}

static int32_t PNO_ABI_CALL chess_pno_init(const KernelServices *services, void **program_state)
{
    ChessPNOState *st;
    GameStateInterface *intro;
    if (services == NULL || program_state == NULL) return -1;
    *program_state = NULL;

    if (PNO_ABI_ValidateServices(services) != PNO_ABI_OK) return -2;

    if ((services->capabilities & (PNO_CAP_MEMORY | PNO_CAP_VIDEO)) != (PNO_CAP_MEMORY | PNO_CAP_VIDEO) || services->mem_alloc == NULL || services->mem_free == NULL)   return -3;

    st = (ChessPNOState *)services->mem_alloc(services->context, (uint32_t)sizeof(*st), 16u);

    if (st == NULL) return -4;

    memset(st, 0, sizeof(*st));
    st->tag = CHESS_PNO_STATE_TAG;
    st->services = services;
    st->manager.top = -1;
    st->manager.last_frame_time = 0u;

    if (!chess_platform_init(services)) { chess_pno_cleanup(st); return -5; }
    if (!chess_audio_init()) { chess_pno_cleanup(st); return -5; }
    if (!input_init()) { chess_pno_cleanup(st); return -5; }
    if (!chess_renderer_init(320, 240)) { chess_pno_cleanup(st); return -6; }

    intro = create_chess_intro_state(&st->manager);

    if (intro == NULL) { chess_pno_cleanup(st); return -7; }

    push_state(&st->manager, intro);
    init_game_loop(&st->manager);

    st->last_tick = chess_platform_ticks();
    st->initialized = true;
    *program_state = st;
    chess_pno_log(services, PNO_LOG_INFO, "TWILIGHT CHESS initialized");

    return 0;
}

static void PNO_ABI_CALL chess_pno_update(void *program_state, uint32_t delta_ticks)
{
    ChessPNOState *st = (ChessPNOState *)program_state;
    uint32_t now;

    if (st == NULL || st->tag != CHESS_PNO_STATE_TAG || !st->initialized) return;

    chess_platform_begin_frame(delta_ticks);
    input_update();

    now = chess_platform_ticks();
    g_frame_time.ticks = (uint32_t)(((uint64_t)now * 1000ull) / 60ull);
    g_frame_time.delta_s = (float)delta_ticks / 60.0f;

    if (chess_platform_quit_requested())
    {
        while (st->manager.top >= 0)
            pop_state(&st->manager);
    } else if (st->manager.top >= 0)
    {
        tick_game_loop(&st->manager);
    }
    chess_audio_update();
    chess_platform_end_frame();
}

static void PNO_ABI_CALL chess_pno_event(void *program_state, const PNO_Event *event)
{
    ChessPNOState *st = (ChessPNOState *)program_state;

    if (st == NULL || st->tag != CHESS_PNO_STATE_TAG || !st->initialized || event == NULL)
        return;

    chess_platform_handle_event(event);

    if (event->type == PNO_EVENT_TEXT)
        input_pno_text_event(event->code);
}

static void PNO_ABI_CALL chess_pno_deactivate(void *program_state)
{
    ChessPNOState *st = (ChessPNOState *)program_state;

    if (st == NULL || st->tag != CHESS_PNO_STATE_TAG || !st->initialized)   return;

    chess_audio_suspend_music();
}

static void PNO_ABI_CALL chess_pno_activate(void *program_state)
{
    ChessPNOState *st = (ChessPNOState *)program_state;

    if (st == NULL || st->tag != CHESS_PNO_STATE_TAG || !st->initialized)   return;

    st->last_tick = chess_platform_ticks();

    chess_audio_resume_music();
}

static void PNO_ABI_CALL chess_pno_shutdown(void *program_state)
{
    ChessPNOState *st = (ChessPNOState *)program_state;

    if (st != NULL && st->tag == CHESS_PNO_STATE_TAG) chess_pno_cleanup(st);
}

int32_t PNO_ABI_CALL pno_entry(const KernelServices *services, FAS_ProgramAPI *api)
{
    if (services == NULL || api == NULL) return -100;

    memset(api, 0, sizeof(*api));
    api->struct_size = sizeof(*api);
    api->abi_major = PNO_ABI_VERSION_MAJOR;
    api->abi_minor = PNO_ABI_VERSION_MINOR;
    api->flags = 0u;
    memcpy(api->name, "TWILIGHT CHESS", sizeof("TWILIGHT CHESS"));
    api->init = chess_pno_init;
    api->update = chess_pno_update;
    api->handle_event = chess_pno_event;
    api->on_activate = chess_pno_activate;
    api->on_deactivate = chess_pno_deactivate;
    api->shutdown = chess_pno_shutdown;

    return 0;
}
