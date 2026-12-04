
// ChessGameState.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#pragma once

#include "GameStateManager.h"
#include "chess_ai.h"
#include "chess_game.h"
#include <stdbool.h>
#include "chess_network.h"    // TODO
#include "math_utils.h"

typedef struct
{
    int from_x, from_y;
    int to_x, to_y;

} ChessAnimStep;

typedef struct
{
    const char* display_name;

    int    current_frame;
    uint32_t last_frame_time;
    uint32_t frame_duration;

    bool   is_moving;
    uint32_t anim_offset;

    float render_x, render_y;
    float start_x,  start_y;
    float target_x, target_y;
    float move_t;
    float move_duration;

    ChessDirection direction;

    bool idle_phase_initialized;

} ChessPieceVisual;

typedef struct
{
    GameStateInterface base;

    ChessGame* game;

    ChessPieceVisual visuals[8][8];

    // Cached board size (usually 8×8)
    int board_w;
    int board_h;

    // Input state
    bool dragging;
    int drag_start_x;
    int drag_start_y;

    // Hover
    int hover_x;
    int hover_y;

    // Animation timer
    float anim_t;

    // Centre the board in the screen
    int offset_x;
    int offset_y;

    // cached legal moves
    ChessMove legal_moves[CHESS_MAX_MOVES];
    int legal_count;

    bool game_over;
    int winner; // 0 = white, 1 = black, -1 = draw
    bool waiting_for_ack;   // true after game over

    float check_flash_t;   // time remaining for red flash

    bool dialog_active;
    char dialog_text[128];

    //AI
    ChessAI* ai;
    bool ai_plays_white;
    bool ai_plays_black;
    bool ai_thinking;
    bool ai_move_ready;
    ChessMove ai_best_move;
    //SDL_Thread* ai_thread;    // TODO remove SDL
    ChessTurn ai_expected_turn;    // freeze turn for AI
    float ai_post_delay;         // time to wait before moving
    float ai_preview_delay;     // time to show the preview highlight
    bool ai_preview_active;    // whether preview is showing
    int ai_difficulty;        // 0..4

    // Generic move animation (used by player and AI)
    bool animating_move;
    bool anim_move_is_ai;      // true = AI move, false = player move
    ChessMove anim_move;       // final logical move
    ChessAnimStep anim_steps[16];
    int anim_step_count;
    int anim_step_index;

    // Arrow
    ChessAnimStep preview_steps[32];
    int preview_step_count;
    bool preview_active;

    //FEN
    bool fen_input_active;
    char fen_input_buffer[256];
    int fen_input_len;

    // Networking TODO
    bool is_network_game;
    bool net_i_am_white; // true = I control white, false = I control black
    ChessNetConnection* net;
    bool net_connected;
    // Grace period for a disconnect
    bool   net_disconnected;            // we saw a disconnect
    uint32_t net_disconnect_start_ms;   // when we first noticed it
    uint32_t net_grace_ms;              // how long we tolerate it

    RNG rng;    // 🎲

} ChessGameWrapper;

GameStateInterface* create_chess_game_state(void);

GameStateInterface* create_chess_game_state_net(ChessNetConnection* net, bool i_am_white);  //TODO

// Helpers
ChessGame* chess_state_get_game(GameStateInterface* state);
bool chess_game_finished(GameStateInterface* state);

// Optional getters for UI / renderer
int chess_state_get_hover_x(const ChessGameWrapper* w);
int chess_state_get_hover_y(const ChessGameWrapper* w);
bool chess_state_is_dragging(const ChessGameWrapper* w);
