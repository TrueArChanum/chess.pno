
// chess_input.c            Converts PNO input into the game's logical buttons

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "input.h"
#include "chess_platform.h"
#include "libc_compat.h" // IWYU pragma: keep

static InputState g_input;
static bool g_initialized;
static bool g_mouse_seen;
static int g_previous_mouse_x;
static int g_previous_mouse_y;

static bool g_text_input_active;

typedef struct
{
    uint32_t key;
    InputButton button;

} ChessInputKeyMap;

static const ChessInputKeyMap g_key_map[] =
{
    { PNO_KEY_UP, INPUT_BUTTON_UP },
    { PNO_KEY_DOWN, INPUT_BUTTON_DOWN },
    { PNO_KEY_LEFT, INPUT_BUTTON_LEFT },
    { PNO_KEY_RIGHT, INPUT_BUTTON_RIGHT },
    { PNO_KEY_W, INPUT_BUTTON_W },
    { PNO_KEY_A, INPUT_BUTTON_A_KEY },
    { PNO_KEY_S, INPUT_BUTTON_S },
    { PNO_KEY_D, INPUT_BUTTON_D },
    { PNO_KEY_B, INPUT_BUTTON_B },
    { PNO_KEY_C, INPUT_BUTTON_C },
    { PNO_KEY_X, INPUT_BUTTON_X },
    { PNO_KEY_Y, INPUT_BUTTON_Y },
    { PNO_KEY_Z, INPUT_BUTTON_Z },
    { PNO_KEY_ENTER, INPUT_BUTTON_ENTER },
    { PNO_KEY_SPACE, INPUT_BUTTON_SPACE },
    { PNO_KEY_ESCAPE, INPUT_BUTTON_ESCAPE },
    { PNO_KEY_BACKSPACE, INPUT_BUTTON_BACKSPACE },
    { PNO_KEY_F1, INPUT_BUTTON_F1 },
    { PNO_KEY_F2, INPUT_BUTTON_F2 },
    { PNO_KEY_F3, INPUT_BUTTON_F3 },
    { PNO_KEY_F4, INPUT_BUTTON_F4 },
    { PNO_KEY_F5, INPUT_BUTTON_F5 },
    { PNO_KEY_F6, INPUT_BUTTON_F6 },
    { PNO_KEY_F7, INPUT_BUTTON_F7 },
    { PNO_KEY_F8, INPUT_BUTTON_F8 },
    { PNO_KEY_F9, INPUT_BUTTON_F9 },
    { PNO_KEY_0, INPUT_BUTTON_0 },
    { PNO_KEY_1, INPUT_BUTTON_1 },
    { PNO_KEY_2, INPUT_BUTTON_2 },
    { PNO_KEY_3, INPUT_BUTTON_3 },
    { PNO_KEY_4, INPUT_BUTTON_4 },
    { PNO_KEY_5, INPUT_BUTTON_5 },
    { PNO_KEY_6, INPUT_BUTTON_6 },
    { PNO_KEY_7, INPUT_BUTTON_7 },
    { PNO_KEY_8, INPUT_BUTTON_8 },
    { PNO_KEY_9, INPUT_BUTTON_9 }
};

static void input_sample_key(InputButton button, uint32_t key)
{
    InputButtonState *state = &g_input.buttons[button];

    state->down = chess_platform_key_down(key);
    state->pressed = chess_platform_key_pressed(key);
    state->released = chess_platform_key_released(key);
}

static void input_merge_key(InputButton button, uint32_t key)
{
    InputButtonState *state = &g_input.buttons[button];

    state->down |= chess_platform_key_down(key);
    state->pressed |= chess_platform_key_pressed(key);
    state->released |= chess_platform_key_released(key);
}

bool input_init(void)
{
    memset(&g_input, 0, sizeof(g_input));
    g_previous_mouse_x = 0;
    g_previous_mouse_y = 0;
    g_mouse_seen = false;
    g_initialized = true;
    g_text_input_active = false;
    return true;
}

void input_shutdown(void)
{
    memset(&g_input, 0, sizeof(g_input));
    g_initialized = false;
    g_mouse_seen = false;
    g_text_input_active = false;
}

void input_update(void)
{
    uint32_t i;
    int mx;
    int my;

    if (!g_initialized) return;

    memset(g_input.buttons, 0, sizeof(g_input.buttons));

    for (i = 0; i < sizeof(g_key_map) / sizeof(g_key_map[0]); ++i)
        input_sample_key(g_key_map[i].button, g_key_map[i].key);

    input_merge_key(INPUT_BUTTON_CONFIRM, PNO_KEY_ENTER);
    input_merge_key(INPUT_BUTTON_CANCEL, PNO_KEY_ESCAPE);

    mx = chess_platform_mouse_x();
    my = chess_platform_mouse_y();

    g_input.mouse.x = mx;
    g_input.mouse.y = my;
    g_input.mouse.dx = mx - g_previous_mouse_x;
    g_input.mouse.dy = my - g_previous_mouse_y;

    g_input.mouse.left = chess_platform_mouse_down(CHESS_POINTER_LEFT);
    g_input.mouse.right = chess_platform_mouse_down(CHESS_POINTER_RIGHT);
    g_input.mouse.middle = chess_platform_mouse_down(CHESS_POINTER_MIDDLE);

    g_input.buttons[INPUT_BUTTON_MOUSE_LEFT].down = g_input.mouse.left;
    g_input.buttons[INPUT_BUTTON_MOUSE_LEFT].pressed = chess_platform_mouse_pressed(CHESS_POINTER_LEFT);
    g_input.buttons[INPUT_BUTTON_MOUSE_LEFT].released = chess_platform_mouse_released(CHESS_POINTER_LEFT);

    g_input.buttons[INPUT_BUTTON_MOUSE_RIGHT].down = g_input.mouse.right;
    g_input.buttons[INPUT_BUTTON_MOUSE_RIGHT].pressed = chess_platform_mouse_pressed(CHESS_POINTER_RIGHT);
    g_input.buttons[INPUT_BUTTON_MOUSE_RIGHT].released = chess_platform_mouse_released(CHESS_POINTER_RIGHT);

    g_input.buttons[INPUT_BUTTON_MOUSE_MIDDLE].down = g_input.mouse.middle;
    g_input.buttons[INPUT_BUTTON_MOUSE_MIDDLE].pressed = chess_platform_mouse_pressed(CHESS_POINTER_MIDDLE);
    g_input.buttons[INPUT_BUTTON_MOUSE_MIDDLE].released = chess_platform_mouse_released(CHESS_POINTER_MIDDLE);

    if (g_input.mouse.dx != 0 || g_input.mouse.dy != 0 || g_input.mouse.left || g_input.mouse.right || g_input.mouse.middle)
        g_mouse_seen = true;

    g_input.mouse.present = g_mouse_seen;

    g_previous_mouse_x = mx;
    g_previous_mouse_y = my;
}

const InputState *input_get_state(void)
{
    return &g_input;
}

bool input_down(InputButton button)
{
    return button >= 0 && button < INPUT_BUTTON_COUNT && g_input.buttons[button].down;
}

bool input_pressed(InputButton button)
{
    return button >= 0 && button < INPUT_BUTTON_COUNT && g_input.buttons[button].pressed;
}

bool input_released(InputButton button)
{
    return button >= 0 && button < INPUT_BUTTON_COUNT && g_input.buttons[button].released;
}

bool input_repeated(InputButton button)
{
    (void)button;
    return false;
}

InputDirection input_direction(void)
{
    bool up = input_down(INPUT_BUTTON_UP);
    bool down = input_down(INPUT_BUTTON_DOWN);
    bool left = input_down(INPUT_BUTTON_LEFT);
    bool right = input_down(INPUT_BUTTON_RIGHT);

    if (up && left) return INPUT_DIRECTION_UP_LEFT;
    if (up && right) return INPUT_DIRECTION_UP_RIGHT;
    if (down && left) return INPUT_DIRECTION_DOWN_LEFT;
    if (down && right) return INPUT_DIRECTION_DOWN_RIGHT;
    if (up) return INPUT_DIRECTION_UP;
    if (down) return INPUT_DIRECTION_DOWN;
    if (left) return INPUT_DIRECTION_LEFT;
    if (right) return INPUT_DIRECTION_RIGHT;

    return INPUT_DIRECTION_NONE;
}

int input_mouse_x(void)         { return g_input.mouse.x; }
int input_mouse_y(void)         { return g_input.mouse.y; }
int input_mouse_dx(void)        { return g_input.mouse.dx; }
int input_mouse_dy(void)        { return g_input.mouse.dy; }
bool input_mouse_left(void)     { return g_input.mouse.left; }
bool input_mouse_middle(void)   { return g_input.mouse.middle; }
bool input_mouse_right(void)    { return g_input.mouse.right; }
bool input_mouse_present(void)  { return g_input.mouse.present; }

// PNO_EVENT_TEXT.code contains a Unicode code point. FEN uses ASCII, so accept printable ASCII only.
static void input_pno_append_char(char c)
{
    size_t capacity = sizeof(g_input.text);
    size_t len;

    if (!g_initialized || !g_text_input_active)
        return;

    if (g_input.text_length < 0)
        return;

    len = (size_t)g_input.text_length;

    if (len >= capacity - 1u)
        return;

    g_input.text[len] = c;
    g_input.text[len + 1u] = '\0';

    g_input.text_length++;
}

void input_pno_text_event(uint32_t codepoint)
{
    if (!g_initialized || !g_text_input_active)
        return;

    // FEN is ASCII.
    if (codepoint < 0x20u || codepoint > 0x7Eu)
        return;

    input_pno_append_char((char)codepoint);
}

void input_text_clear(void)
{
    if (!g_initialized)
        return;

    memset(g_input.text, 0, sizeof(g_input.text));
    g_input.text_length = 0;
}

void input_text_start(void)
{
    if (!g_initialized)
        return;

    g_text_input_active = true;
}

void input_text_stop(void)
{
    g_text_input_active = false;
}

int input_get_text(char *out, int out_size)
{
    int count;

    if (out == NULL || out_size <= 0)
        return 0;

    count = g_input.text_length;

    if (count < 0)
        count = 0;

    if (count >= out_size)
        count = out_size - 1;

    if (count > 0)
        memcpy(out, g_input.text, (size_t)count);

    out[count] = '\0';

    return count;
}

bool input_quit_requested(void)
{
    return chess_platform_quit_requested();
}
