
//  chess_intro_state.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#pragma once

#include "GameStateManager.h"
#include "chess_network.h"    // TODO

// Intro options
typedef enum
{
    INTRO_MODE_VS_COMPUTER = 0,
    INTRO_MODE_VS_FRIEND

} IntroGameMode;

typedef enum
{
    INTRO_TIME_UNLIMITED = 0,
    INTRO_TIME_STANDARD

} IntroTimeControl;

typedef enum
{
    INTRO_SIDE_RANDOM = 0,
    INTRO_SIDE_WHITE,
    INTRO_SIDE_BLACK

} IntroSideChoice;

typedef struct
{
    int x, y, w, h;
    const char* label;
    bool hovered;

} IntroButton;

typedef enum
{
    INTRO_MENU_MAIN = 0,
    INTRO_MENU_NET_SELECT,
    INTRO_MENU_NET_HOST_WAIT,
    INTRO_MENU_NET_JOIN_IP

} IntroMenuMode;

typedef struct
{
    GameStateInterface base;
    GameStateManager* manager;

    IntroGameMode     mode;
    IntroTimeControl  time_control;
    IntroSideChoice   side;

    bool start_requested;
    bool cancelled;

    IntroMenuMode menu_mode;

    IntroButton btn_vs_ai;
    IntroButton btn_vs_friend;

    IntroButton btn_time_unlimited;
    IntroButton btn_time_standard;

    IntroButton btn_side_random;
    IntroButton btn_side_white;
    IntroButton btn_side_black;

    IntroButton btn_start;

    IntroButton btn_host_game;
    IntroButton btn_join_game;

    ChessNetConnection* net; // networking handle (host or client)    TODO

    // Client
    char ip_buffer[64];
    int ip_len;
    bool entering_ip;
    IntroButton btn_connect;

    bool ignore_first_update;   // HACK to fix "instant transition" of GameStates

    int keyboard_selection;

} ChessIntroState;

// Factory
GameStateInterface* create_chess_intro_state(GameStateManager* mgr);
