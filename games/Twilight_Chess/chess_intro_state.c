
//  chess_intro_state.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_intro_state.h"
#include "ChessGameState.h"
#include "chess_audio.h"
#include "chess_platform.h"
#include "chess_renderer.h"
#include "input.h"
#include "math_utils.h"
#include <stdint.h>
#include "config.h" // IWYU pragma: keep

#include "libc_compat.h" // IWYU pragma: keep


enum {
    BTN_W        = 132,
    BTN_H        = 16,
    BTN_SP       = 5,
    LABEL_OFFSET = 18,
    SECTION_SP   = 48, // spacing between different option groups
    TOP_Y        = 10,
    LEFT_X       = 90,
    NET_PORT     = 6248
};

#define MAKE_BUTTON(px, py, text) (IntroButton){ .x = (px), .y = (py), .w = BTN_W, .h = BTN_H, .label = (text), .hovered = false }

static bool point_in_button(const IntroButton* b, int mx, int my)
{
    return (mx >= b->x && mx <= b->x + b->w && my >= b->y && my <= b->y + b->h);
}

static void draw_button(const IntroButton* b, bool active)
{
    RendererColor fill;

    if (active)
    {
        fill = (RendererColor){70, 52, 28, 255};
    }
    else if (b->hovered)
    {
        fill = (RendererColor){48, 40, 30, 255};
    }
    else
    {
        fill = (RendererColor){24, 24, 30, 255};
    }

    // Button interior. Leave the 4-pixel border area for the dialog frame.
    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        b->x + 4,
        b->y + 4,
        b->w - 8,
        b->h - 8,
        fill
    );

    // Reuse the pixel-art dialog frame.
    renderer_draw_dialog_frame(
        b->x,
        b->y,
        b->w,
        b->h
    );

    // Selected buttons get gold text. Hovered buttons get white text. Normal buttons use the regular light gray.
    RendererColor text_color;

    if (active)
    {
        text_color = (RendererColor){255, 215, 0, 255};
    }
    else if (b->hovered)
    {
        text_color = (RendererColor){255, 255, 255, 255};
    }
    else
    {
        text_color = (RendererColor){200, 200, 200, 255};
    }

    chess_renderer_draw_text(
        RENDERER_LAYER_TEXT,
        b->label,
        b->x + 8,
        b->y + 3,
        text_color
    );
}

static void render(GameStateInterface* self)
{
    ChessIntroState* s = (ChessIntroState*)self;

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        0,
        0,
        renderer_get_width(),
        renderer_get_height(),
        (RendererColor){18, 18, 26, 255}
    );

    chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Twilight Chess", LEFT_X, TOP_Y, (RendererColor){255, 215, 0, 255}); // SDL_Color COLOR_GOLD

    if (s->menu_mode == INTRO_MENU_MAIN)
    {
        // Game Mode
        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Game Mode:", LEFT_X, TOP_Y - 2 + s->btn_vs_ai.y - LABEL_OFFSET, (RendererColor){200, 200, 200, 255});

        draw_button(&s->btn_vs_ai,     s->mode == INTRO_MODE_VS_COMPUTER);
        draw_button(&s->btn_vs_friend, s->mode == INTRO_MODE_VS_FRIEND);

        // Time Control
        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Time Control:", LEFT_X, TOP_Y - 2 + s->btn_time_unlimited.y - LABEL_OFFSET, (RendererColor){200, 200, 200, 255});

        draw_button(&s->btn_time_unlimited, s->time_control == INTRO_TIME_UNLIMITED);
        draw_button(&s->btn_time_standard,  s->time_control == INTRO_TIME_STANDARD);

        // Side Selection
        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Choose Side:", LEFT_X, TOP_Y - 2 + s->btn_side_random.y - LABEL_OFFSET, (RendererColor){200, 200, 200, 255});

        draw_button(&s->btn_side_random, s->side == INTRO_SIDE_RANDOM);
        draw_button(&s->btn_side_white,  s->side == INTRO_SIDE_WHITE);
        draw_button(&s->btn_side_black,  s->side == INTRO_SIDE_BLACK);

        // Start Game
        draw_button(&s->btn_start, false);
    }
    else if (s->menu_mode == INTRO_MENU_NET_SELECT)
    {

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Multiplayer", LEFT_X, TOP_Y + 20, (RendererColor){255, 215, 0, 255});

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Play vs Friend", LEFT_X, TOP_Y + 40, (RendererColor){200, 200, 200, 255});

        draw_button(&s->btn_host_game, false);
        draw_button(&s->btn_join_game, false);

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "ESC to go back", LEFT_X, TOP_Y + 120, (RendererColor){200, 200, 200, 255});
    }

    else if (s->menu_mode == INTRO_MENU_NET_HOST_WAIT)
    {

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Multiplayer Setup", LEFT_X, TOP_Y + 20, (RendererColor){255, 215, 0, 255});

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Hosting game on port 6248...", LEFT_X, TOP_Y + 50, (RendererColor){200, 200, 200, 255});

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Waiting for friend to connect.", LEFT_X, TOP_Y + 70, (RendererColor){200, 200, 200, 255});

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Press ESC to cancel.", LEFT_X, TOP_Y + 100, (RendererColor){200, 200, 200, 255});

    }
    else if (s->menu_mode == INTRO_MENU_NET_JOIN_IP)
    {

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Join Friend", LEFT_X, TOP_Y + 20, (RendererColor){255, 215, 0, 255});

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Enter IP address:", LEFT_X, TOP_Y + 50, (RendererColor){200, 200, 200, 255});

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, s->ip_buffer, LEFT_X, TOP_Y + 70, (RendererColor){255, 255, 255, 255});

        draw_button(&s->btn_connect, false);

        chess_renderer_draw_text(RENDERER_LAYER_TEXT, "Press ESC to go back", LEFT_X, TOP_Y + 120, (RendererColor){200, 200, 200, 255});
    }

    renderer_draw_cursor(input_mouse_x() / SCALE, input_mouse_y() / SCALE);

}

static void intro_button_confirm(void)
{
    chess_audio_play("menu_open");
}

static bool intro_valid_ipv4(const char *ip)
{
    unsigned int part = 0;
    unsigned int digits = 0;
    int count = 0;

    if (!ip || !*ip)
        return false;

    while (*ip)
    {
        if (*ip >= '0' && *ip <= '9')
        {
            part = part * 10u + (unsigned int)(*ip - '0');

            if (part > 255u || ++digits > 3u)
                return false;
        }
        else if (*ip == '.')
        {
            if (digits == 0 || count >= 3)
                return false;

            ++count;
            part = 0;
            digits = 0;
        }
        else
        {
            return false;
        }

        ++ip;
    }

    return (digits > 0 && count == 3);
}

static void intro_update_ip_entry(
    ChessIntroState *s,
    GameStateInterface *self,
    int mx,
    int my)
{
    char text[64];

    int len = input_get_text(text, sizeof(text));

    /* Transfer incoming characters */
    if (len > 0)
    {
        for (int i = 0; i < len; ++i)
        {
            char c = text[i];

            if (!((c >= '0' && c <= '9') || c == '.'))
                continue;

            if (s->ip_len >= 15)
                break;

            if (s->ip_len >= (int)sizeof(s->ip_buffer) - 1)
                break;

            s->ip_buffer[s->ip_len++] = c;
            s->ip_buffer[s->ip_len] = '\0';
        }

        input_text_clear();
    }

    /* Backspace */
    if (input_pressed(INPUT_BUTTON_BACKSPACE))
    {
        if (s->ip_len > 0)
        {
            --s->ip_len;
            s->ip_buffer[s->ip_len] = '\0';
        }

        return;
    }

    s->btn_connect.hovered =
        point_in_button(&s->btn_connect, mx, my);

    /* Connect */
    if (input_pressed(INPUT_BUTTON_CONFIRM) ||
        input_pressed(INPUT_BUTTON_ENTER) ||
        (input_pressed(INPUT_BUTTON_MOUSE_LEFT) &&
         s->btn_connect.hovered))
    {
        // if (s->ip_len <= 0)
        //     return;
        if (s->ip_len <= 0 || !intro_valid_ipv4(s->ip_buffer))
            return;

        intro_button_confirm();

        s->net = chessnet_connect(
            s->ip_buffer,
            NET_PORT);

        if (s->net != NULL)
        {
            input_text_stop();
            input_text_clear();

            s->menu_mode = INTRO_MENU_NET_HOST_WAIT;
        }

        return;
    }

    (void)self;
}

static void update(GameStateInterface *self, uint32_t dt)
{
    ChessIntroState *s = (ChessIntroState *)self;
    IntroButton *all[8];
    int mx;
    int my;
    int mouse_index = -1;
    int i;
    bool mouse_confirm;
    bool keyboard_confirm;

    (void)dt;

    if (s == NULL)  return;

    if (s->ignore_first_update)
    {
        s->ignore_first_update = false;
        return;
    }

    mx = input_mouse_x();
    my = input_mouse_y();

    if (input_pressed(INPUT_BUTTON_ESCAPE) || input_pressed(INPUT_BUTTON_CANCEL))
    {
        if (s->menu_mode == INTRO_MENU_NET_JOIN_IP)
        {
            input_text_stop();
            input_text_clear();

            s->ip_buffer[0] = '\0';
            s->ip_len = 0;
        }

        if (s->menu_mode != INTRO_MENU_MAIN)
        {
            s->menu_mode = INTRO_MENU_MAIN;
            s->keyboard_selection = 0;
            return;
        }

        s->cancelled = true;
        self->finished = true;
        return;
    }

    if (s->menu_mode == INTRO_MENU_MAIN)
    {
        all[0] = &s->btn_vs_ai;
        all[1] = &s->btn_vs_friend;
        all[2] = &s->btn_time_unlimited;
        all[3] = &s->btn_time_standard;
        all[4] = &s->btn_side_random;
        all[5] = &s->btn_side_white;
        all[6] = &s->btn_side_black;
        all[7] = &s->btn_start;

        for (i = 0; i < 8; ++i)
        {
            if (point_in_button(all[i], mx, my))
            {
                mouse_index = i;
                break;
            }
        }

        if (input_mouse_dx() != 0 || input_mouse_dy() != 0)
        {
            if (mouse_index >= 0)
                s->keyboard_selection = mouse_index;
        }

        if (input_pressed(INPUT_BUTTON_UP) || input_pressed(INPUT_BUTTON_W))
        {
            s->keyboard_selection = (s->keyboard_selection + 7) % 8;
        }

        if (input_pressed(INPUT_BUTTON_DOWN) || input_pressed(INPUT_BUTTON_S))
        {
            s->keyboard_selection = (s->keyboard_selection + 1) % 8;
        }

        mouse_confirm = input_pressed(INPUT_BUTTON_MOUSE_LEFT);
        keyboard_confirm = input_pressed(INPUT_BUTTON_CONFIRM);

        if (mouse_confirm && mouse_index >= 0)
            s->keyboard_selection = mouse_index;

        for (i = 0; i < 8; ++i)
            all[i]->hovered = (i == s->keyboard_selection);

        if (!keyboard_confirm && !(mouse_confirm && mouse_index >= 0))
            return;

        intro_button_confirm();

        switch (s->keyboard_selection)
        {
            case 0:
                s->mode = INTRO_MODE_VS_COMPUTER;
                break;

            case 1:
                s->mode = INTRO_MODE_VS_FRIEND;
                break;

            case 2:
                s->time_control = INTRO_TIME_UNLIMITED;
                break;

            case 3:
                s->time_control = INTRO_TIME_STANDARD;
                break;

            case 4:
                s->side = INTRO_SIDE_RANDOM;
                break;

            case 5:
                s->side = INTRO_SIDE_WHITE;
                break;

            case 6:
                s->side = INTRO_SIDE_BLACK;
                break;

            case 7:
                if (s->mode == INTRO_MODE_VS_COMPUTER)
                {
                    s->start_requested = true;
                    self->finished = true;
                    return;
                }

                if (s->mode == INTRO_MODE_VS_FRIEND)
                {
                    s->menu_mode = INTRO_MENU_NET_SELECT;
                    s->keyboard_selection = 0;
                    return;
                }
                break;
        }

        return;
    }


    if (s->menu_mode == INTRO_MENU_NET_SELECT)
    {
        s->btn_host_game.hovered =
        point_in_button(&s->btn_host_game, mx, my);

        s->btn_join_game.hovered =
        point_in_button(&s->btn_join_game, mx, my);

        if (input_pressed(INPUT_BUTTON_MOUSE_LEFT))
        {
            if (s->btn_host_game.hovered)
            {
                intro_button_confirm();

                if (!s->net)
                    s->net = chessnet_host(NET_PORT);

                if (s->net)
                    s->menu_mode = INTRO_MENU_NET_HOST_WAIT;

                return;
            }

            if (s->btn_join_game.hovered)
            {
                intro_button_confirm();

                s->ip_buffer[0] = '\0';
                s->ip_len = 0;

                input_text_clear();
                input_text_start();

                s->menu_mode = INTRO_MENU_NET_JOIN_IP;

                return;
            }
        }

        return;
    }

    if (s->menu_mode == INTRO_MENU_NET_JOIN_IP)
    {
        intro_update_ip_entry(s, self, mx, my);
        return;
    }





    if (s->menu_mode == INTRO_MENU_NET_HOST_WAIT)
    {
        if (s->net != NULL && s->net->connected)
        {
            s->start_requested = true;
            self->finished = true;
        }
        return;
    }
}


// static void update(GameStateInterface* self, uint32_t dt)
// {
//     (void)dt;
//
//     ChessIntroState* s = (ChessIntroState*)self;
//
//     if (!s)
//         return;
//
//     // HACK to fix a leaking input-event
//     if (s->ignore_first_update)
//     {
//         s->ignore_first_update = false;
//         return;
//     }
//
//
//
// /* TODO
//     // Mouse position
//     // input_sdl.c exposes SDL/window coordinates. The intro UI is rendered in logical/game coordinates, therefore convert by SCALE here.
//
//     int mx = input_mouse_x() / SCALE;
//     int my = input_mouse_y() / SCALE;
//
//
//     // ESC / CANCEL
//
//     if (input_pressed(INPUT_BUTTON_CANCEL))
//     {
//
//         // Leaving IP entry means text input must be stopped.
//
//         if (s->menu_mode == INTRO_MENU_NET_JOIN_IP)
//         {
//             input_text_stop();
//             input_text_clear();
//
//             s->ip_buffer[0] = '\0';
//             s->ip_len = 0;
//         }
//
//         // Any submenu returns to the main intro menu.
//         if (s->menu_mode != INTRO_MENU_MAIN)
//         {
//             s->menu_mode = INTRO_MENU_MAIN;
//             return;
//         }
//
//
//         // ESC from the main menu leaves the intro state.
//
//         s->cancelled = true;
//         self->finished = true;
//
//         return;
//     }
//
//
//     // MAIN MENU
//
//     if (s->menu_mode == INTRO_MENU_MAIN)
//     {
//
//         // Update button hover state every frame.
//
//         IntroButton* all[] = {
//             &s->btn_vs_ai,
//             &s->btn_vs_friend,
//             &s->btn_time_unlimited,
//             &s->btn_time_standard,
//             &s->btn_side_random,
//             &s->btn_side_white,
//             &s->btn_side_black,
//             &s->btn_start
//         };
//
//         for (int i = 0; i < 8; ++i)
//         {
//             all[i]->hovered =
//                 point_in_button(all[i], mx, my);
//         }
//
//
//         // Mouse selection
//
//         if (input_pressed(INPUT_BUTTON_MOUSE_LEFT))
//         {
//             if (s->btn_vs_ai.hovered)
//             {
//                 intro_button_confirm();
//                 s->mode = INTRO_MODE_VS_COMPUTER;
//             }
//             else if (s->btn_vs_friend.hovered)
//             {
//                 intro_button_confirm();
//                 s->mode = INTRO_MODE_VS_FRIEND;
//             }
//             else if (s->btn_time_unlimited.hovered)
//             {
//                 intro_button_confirm();
//                 s->time_control = INTRO_TIME_UNLIMITED;
//             }
//             else if (s->btn_time_standard.hovered)
//             {
//                 intro_button_confirm();
//                 s->time_control = INTRO_TIME_STANDARD;
//             }
//             else if (s->btn_side_random.hovered)
//             {
//                 intro_button_confirm();
//                 s->side = INTRO_SIDE_RANDOM;
//             }
//             else if (s->btn_side_white.hovered)
//             {
//                 intro_button_confirm();
//                 s->side = INTRO_SIDE_WHITE;
//             }
//             else if (s->btn_side_black.hovered)
//             {
//                 intro_button_confirm();
//                 s->side = INTRO_SIDE_BLACK;
//             }
//             else if (s->btn_start.hovered)
//             {
//                 intro_button_confirm();
//
//                 if (s->mode == INTRO_MODE_VS_COMPUTER)
//                 {
//                     s->start_requested = true;
//                     self->finished = true;
//                     return;
//                 }
//
//                 if (s->mode == INTRO_MODE_VS_FRIEND)
//                 {
//                     s->menu_mode = INTRO_MENU_NET_SELECT;
//                     return;
//                 }
//             }
//         }
//
//         // Keyboard / controller confirm
//
//         if (input_pressed(INPUT_BUTTON_CONFIRM))
//         {
//             intro_button_confirm();
//
//             if (s->mode == INTRO_MODE_VS_COMPUTER)
//             {
//                 s->start_requested = true;
//                 self->finished = true;
//                 return;
//             }
//
//             if (s->mode == INTRO_MODE_VS_FRIEND)
//             {
//                 s->menu_mode = INTRO_MENU_NET_SELECT;
//                 return;
//             }
//         }
//
//         return;
//     }
//
//
// // TODO NETWORK MENU: HOST / JOIN
//
//     if (s->menu_mode == INTRO_MENU_NET_SELECT)
//     {
//         s->btn_host_game.hovered =
//             point_in_button(
//                 &s->btn_host_game,
//                 mx,
//                 my);
//
//         s->btn_join_game.hovered =
//             point_in_button(
//                 &s->btn_join_game,
//                 mx,
//                 my);
//
//
//         // Mouse
//
//         if (input_pressed(INPUT_BUTTON_MOUSE_LEFT))
//         {
//             if (s->btn_host_game.hovered)
//             {
//                 intro_button_confirm();
//
//                 if (!s->net)
//                 {
//                     s->net = chessnet_host(NET_PORT);
//                 }
//
//                 if (s->net)
//                 {
//                     s->menu_mode = INTRO_MENU_NET_HOST_WAIT;
//                 }
//
//                 return;
//             }
//
//             if (s->btn_join_game.hovered)
//             {
//                 intro_button_confirm();
//
//                 s->ip_buffer[0] = '\0';
//                 s->ip_len = 0;
//
//                 input_text_clear();
//                 input_text_start();
//
//                 s->menu_mode = INTRO_MENU_NET_JOIN_IP;
//
//                 return;
//             }
//         }
//
//        // Keyboard/controller confirm. This makes the network menu usable without requiring a mouse.
//
//         if (input_pressed(INPUT_BUTTON_CONFIRM))
//         {
//             // If there is no selection system for this menu, keep the mouse as the selector. The buttons can still be activated by mouse.
//         }
//
//         return;
//     }
//
//
//     // NETWORK MENU: JOIN / ENTER IP
//
//
//     if (s->menu_mode == INTRO_MENU_NET_JOIN_IP)
//     {
//
//         // Update CONNECT button hover.
//
//         s->btn_connect.hovered =
//             point_in_button(
//                 &s->btn_connect,
//                 mx,
//                 my);
//
//
//         // Text input
//         // SDL_TEXTINPUT is consumed by input_sdl.c. Receive the resulting text through input_get_text().
//
//         char text[64];
//
//         int len = input_get_text(text, sizeof(text));
//
//         if (len > 0)
//         {
//             for (int i = 0; i < len; ++i)
//             {
//                 char c = text[i];
//
//                 if (!((c >= '0' && c <= '9') || c == '.'))  continue;
//
//                 if (s->ip_len >= (int)sizeof(s->ip_buffer) - 1) break;      // memory safety
//                 if (s->ip_len >= 15)    break;            // IPv4 textual length restriction
//
//                 s->ip_buffer[s->ip_len++] = c;
//                 s->ip_buffer[s->ip_len] = '\0';
//             }
//
//
//             // Consume the backend text even if the IP buffer had no remaining capacity.
//
//             input_text_clear();
//         }
//
//
//         // Backspace
//
//         if (input_pressed(INPUT_BUTTON_BACKSPACE))
//         {
//             if (s->ip_len > 0)
//             {
//                 --s->ip_len;
//
//                 s->ip_buffer[s->ip_len] =
//                     '\0';
//             }
//
//             return;
//         }
//
//
//         // CONNECT
//
//         bool connect_pressed =
//             input_pressed(INPUT_BUTTON_CONFIRM) || (input_pressed(INPUT_BUTTON_MOUSE_LEFT) && s->btn_connect.hovered);
//
//             if (connect_pressed)
//             {
//                 if (s->ip_len <= 0)
//                     return;
//
//                 intro_button_confirm();
//
//                 s->net =
//                 chessnet_connect(
//                     s->ip_buffer,
//                     NET_PORT);
//
//                 if (s->net)
//                 {
//                     input_text_stop();
//                     input_text_clear();
//
//                     s->menu_mode =
//                     INTRO_MENU_NET_HOST_WAIT;
//                 }
//
//                 return;
//             }
//
//         return;
//     }
// */
//
//
//     // NETWORK MENU: WAITING FOR HOST/CLIENT
//
//     if (s->menu_mode == INTRO_MENU_NET_HOST_WAIT)
//     {
//
//         // chess_network.c owns the actual connection work. Once it reports connected, leave the intro state.
//
//         if (s->net && s->net->connected)
//         {
//             s->start_requested = true;
//             self->finished = true;
//         }
//
//         return;
//     }
// }

static bool intro_is_finished(GameStateInterface* self)
{
    return self->finished;
}

static void chess_intro_on_enter(GameStateInterface *self)
{
    (void)self;
    chess_audio_play_music_looping("beautiful_forest");
}

static void intro_on_exit(GameStateInterface* self)
{
    ChessIntroState* s = (ChessIntroState*)self;

    if (!s) return;

    GameStateInterface* game = NULL;

    if (s->start_requested && !s->cancelled)
    {

        if (s->mode == INTRO_MODE_VS_COMPUTER)
        {
            game = create_chess_game_state();

            if (game != NULL)
            {
                ChessGameWrapper* w = (ChessGameWrapper*)game;

                w->ai_plays_white = (s->side == INTRO_SIDE_BLACK);
                w->ai_plays_black = (s->side == INTRO_SIDE_WHITE);

                if (s->side == INTRO_SIDE_RANDOM)
                {
                    if (rng_bool(&world_rng))
                    {
                        w->ai_plays_white = true;
                        w->ai_plays_black = false;
                    }
                    else
                    {
                        w->ai_plays_white = false;
                        w->ai_plays_black = true;
                    }
                }
            }
        }

        else if (s->mode == INTRO_MODE_VS_FRIEND && s->net != NULL) { //TODO

            bool i_am_white = s->net->is_server;  // host = white, client = black

            game = create_chess_game_state_net(s->net, i_am_white);
            s->net = NULL; // ownership moved
        }

        if (game)
        {
            push_state(s->manager, game);
        }
    }

    if (s->net)
    {   // TODO
        chessnet_close(s->net);
        s->net = NULL;
    }

    //pool_free(s);
    chess_platform_free(s);
}

//DE-BUG
// #include "kprintf.h"

GameStateInterface* create_chess_intro_state(GameStateManager* mgr)
{

    //DE-BUG
    // PoolStats before, after;
    // pool_get_stats(&before);
    //DE-BUG

    // ChessIntroState* s = (ChessIntroState*)pool_alloc(sizeof(ChessIntroState));
    ChessIntroState* s = (ChessIntroState*)chess_platform_alloc(sizeof(ChessIntroState), 16);   //TODO fix Alignment

    if (!s) return NULL;

    memset(s, 0, sizeof(ChessIntroState));

    s->manager = mgr;

    s->ignore_first_update = true;

    s->mode         = INTRO_MODE_VS_COMPUTER;
    s->time_control = INTRO_TIME_UNLIMITED;
    s->side         = INTRO_SIDE_RANDOM;
    s->menu_mode    = INTRO_MENU_MAIN;
    s->net          = NULL; // TODO

    s->ip_buffer[0] = '\0';
    s->ip_len = 0;
    s->entering_ip = false;

    int x = LEFT_X;
    int y = TOP_Y + 10;

    // Game mode
    s->btn_vs_ai       = MAKE_BUTTON(x, y + LABEL_OFFSET, "Play vs Clanker");
    s->btn_vs_friend   = MAKE_BUTTON(x, y + LABEL_OFFSET + BTN_H + BTN_SP, "Play vs Friend");

    // Time control
    int y2 = y + SECTION_SP;
    s->btn_time_unlimited = MAKE_BUTTON(x, y2 + LABEL_OFFSET, "Unlimited Time");
    s->btn_time_standard  = MAKE_BUTTON(x, y2 + LABEL_OFFSET + BTN_H + BTN_SP, "Standard Chess");

    // Side selection
    int y3 = y2 + SECTION_SP;
    s->btn_side_random = MAKE_BUTTON(x, y3 + LABEL_OFFSET, "Random Side");
    s->btn_side_white  = MAKE_BUTTON(x, y3 + LABEL_OFFSET + BTN_H + BTN_SP, "Play White");
    s->btn_side_black  = MAKE_BUTTON(x, y3 + LABEL_OFFSET + 2*(BTN_H + BTN_SP), "Play Black");

    // Start button
    int y4 = y3 + SECTION_SP + BTN_H + BTN_SP;
    s->btn_start = MAKE_BUTTON(x, y4 + LABEL_OFFSET - 10, "Start Game");

    // Multiplayer buttons (used in NET_SELECT menu)
    int y_net = TOP_Y + 80;
    s->btn_host_game = MAKE_BUTTON(x, y_net, "Host Game");
    s->btn_join_game = MAKE_BUTTON(x, y_net + BTN_H + BTN_SP, "Join Game");

    int y_ip = y_net + 2*(BTN_H + BTN_SP) + 40;
    s->btn_connect = MAKE_BUTTON(x, y_ip, "Connect");

    s->base.type         = STATE_START_MENU;
    s->base.render       = render;
    s->base.update       = update;
    s->base.on_enter     = chess_intro_on_enter;
    s->base.on_exit      = intro_on_exit;
    s->base.is_finished  = intro_is_finished;
    s->base.finished     = false;

    //DE-BUG
    // pool_get_stats(&after);
    // kprintf("CHESS mem Intro: %u bytes\n", (uint32_t)(after.allocated_bytes - before.allocated_bytes));
    //NOTE: CHESS mem Intro: 400 bytes
    //DE-BUG

    return (GameStateInterface*)s;
}

