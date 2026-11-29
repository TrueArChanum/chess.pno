
// GameStateManager.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#ifndef GAME_STATE_MANAGER_H
#define GAME_STATE_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

enum {  MAX_STATE_STACK     =  8  };


typedef enum
{
    STATE_UNKNOWN = 0,
    STATE_START_MENU,
    STATE_MAIN_GAME,
    STATE_GAME_OVER
    // ...
} GameStateType;

typedef struct GameStateInterface
{
    GameStateType type;
    void (*update)(struct GameStateInterface* self, uint32_t delta_time);
    void (*render)(struct GameStateInterface* self);
    void (*on_enter)(struct GameStateInterface* self);
    void (*on_exit)(struct GameStateInterface* self);
    bool (*is_finished)(struct GameStateInterface* self);
    bool finished;
    bool has_been_popped;
    bool pause_when_covered;
    bool has_started;

} GameStateInterface;

typedef struct
{
    GameStateInterface* stack[MAX_STATE_STACK];
    int top;
    uint32_t last_frame_time;  // ✅ Needed for delta time tracking

} GameStateManager;

// Stack operations
void push_state(GameStateManager* mgr, GameStateInterface* state);
void pop_state(GameStateManager* mgr);
GameStateInterface* current_state(GameStateManager* mgr);

// Frame-based loop
void init_game_loop(GameStateManager* mgr);
void tick_game_loop(GameStateManager* mgr);

#endif // GAME_STATE_MANAGER_H

