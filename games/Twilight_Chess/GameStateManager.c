
// GameStateManager.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "GameStateManager.h"
#include "frame_time.h"
#include <stddef.h>
#include "chess_renderer.h"
//#include "kprintf.h"

void push_state(GameStateManager* mgr, GameStateInterface* state)
{
    if (mgr->top >= MAX_STATE_STACK - 1) {
        //kprintf("GameStateInterface stack overflow!\n");
        return;
    }

    state->has_been_popped = false;
    state->has_started = false;  // ✅ Initialize to false

    mgr->top++;
    mgr->stack[mgr->top] = state;

    if (state->on_enter) state->on_enter(state);
}

void pop_state(GameStateManager* mgr)
{
    if (!mgr) {
        //kprintf("FATAL: GameStateManager is NULL\n");
        return;
    }

    if (mgr->top < 0) {
        //kprintf("FATAL: Attempted to pop from empty stack (underflow)\n");
        return;
    }

    GameStateInterface* state = mgr->stack[mgr->top];

    if (!state) {
        //kprintf("NULL state detected at stack position %d\n", mgr->top);
        mgr->stack[mgr->top] = NULL;
        mgr->top--;
        return;
    }

    if (state->has_been_popped) {
        //kprintf("DOUBLE POP DETECTED: %p (already popped)\n", (void*)state);
        return;
    }

    state->has_been_popped = true;
    state->finished = false;

    // Remove from stack *before* calling on_exit,
    // so on_exit can safely push new states.
    mgr->stack[mgr->top] = NULL;
    mgr->top--;

    // 🔥 Now run exit callback
    if (state->on_exit) {
        state->on_exit(state);
    }
}

GameStateInterface* current_state(GameStateManager* mgr)
{
    if (mgr->top < 0) return NULL;

    GameStateInterface* state = mgr->stack[mgr->top];
    if (!state || (uintptr_t)state == 0xDEADBEEF) {
        //kprintf("Poisoned or NULL state detected at stack top\n");
        return NULL;
    }

    return state;
}

void init_game_loop(GameStateManager* mgr)
{
    mgr->last_frame_time = g_frame_time.ticks;
}

void tick_game_loop(GameStateManager* mgr)
{
    if (!mgr || mgr->top < 0)   return;

    uint32_t now = g_frame_time.ticks;

    GameStateInterface* state = current_state(mgr);

    if (!state || state->has_been_popped)   return;
    if (mgr->top > 0 && state->pause_when_covered)  return;

    // ⏱ Delta time in ms for systems that still expect it
    uint32_t delta_time = now - mgr->last_frame_time;

    mgr->last_frame_time = now;

    // 🔄 Update current state
    if (state->update && !state->finished)
    {
        state->update(state, delta_time);
        state->has_started = true;
    }

    // 🎨
    renderer_begin_frame();
    state->render(state);
    renderer_end_frame();

    // 🧹 Only pop if the state we updated is STILL on top
    if (state->is_finished && state->is_finished(state))
    {
        if (mgr->stack[mgr->top] == state)
            pop_state(mgr);
    }
}
