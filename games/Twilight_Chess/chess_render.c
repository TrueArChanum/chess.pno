
//  chess_render.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_render.h"
#include "chess_renderer.h"
#include "config.h"
#include "input.h"
#include "renderer_assets.h"
#include "chess_game.h"
#include "ChessGameState.h"


static void draw_board_tiles(const ChessGameWrapper* w)
{
    renderer_draw_chessboard(
        w->offset_x,
        w->offset_y,
        TILE_SIZE,
        (RendererColor){255, 255, 255, 255},
        (RendererColor){255, 255, 255, 255}
    );
}

static RendererSpriteId piece_sprite_id(const ChessPiece* p)
{
    if (p->color == CHESS_WHITE) {
        switch (p->type) {
            case PIECE_KING:
                return RENDERER_SPRITE_WHITE_KING;

            case PIECE_QUEEN:
                return RENDERER_SPRITE_WHITE_QUEEN;

            case PIECE_ROOK:
                return piece_is_kings_side(p)
                    ? RENDERER_SPRITE_WHITE_ROOK_K
                    : RENDERER_SPRITE_WHITE_ROOK_Q;

            case PIECE_BISHOP:
                return piece_is_kings_side(p)
                    ? RENDERER_SPRITE_WHITE_BISHOP_K
                    : RENDERER_SPRITE_WHITE_BISHOP_Q;

            case PIECE_KNIGHT:
                return piece_is_kings_side(p)
                    ? RENDERER_SPRITE_WHITE_KNIGHT_K
                    : RENDERER_SPRITE_WHITE_KNIGHT_Q;

            case PIECE_PAWN:
                return RENDERER_SPRITE_WHITE_PAWN;

            default:
                return RENDERER_SPRITE_NONE;
        }
    }

    switch (p->type) {
        case PIECE_KING:
            return RENDERER_SPRITE_BLACK_KING;

        case PIECE_QUEEN:
            return RENDERER_SPRITE_BLACK_QUEEN;

        case PIECE_ROOK:
            return piece_is_kings_side(p)
                ? RENDERER_SPRITE_BLACK_ROOK_K
                : RENDERER_SPRITE_BLACK_ROOK_Q;

        case PIECE_BISHOP:
            return piece_is_kings_side(p)
                ? RENDERER_SPRITE_BLACK_BISHOP_K
                : RENDERER_SPRITE_BLACK_BISHOP_Q;

        case PIECE_KNIGHT:
            return piece_is_kings_side(p)
                ? RENDERER_SPRITE_BLACK_KNIGHT_K
                : RENDERER_SPRITE_BLACK_KNIGHT_Q;

        case PIECE_PAWN:
            return RENDERER_SPRITE_BLACK_PAWN;

        default:
            return RENDERER_SPRITE_NONE;
    }
}

static void draw_piece(const ChessGameWrapper* w,
                       const ChessPiece* p,
                       const ChessPieceVisual* v,
                       int board_x,
                       int board_y)
{
    (void)board_x;
    (void)board_y;

    if (!w || !p || p->type == PIECE_NONE || !v)
        return;

    RendererSpriteId sprite = piece_sprite_id(p);

    if (sprite == RENDERER_SPRITE_NONE)
        return;

    int base_frame = 0;
    RendererFlip flip = RENDERER_FLIP_NONE;

    switch (v->direction) {
        case DIR_DOWN:
            base_frame = 0;
            break;

        case DIR_LEFT:
            base_frame = 2;
            break;

        case DIR_RIGHT:
            base_frame = 2;
            flip = RENDERER_FLIP_HORIZONTAL;
            break;

        case DIR_UP:
            base_frame = 4;
            break;

        default:
            base_frame = 0;
            break;
    }

    int frame = base_frame + v->current_frame;

    int x = w->offset_x + v->render_x;
    int y = w->offset_y + v->render_y;

    renderer_draw_sprite(
        RENDERER_LAYER_SPRITE,
        sprite,
        frame,
        x,
        y,
        flip,
        (RendererColor){255, 255, 255, 255}
    );
}

static void draw_pieces(const ChessGame* game, const ChessGameWrapper* w)
{
    (void)game;

    int ax = -1, ay = -1;
    ChessPiece*       active_logic  = NULL;
    const ChessPieceVisual* active_visual = NULL;

    if (w->animating_move) {
        ax = w->anim_move.from_x;
        ay = w->anim_move.from_y;
        active_logic  = chess_game_get_piece_ptr(w->game, ax, ay);
        active_visual = &w->visuals[ay][ax];
    } else if (chess_game_get_selection(w->game, &ax, &ay)) {
        active_logic  = chess_game_get_piece_ptr(w->game, ax, ay);
        active_visual = &w->visuals[ay][ax];
    }

    // Draw non-active pieces
    for (int y = 0; y < 8; y++) {
        for (int x = 0; x < 8; x++) {
            if (x == ax && y == ay) continue;

            ChessPiece*       p_logic  = chess_game_get_piece_ptr(w->game, x, y);
            const ChessPieceVisual* p_visual = &w->visuals[y][x];

            if (!p_logic || p_logic->type == PIECE_NONE) continue;

            draw_piece(w, p_logic, p_visual, x, y);
        }
    }

    // Draw active piece last
    if (active_logic && active_visual && active_logic->type != PIECE_NONE) {
        draw_piece(w, active_logic, active_visual, ax, ay);
    }
}

static void draw_frame_background(const ChessGameWrapper* w)
{
    int board_px = 8 * TILE_SIZE;

    int fm = 12;
    int ex = 1;

    RendererColor frame_col   = {120, 72, 32, 255};
    RendererColor bevel_light = {180,130, 80, 255};
    RendererColor bevel_dark  = {70, 40, 20, 255};

    int x = w->offset_x;
    int y = w->offset_y;

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x - fm - ex,
        y - fm - ex,
        board_px + (fm + ex) * 2,
        fm + ex,
        frame_col
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x - fm - ex,
        y + board_px,
        board_px + (fm + ex) * 2,
        fm + ex,
        frame_col
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x - fm - ex,
        y - ex,
        fm + ex,
        board_px + ex * 2,
        frame_col
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x + board_px,
        y - ex,
        fm + ex,
        board_px + ex * 2,
        frame_col
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x - fm - ex,
        y - fm - ex,
        board_px + (fm + ex) * 2,
        2,
        bevel_light
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x - fm - ex,
        y - fm - ex,
        2,
        board_px + (fm + ex) * 2,
        bevel_light
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x - fm - ex,
        y + board_px + fm - 1,
        board_px + (fm + ex) * 2,
        2,
        bevel_dark
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        x + board_px + fm - 1,
        y - fm - ex,
        2,
        board_px + (fm + ex) * 2,
        bevel_dark
    );
}

static void draw_board_indices(const ChessGameWrapper* w)
{
    int board_px = 8 * TILE_SIZE;
    int fm = 8;

    int x0 = w->offset_x;
    int y0 = w->offset_y;

    RendererColor bevel_light = {
        180, 130, 80, 255
    };

    // Files (a-h) at bottom
    for (int x = 0; x < 8; x++) {

        char buf[2] = {(char)('a' + x), '\0'};

        int tx = x0 + x * TILE_SIZE + TILE_SIZE / 2 - 3;
        int ty = y0 + board_px + 1;

        chess_renderer_draw_text(
            RENDERER_LAYER_TEXT,
            buf,
            tx,
            ty,
            bevel_light
        );
    }

    // Ranks (1-8) on left
    for (int y = 0; y < 8; y++) {

        char buf[2] = {(char)('8' - y), '\0'};

        int tx = x0 - fm - 1;
        int ty = y0 + y * TILE_SIZE + TILE_SIZE / 2 - 5;

        chess_renderer_draw_text(
            RENDERER_LAYER_TEXT,
            buf,
            tx,
            ty,
            bevel_light
        );
    }
}

static void draw_selection(const ChessGameWrapper* w)
{
    int sx;
    int sy;

    if (!chess_game_get_selection(w->game, &sx, &sy))
        return;

    int dst_x = w->offset_x + sx * TILE_SIZE;
    int dst_y = w->offset_y + sy * TILE_SIZE;

    chess_renderer_draw_rect(
        RENDERER_LAYER_HIGHLIGHT,
        dst_x,
        dst_y,
        TILE_SIZE,
        TILE_SIZE,
        // (RendererColor){255, 255, 0, 180}
        (RendererColor){0, 255, 255, 180}
    );
}

static void draw_hover(const ChessGameWrapper* w)
{
    int x = w->hover_x;
    int y = w->hover_y;

    if (x < 0 || x >= 8 || y < 0 || y >= 8)
        return;

    int dst_x = w->offset_x + x * TILE_SIZE;
    int dst_y = w->offset_y + y * TILE_SIZE;

    chess_renderer_draw_rect(
        RENDERER_LAYER_HIGHLIGHT,
        dst_x,
        dst_y,
        TILE_SIZE,
        TILE_SIZE,
        (RendererColor){255, 255, 0, 40}
    );
}

static void draw_legal_moves(const ChessGameWrapper* w)
{
    if (w->legal_count <= 0)
        return;

    for (int i = 0; i < w->legal_count; i++) {

        int x = w->legal_moves[i].to_x;
        int y = w->legal_moves[i].to_y;

        int dst_x = w->offset_x + x * TILE_SIZE;
        int dst_y = w->offset_y + y * TILE_SIZE;

        chess_renderer_draw_rect(
            RENDERER_LAYER_HIGHLIGHT,
            dst_x,
            dst_y,
            TILE_SIZE,
            TILE_SIZE,
            (RendererColor){0, 255, 0, 120}
        );
    }
}

static void draw_ai_preview(const ChessGameWrapper* w)
{
    if (!w->ai_preview_active)
        return;

    int fx = w->ai_best_move.from_x;
    int fy = w->ai_best_move.from_y;

    int tx = w->ai_best_move.to_x;
    int ty = w->ai_best_move.to_y;

    int from_x = w->offset_x + fx * TILE_SIZE;
    int from_y = w->offset_y + fy * TILE_SIZE;

    int to_x = w->offset_x + tx * TILE_SIZE;
    int to_y = w->offset_y + ty * TILE_SIZE;

    chess_renderer_draw_rect(
        RENDERER_LAYER_HIGHLIGHT,
        from_x,
        from_y,
        TILE_SIZE,
        TILE_SIZE,
        (RendererColor){255, 255, 0, 160}
    );

    chess_renderer_draw_rect(
        RENDERER_LAYER_HIGHLIGHT,
        to_x,
        to_y,
        TILE_SIZE,
        TILE_SIZE,
        (RendererColor){255, 128, 0, 160}
    );
}

static RendererFlip renderer_flip(bool flip_h, bool flip_v)
{
    RendererFlip flip = RENDERER_FLIP_NONE;

    if (flip_h)
        flip = (RendererFlip)(flip | RENDERER_FLIP_HORIZONTAL);

    if (flip_v)
        flip = (RendererFlip)(flip | RENDERER_FLIP_VERTICAL);

    return flip;
}


static void draw_arrow_frame(const ChessGameWrapper* w,
                             int frame_index,
                             float dst_x,
                             float dst_y,
                             bool flip_h,
                             bool flip_v)
{
    (void)w;

    renderer_draw_sprite(
        RENDERER_LAYER_EFFECT,
        RENDERER_SPRITE_ARROW,
        frame_index,
        (int)dst_x,
        (int)dst_y,
        renderer_flip(flip_h, flip_v),
        (RendererColor){255, 255, 255, 128}
    );
}

static void draw_move_arrow(const ChessGameWrapper* w)
{
    if (!w->preview_active || w->preview_step_count <= 0)
        return;

    float ts = (float)TILE_SIZE;

    {
        ChessAnimStep first = w->preview_steps[0];

        float sx = w->offset_x + first.from_x * ts;
        float sy = w->offset_y + first.from_y * ts;

        int dx = first.to_x - first.from_x;
        int dy = first.to_y - first.from_y;

        if (dx > 0) {
            draw_arrow_frame(w, 1, sx + 8, sy, false, false);
        }
        else if (dx < 0) {
            draw_arrow_frame(w, 1, sx - 8, sy, true, false);
        }
        else if (dy > 0) {
            draw_arrow_frame(w, 2, sx, sy + 8, false, false);
        }
        else if (dy < 0) {
            draw_arrow_frame(w, 2, sx, sy - 8, false, true);
        }
    }

    for (int i = 1; i < w->preview_step_count; i++) {
        ChessAnimStep s = w->preview_steps[i];

        float x0 = w->offset_x + s.from_x * ts;
        float y0 = w->offset_y + s.from_y * ts;

        bool flip_h = false;
        bool flip_v = false;

        ChessAnimStep prev = w->preview_steps[i - 1];

        int dx_prev = prev.to_x - prev.from_x;
        int dy_prev = prev.to_y - prev.from_y;

        int dx_curr = s.to_x - s.from_x;
        int dy_curr = s.to_y - s.from_y;

        bool is_turn = (dx_prev != dx_curr) || (dy_prev != dy_curr);

        if (is_turn) {
            float cx = w->offset_x + prev.to_x * ts;
            float cy = w->offset_y + prev.to_y * ts;

            if (dx_prev == 0 &&
                dy_prev > 0 &&
                dx_curr > 0 &&
                dy_curr == 0) {
                flip_h = false;
                flip_v = false;
            }
            else if (dx_prev > 0 &&
                     dy_prev == 0 &&
                     dx_curr == 0 &&
                     dy_curr > 0) {
                flip_h = true;
                flip_v = true;
            }
            else if (dx_prev == 0 &&
                     dy_prev < 0 &&
                     dx_curr > 0 &&
                     dy_curr == 0) {
                flip_h = false;
                flip_v = true;
            }
            else if (dx_prev > 0 &&
                     dy_prev == 0 &&
                     dx_curr == 0 &&
                     dy_curr < 0) {
                flip_h = true;
                flip_v = false;
            }
            else if (dx_prev == 0 &&
                     dy_prev > 0 &&
                     dx_curr < 0 &&
                     dy_curr == 0) {
                flip_h = true;
                flip_v = false;
            }
            else if (dx_prev < 0 &&
                     dy_prev == 0 &&
                     dx_curr == 0 &&
                     dy_curr > 0) {
                flip_h = false;
                flip_v = true;
            }
            else if (dx_prev == 0 &&
                     dy_prev < 0 &&
                     dx_curr < 0 &&
                     dy_curr == 0) {
                flip_h = true;
                flip_v = true;
            }
            else if (dx_prev < 0 &&
                     dy_prev == 0 &&
                     dx_curr == 0 &&
                     dy_curr < 0) {
                flip_h = false;
                flip_v = false;
            }

            draw_arrow_frame(w, 3, cx, cy, flip_h, flip_v);

            continue;
        }

        bool horizontal = (s.from_y == s.to_y);
        bool vertical   = (s.from_x == s.to_x);

        if (horizontal) {
            flip_h = (s.to_x < s.from_x);

            draw_arrow_frame(w, 1, x0, y0, flip_h, false);
        }
        else if (vertical) {
            flip_v = (s.to_y < s.from_y);

            draw_arrow_frame(w, 2, x0, y0, false, flip_v);
        }
    }

    {
        ChessAnimStep last = w->preview_steps[w->preview_step_count - 1];

        float hx = w->offset_x + last.to_x * ts;
        float hy = w->offset_y + last.to_y * ts;

        int dx = last.to_x - last.from_x;
        int dy = last.to_y - last.from_y;

        if (dx != 0) {
            bool flip_h = (dx > 0);

            draw_arrow_frame(w, 5, hx, hy, flip_h, false);
        }
        else {
            bool flip_v = (dy < 0);

            draw_arrow_frame(w, 4, hx, hy, false, flip_v);
        }
    }
}

static void draw_check_flash(const ChessGameWrapper* w)
{
    if (!w)
        return;

    if (w->check_flash_t <= 0.0f)
        return;

    float alpha = w->check_flash_t / 0.4f;

    if (alpha > 1.0f)
        alpha = 1.0f;

    chess_renderer_draw_rect(
        RENDERER_LAYER_BACKGROUND,
        0,
        0,
        renderer_get_width(),
        renderer_get_height(),
        (RendererColor){
        255,
        0,
        0,
        (uint8_t)(alpha * 180.0f)
        }
    );
}

static void chess_renderer_draw_text_shadow(
    RendererLayer layer,
    const char* text,
    int x,
    int y,
    RendererColor color)
{
    chess_renderer_draw_text(
        layer,
        text,
        x + 1,
        y + 1,
        (RendererColor){0, 0, 0, 255});

    chess_renderer_draw_text(
        layer,
        text,
        x,
        y,
        color);
}

void chess_render(const ChessGame* game, const ChessGameWrapper* w) {

    draw_check_flash(w);

    draw_frame_background(w);

    draw_board_tiles(w);  // BUG this adds like +10% CPU load?

    draw_legal_moves(w);
    draw_selection(w);
    draw_hover(w);
    draw_ai_preview(w);

    draw_move_arrow(w);

    draw_pieces(game, w);

    renderer_draw_cursor(input_mouse_x() / SCALE, input_mouse_y() / SCALE);

    draw_board_indices(w);

    //BEGIN GAME OVER TEXT
    if (w->game_over)
    {
        const char* msg =
        (w->winner == CHESS_WHITE) ? " Forces of Light emerge triumphant!" :
        (w->winner == CHESS_BLACK) ? " Forces of Darkness claim victory!" :
        "The battle ends in a stalemate...";

        chess_renderer_draw_text_shadow(
            RENDERER_LAYER_TEXT,
            msg,
            w->offset_x - 55,
            w->offset_y + 70,
            (RendererColor){255, 215, 0, 255});

        chess_renderer_draw_text_shadow(
            RENDERER_LAYER_TEXT,
            "Press <ENTER> to restart.",
            w->offset_x + 10,
            w->offset_y + 90,
            (RendererColor){255, 255, 255, 255});

        chess_renderer_draw_text_shadow(
            RENDERER_LAYER_TEXT,
            "Press <ESC> to ragequit...",
            w->offset_x + 10,
            w->offset_y + 110,
            (RendererColor){211, 211, 211, 255});
    }
    //END GAME OVER TEXT
}
