
//  ChessGameState.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "ChessGameState.h"

#include "chess_audio.h"
#include "chess_game.h"
#include "chess_platform.h"
#include "chess_render.h"
#include "config.h"
#include <stdint.h>
#include "frame_time.h"
#include "input.h"
#include "chess_renderer.h"
#include "math_utils.h"

#include "../../libc_compat.h" // IWYU pragma: keep


enum { CHESS_IDLE_DURATION = 500 };
enum { CHESS_MOVE_DURATION = 250 };

// Helpers
static void build_anim_steps_for_move(ChessGameWrapper* w, const ChessMove* m)
{
    w->anim_step_count = 0;
    w->anim_step_index = 0;

    int fx = m->from_x;
    int fy = m->from_y;
    int tx = m->to_x;
    int ty = m->to_y;

    int dx = tx - fx;
    int dy = ty - fy;

    int step_x = (dx > 0) - (dx < 0);
    int step_y = (dy > 0) - (dy < 0);

    int adx = dx >= 0 ? dx : -dx;

    // 0) KNIGHT SPECIAL CASE — two straight segments
    ChessPiece* p = chess_game_get_piece_ptr(w->game, fx, fy);

    if (p && p->type == PIECE_KNIGHT) {

        // Knight always moves 2 in one axis, 1 in the other
        // Determine which axis is the "1-step" axis
        if (int_abs(dx) == 1 && int_abs(dy) == 2) {
            // First move horizontally by 1
            ChessAnimStep* s1 = &w->anim_steps[w->anim_step_count++];
            s1->from_x = fx;
            s1->from_y = fy;
            s1->to_x   = fx + (dx > 0 ? 1 : -1);
            s1->to_y   = fy;

            // Then move vertically by 2
            ChessAnimStep* s2 = &w->anim_steps[w->anim_step_count++];
            s2->from_x = s1->to_x;
            s2->from_y = s1->to_y;
            s2->to_x   = s1->to_x;
            s2->to_y   = fy + (dy > 0 ? 2 : -2);
        }
        else if (int_abs(dx) == 2 && int_abs(dy) == 1) {
            // First move vertically by 1
            ChessAnimStep* s1 = &w->anim_steps[w->anim_step_count++];
            s1->from_x = fx;
            s1->from_y = fy;
            s1->to_x   = fx;
            s1->to_y   = fy + (dy > 0 ? 1 : -1);

            // Then move horizontally by 2
            ChessAnimStep* s2 = &w->anim_steps[w->anim_step_count++];
            s2->from_x = s1->to_x;
            s2->from_y = s1->to_y;
            s2->to_x   = fx + (dx > 0 ? 2 : -2);
            s2->to_y   = s1->to_y;
        }

        return;
    }

    // 1) Straight move (rook, queen, king, pawn)
    if (dx == 0 || dy == 0) {
        ChessAnimStep* s = &w->anim_steps[w->anim_step_count++];
        s->from_x = fx;
        s->from_y = fy;
        s->to_x   = tx;
        s->to_y   = ty;
        return;
    }

    // 2) Diagonal zig‑zag (bishop, queen diagonal, pawn capture)
    int steps = adx; // bishop moves always satisfy adx == ady
    int cx = fx;
    int cy = fy;

    for (int i = 0; i < steps; ++i) {

        // Horizontal step
        ChessAnimStep* h = &w->anim_steps[w->anim_step_count++];
        h->from_x = cx;
        h->from_y = cy;
        h->to_x   = cx + step_x;
        h->to_y   = cy;
        cx = h->to_x;
        cy = h->to_y;

        // Vertical step
        ChessAnimStep* v = &w->anim_steps[w->anim_step_count++];
        v->from_x = cx;
        v->from_y = cy;
        v->to_x   = cx;
        v->to_y   = cy + step_y;
        cx = v->to_x;
        cy = v->to_y;
    }

    // 3) Safety: ensure final matches target
    if ((cx != tx || cy != ty) &&
        w->anim_step_count < (int)(sizeof(w->anim_steps) / sizeof(w->anim_steps[0])))
    {
        ChessAnimStep* s = &w->anim_steps[w->anim_step_count++];
        s->from_x = cx;
        s->from_y = cy;
        s->to_x   = tx;
        s->to_y   = ty;
    }
}

static void chess_start_move_animation(ChessGameWrapper* w, const ChessMove* m, bool is_ai_move)
{
    w->animating_move  = true;
    w->anim_move_is_ai = is_ai_move;
    w->anim_move       = *m;

    build_anim_steps_for_move(w, m);

    w->anim_step_index = 0;

    ChessPiece*       p_logic = chess_game_get_piece_ptr(w->game, m->from_x, m->from_y);
    ChessPieceVisual* v       = &w->visuals[m->from_y][m->from_x];

    if (!p_logic || p_logic->type == PIECE_NONE) return;

    v->render_x = m->from_x * TILE_SIZE;
    v->render_y = m->from_y * TILE_SIZE;
    v->start_x  = v->render_x;
    v->start_y  = v->render_y;
    v->target_x = v->render_x;
    v->target_y = v->render_y;
    v->move_t   = 1.0f;
    v->move_duration = 0.18f;
    v->is_moving     = false;
}

// Internal helpers
static const char* assign_display_name(ChessPieceType t, ChessColor c, bool ks)
{

    // WHITE
    if (c == CHESS_WHITE) {

        if (t == PIECE_KING)   return "King of Guardiana";
        if (t == PIECE_QUEEN)  return "Queen of Guardiana";

        if (t == PIECE_ROOK)   return ks ? "Adam"           : "Guntz";
        if (t == PIECE_BISHOP) return ks ? "Torasu"         : "Lowe";
        if (t == PIECE_KNIGHT) return ks ? "Earnest"        : "Pelle";

        if (t == PIECE_PAWN)   return "Foot Soldier";
    }

    // BLACK
    if (c == CHESS_BLACK) {

        if (t == PIECE_KING)   return "Darksol";
        if (t == PIECE_QUEEN)  return "Mishaela";

        if (t == PIECE_ROOK)   return ks ? "Torch Eye"        : "Artillery";
        if (t == PIECE_BISHOP) return ks ? "Dark Priest"      : "High Priest";
        if (t == PIECE_KNIGHT) return ks ? "Durahan"          : "Rune Knight";

        if (t == PIECE_PAWN)   return "Dark Dwarf";
    }

    return "Unknown Unit";
}

static void chess_sync_piece_render_positions(ChessGameWrapper* w)
{

    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {

            ChessPiece*       logic = chess_game_get_piece_ptr(w->game, x, y);
            ChessPieceVisual* vis   = &w->visuals[y][x];

            if (!logic || logic->type == PIECE_NONE) {
                memset(vis, 0, sizeof(*vis));
                continue;
            }

            const char* new_name = assign_display_name(logic->type, logic->color, piece_is_kings_side(logic));

            if (!vis->idle_phase_initialized || vis->display_name != new_name)
            {
                vis->anim_offset = rng_range(&w->rng, 500u);

                vis->current_frame = 0;
                vis->frame_duration = 0;

                vis->last_frame_time =
                g_frame_time.ticks - vis->anim_offset;

                vis->idle_phase_initialized = true;
            }

            vis->display_name = new_name;

            vis->render_x = x * TILE_SIZE;
            vis->render_y = y * TILE_SIZE;

            vis->start_x = vis->render_x;
            vis->start_y = vis->render_y;

            vis->target_x = vis->render_x;
            vis->target_y = vis->render_y;

            vis->move_t = 1.0f;
            vis->move_duration = 0.2f;
            vis->is_moving = false;
            vis->direction = DIR_DOWN;
        }
    }
}

static bool chess_advance_move_animation(ChessGameWrapper* w, float dt)
{
    if (!w->animating_move) return false;

    if (w->anim_step_index >= w->anim_step_count)
    {
        w->animating_move = false;
        return false;
    }

    ChessAnimStep* step = &w->anim_steps[w->anim_step_index];

    ChessPiece*       p_logic = chess_game_get_piece_ptr(w->game, w->anim_move.from_x, w->anim_move.from_y);
    ChessPieceVisual* v       = &w->visuals[w->anim_move.from_y][w->anim_move.from_x];

    if (!p_logic || p_logic->type == PIECE_NONE)
    {
        chess_game_apply_move(w->game, &w->anim_move);
        chess_sync_piece_render_positions(w);
        w->animating_move = false;
        return true;
    }

    if (!v->is_moving)
    {
        v->start_x = v->render_x;
        v->start_y = v->render_y;
        v->target_x = step->to_x * TILE_SIZE;
        v->target_y = step->to_y * TILE_SIZE;
        v->move_t = 0.0f;
        v->move_duration = 0.18f;
        v->is_moving = true;

        int dx = step->to_x - step->from_x;
        int dy = step->to_y - step->from_y;
        if (dx > 0)      v->direction = DIR_RIGHT;
        else if (dx < 0) v->direction = DIR_LEFT;
        else if (dy > 0) v->direction = DIR_DOWN;
        else if (dy < 0) v->direction = DIR_UP;
    }

    v->move_t += dt / v->move_duration;
    if (v->move_t > 1.0f) v->move_t = 1.0f;

    v->render_x = lerp(v->start_x, v->target_x, v->move_t);
    v->render_y = lerp(v->start_y, v->target_y, v->move_t);

    if (v->move_t >= 1.0f)
    {
        v->is_moving = false;
        w->anim_step_index++;

        if (w->anim_step_index >= w->anim_step_count)
        {
            chess_game_apply_move(w->game, &w->anim_move);
            chess_sync_piece_render_positions(w);
            w->animating_move = false;
            return true;
        }
    }

    return false;
}

// for Arrow
static void chess_build_preview_path(ChessGameWrapper* w, const ChessMove* m)
{
    w->preview_step_count = 0;
    w->preview_active = false;

    int fx = m->from_x;
    int fy = m->from_y;
    int tx = m->to_x;
    int ty = m->to_y;

    int dx = tx - fx;
    int dy = ty - fy;

    int step_x = (dx > 0) - (dx < 0);
    int step_y = (dy > 0) - (dy < 0);

    ChessPiece* p = chess_game_get_piece_ptr(w->game, fx, fy);

    // 1) KNIGHT > tile-by-tile L-shape (always 3 steps)
    if (p && p->type == PIECE_KNIGHT)
    {
        int cx = fx;
        int cy = fy;

        // Case A: 1 in x, 2 in y
        if (int_abs(dx) == 1 && int_abs(dy) == 2)
        {
            int mid_x = fx + step_x;
            int mid_y = fy;

            // Step 1: origin → mid_x,fy
            w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = mid_x, .to_y = mid_y};

            cx = mid_x;
            cy = mid_y;

            // Step 2: mid → mid + 1 tile toward final y
            int mid2_y = cy + (dy > 0 ? 1 : -1);

            w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = cx, .to_y = mid2_y};

            cy = mid2_y;

            // Step 3: mid2 → final
            w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = tx, .to_y = ty};
        }
        // Case B: 2 in x, 1 in y
        else if (int_abs(dx) == 2 && int_abs(dy) == 1)
        {
            int mid_x = fx;
            int mid_y = fy + step_y;

            // Step 1: origin → fx,mid_y
            w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = mid_x, .to_y = mid_y};

            cx = mid_x;
            cy = mid_y;

            // Step 2: mid → mid + 1 tile toward final x
            int mid2_x = cx + (dx > 0 ? 1 : -1);

            w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = mid2_x, .to_y = cy};

            cx = mid2_x;

            // Step 3: mid2 → final
            w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = tx, .to_y = ty};
        }

        w->preview_active = (w->preview_step_count > 0);
        return;
    }

    // 2) STRAIGHT LINES — rook, queen, king, pawn (tile-by-tile)
    if (dx == 0 || dy == 0) {
        int cx = fx;
        int cy = fy;

        while ((cx != tx || cy != ty) && w->preview_step_count < (int)(sizeof(w->preview_steps) / sizeof(w->preview_steps[0])))
        {

            int nx = cx + step_x;
        int ny = cy + step_y;

        w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = nx, .to_y = ny};

        cx = nx;
        cy = ny;
        }

        w->preview_active = (w->preview_step_count > 0);
        return;
    }

    // 3) DIAGONAL — bishop, queen diag, pawn capture (zig-zag)
    int adx = dx >= 0 ? dx : -dx;
    int steps = adx; // bishop moves always satisfy |dx| == |dy|
    int cx = fx;
    int cy = fy;

    for (int i = 0; i < steps && w->preview_step_count + 2 <= (int)(sizeof(w->preview_steps) / sizeof(w->preview_steps[0])); ++i)
    {

        // Horizontal step
        int nx = cx + step_x;
        int ny = cy;

        w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = nx, .to_y = ny};

        cx = nx;
        cy = ny;

        // Vertical step
        nx = cx;
        ny = cy + step_y;

        w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = nx, .to_y = ny};

        cx = nx;
        cy = ny;
    }

    // Safety: ensure final matches target
    if ((cx != tx || cy != ty) && w->preview_step_count < (int)(sizeof(w->preview_steps) / sizeof(w->preview_steps[0])))
    {
        w->preview_steps[w->preview_step_count++] = (ChessAnimStep){.from_x = cx, .from_y = cy, .to_x = tx, .to_y = ty};
    }
        w->preview_active = (w->preview_step_count > 0);
}

// AI difficulty
static const char* DIFF_NAMES[] =
{                               // Actual search depth
    "Electronic Computer",      // 1
    "Optronic Computer",        // 2
    "Positronic Computer",      // 3
    "Cybertronic Computer",     // 4
    "Moleculartronic Computer", // 5
    "Quantumtronic Computer",   // 6
    "Singularitronic Computer"  // 7    ❤️‍🔥 💻 🔥
};

#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))
static const size_t DIFF_COUNT = ARRAY_SIZE(DIFF_NAMES);

static void chess_ai_compute_move(ChessGameWrapper* w)
{
    if (!w || !w->game || !w->ai)   return;

    w->ai_move_ready = false;

    // Clone the current position. Because the AI is synchronous, the real game cannot change while this function is running.
    ChessGame* ai_game = chess_game_clone_for_search(w->game);

    if (!ai_game)
    {
        w->ai_thinking = false;
        return;
    }

    // Freeze the search to the turn that triggered it.
    chess_game_force_turn(ai_game, w->ai_expected_turn);

    ChessMove best;

    if (chess_ai_find_best_move(w->ai, ai_game, &best))
    {
        w->ai_best_move = best;
        w->ai_move_ready = true;
    }

    chess_game_destroy(ai_game);

    w->ai_thinking = false;
}

#define GLYPH_WIDTH 8
static void wrap_fen_text(const char* src,
                          char out_lines[8][256],
                          int max_width_px,
                          int* out_count) {

    const int char_px = GLYPH_WIDTH; // approximate glyph width
    int max_chars = max_width_px / char_px;
    if (max_chars <= 0) max_chars = 1;

    int len = (int)strlen(src);
    int line = 0;
    int pos = 0;

    while (pos < len && line < 8)
    {
        int remaining = len - pos;
        int take = remaining < max_chars ? remaining : max_chars;

        memcpy(out_lines[line], src + pos, take);
        out_lines[line][take] = '\0';

        pos += take;
        line++;
    }

    *out_count = line;
}

static void safe_strcpy_trunc(char* dst, size_t dst_size, const char* src)
{
    size_t i;

    if (!dst || dst_size == 0)  return;

    if (!src)
    {
        dst[0] = '\0';
        return;
    }

    i = 0;

    while (i + 1 < dst_size && src[i] != '\0')
    {
        dst[i] = src[i];
        i++;
    }

    dst[i] = '\0';
}

static void wrap_chess_text(
    const char* src,
    char out_lines[16][256],
    int max_width_px,
    int* out_count)
{
    const int char_px = GLYPH_WIDTH;

    int max_chars;
    int line_count = 0;

    char line[256];
    int line_len = 0;

    const char* p;

    if (!out_count)         return;

    *out_count = 0;

    if (!src || !out_lines) return;

    // Convert pixel width to character width.
    max_chars = max_width_px / char_px;

    if (max_chars <= 4)
        max_chars = 4;

    // Keep the output buffer safe. out_lines[][256] means the maximum useful line length is 255 characters plus '\0'.
    if (max_chars > 255)
        max_chars = 255;

    line[0] = '\0';

    p = src;

    while (*p != '\0' && line_count < 16)
    {

        const char* word_start;
        int word_len = 0;

        // Skip spaces.
        while (*p == ' ')
            p++;

        if (*p == '\0')
            break;

        // Find end of word. No strtok(), no libc state.
        word_start = p;

        while (*p != '\0' && *p != ' ')
        {
            p++;
            word_len++;
        }

        // Normal word fits on the current line.
        if (line_len == 0)
        {

            if (word_len <= max_chars)
            {

                memcpy(line, word_start, (size_t)word_len);

                line[word_len] = '\0';
                line_len = word_len;
            }

            // Word itself is longer than the line. Break it across lines.
            else {

                int remaining = word_len;
                const char* chunk = word_start;

                while (remaining > 0 && line_count < 16)
                {

                    int chunk_len = remaining;

                    if (chunk_len > max_chars)
                        chunk_len = max_chars;

                    memcpy(out_lines[line_count], chunk, (size_t)chunk_len);

                    out_lines[line_count][chunk_len] = '\0';

                    line_count++;

                    chunk += chunk_len;
                    remaining -= chunk_len;
                }

                line_len = 0;
                line[0] = '\0';
            }
        }

        // Word does not fit on current line. Flush current line, then put word on a new line.
        else {

            if (line_len + 1 + word_len <= max_chars) {

                line[line_len] = ' ';

                memcpy(line + line_len + 1, word_start, (size_t)word_len);

                line_len += 1 + word_len;
                line[line_len] = '\0';
            }
            else {

                // Flush current line first.
                safe_strcpy_trunc(out_lines[line_count], 256, line);

                line_count++;

                line[0] = '\0';
                line_len = 0;

                // Put the new word on the fresh line.
                if (line_count < 16)
                {

                    if (word_len <= max_chars)
                    {

                        memcpy(line, word_start, (size_t)word_len);

                        line[word_len] = '\0';
                        line_len = word_len;
                    }
                    else {

                        //Long word: split it.
                        int remaining = word_len;
                        const char* chunk = word_start;

                        while (remaining > 0 && line_count < 16)
                        {

                            int chunk_len = remaining;

                            if (chunk_len > max_chars)
                                chunk_len = max_chars;

                            memcpy(out_lines[line_count], chunk, (size_t)chunk_len);

                            out_lines[line_count][chunk_len] = '\0';

                            line_count++;

                            chunk += chunk_len;
                            remaining -= chunk_len;
                        }
                    }
                }
            }
        }
    }

    // Flush final partial line.
    if (line_len > 0 && line_count < 16)
    {
        safe_strcpy_trunc(out_lines[line_count], 256, line);
        line_count++;
    }

    *out_count = line_count;
}

static void chess_draw_dialog_box(ChessGameWrapper* w)
{

    char buffer[256] = {0};

    safe_strcpy_trunc(buffer, sizeof(buffer), w->dialog_text);

    // Split dialog text by newline
    char* raw_lines[8];
    int raw_count = 0;

    char* p = buffer;

    while (*p != '\0' && raw_count < 8)
    {
        raw_lines[raw_count++] = p;

        while (*p != '\0' && *p != '\n')
            p++;

        if (*p == '\n')
        {
            *p = '\0';
            p++;
        }
    }

    // Layout constants
    const int max_fen_lines = 3;
    const int line_height   = 20;

    // Extra height if FEN input is active (3 lines max)
    float extra_fen_height = w->fen_input_active ? (float)(max_fen_lines * line_height) : 0.0f;

    float box_h = 40.0f + raw_count * (float)line_height + extra_fen_height;

    // Position and size
    const int x     = 20;
    const int y     = WINDOW_HEIGHT - (int)box_h - 20;
    const int w_box = WINDOW_WIDTH - 40;
    const int h_box = (int)box_h;

    // 1) Blue background
    chess_renderer_draw_rect(
        RENDERER_LAYER_DIALOG,
        x + 2,
        y + 2,
        w_box - 4,
        h_box - 4,
        (RendererColor){0, 0, 128, 128}
    );

    // 2) Fancy 9-slice frame
    renderer_draw_dialog_frame(
        x,
        y,
        w_box,
        h_box);

    // 3) Wrapped dialog text
    int text_x = x + SUBTILE_SIZE + 4;
    int text_y = y + SUBTILE_SIZE + 4;

    int max_text_width = w_box - (SUBTILE_SIZE * 2) - 16;

    for (int i = 0; i < raw_count; i++)
    {
        char wrapped[16][256];
        int wrapped_count = 0;

        wrap_chess_text(raw_lines[i], wrapped, max_text_width, &wrapped_count);

        for (int j = 0; j < wrapped_count; j++)
        {
            chess_renderer_draw_text(RENDERER_LAYER_TEXT, wrapped[j], text_x, text_y, (RendererColor){255, 255, 255, 255});
            text_y += line_height;
        }
    }

    // 4) FEN input (wrapped, max 3 lines, no yellow "FEN:" label)
    if (w->fen_input_active)
    {

        char fen_lines[8][256];
        int fen_count = 0;

        int max_fen_width = w_box - (SUBTILE_SIZE * 2) - 16;

        wrap_fen_text(w->fen_input_buffer, fen_lines, max_fen_width, &fen_count);

        if (fen_count > max_fen_lines)
            fen_count = max_fen_lines;

        for (int i = 0; i < fen_count; i++)
        {

            chess_renderer_draw_text(RENDERER_LAYER_TEXT, fen_lines[i], text_x, text_y, (RendererColor){255, 255, 255, 255});

            text_y += line_height;
        }

        // Blinking cursor > stays on last visible line
        if ((g_frame_time.ticks / 500u) % 2u == 0u)
        {
            int cursor_x;
            int cursor_y;

            if (fen_count > 0)
            {
                const char *last = fen_lines[fen_count - 1];

                cursor_x = text_x + (int)strlen(last) * GLYPH_WIDTH;
                cursor_y = text_y - line_height;
            }
            else
            {
                cursor_x = text_x;
                cursor_y = text_y;
            }

            chess_renderer_draw_text(RENDERER_LAYER_TEXT, "_", cursor_x, cursor_y, (RendererColor){255, 255, 255, 255});
        }

        /*
        //TODO
        if ((g_frame_time.ticks / 500u) % 2u == 0u) {

            if (fen_count > 0) {
                const char* last = fen_lines[fen_count - 1];
                int last_len = (int)strlen(last);
                int cursor_x = text_x + last_len * GLYPH_WIDTH;

                chess_renderer_draw_text(RENDERER_LAYER_TEXT, "_", cursor_x,  text_y - line_height, (RendererColor){255, 255, 255, 255});
            } else {

                chess_renderer_draw_text(RENDERER_LAYER_TEXT, "_", text_x, text_y - line_height, (RendererColor){255, 255, 255, 255});
            }
        }
        */

    }

    // 5) RPG-style continue arrow ▼
    chess_renderer_draw_text(RENDERER_LAYER_TEXT, ">", x + w_box - SUBTILE_SIZE - 12, y + h_box - SUBTILE_SIZE - 16, (RendererColor){200, 200, 200, 255});
}

static const char* chess_piece_type_to_string(ChessPieceType t)
{
    switch (t)
    {
        case PIECE_KING:   return "KING";
        case PIECE_QUEEN:  return "QUEEN";
        case PIECE_ROOK:   return "ROOK";
        case PIECE_BISHOP: return "BISHOP";
        case PIECE_KNIGHT: return "KNIGHT";
        case PIECE_PAWN:   return "PAWN";
        default:           return "UNKNOWN";
    }
}

static void chess_wrapper_reset(ChessGameWrapper* w)
{
    chess_game_reset(w->game);
    chess_sync_piece_render_positions(w);

    w->game_over = false;
    w->waiting_for_ack = false;

    w->hover_x = -1;
    w->hover_y = -1;

    w->legal_count = 0;

    w->dragging = false;
    w->anim_t = 0.0f;

    w->fen_input_active = false;
    w->fen_input_len = 0;
    w->fen_input_buffer[0] = '\0';

    // Clear selection inside the chess engine
    chess_game_clear_selection(w->game);
}

static void chess_update_piece_anim(ChessPieceVisual* v, bool moving)
{
    uint32_t duration = moving ? CHESS_MOVE_DURATION : CHESS_IDLE_DURATION;
    uint32_t now = g_frame_time.ticks;

    if (duration == 0u) return;

    v->current_frame = (int)(((now + v->anim_offset) / duration) & 1u);
    v->frame_duration = duration;
    v->last_frame_time = now;
}

ChessGame* chess_state_get_game(GameStateInterface* state)
{
    ChessGameWrapper* w = (ChessGameWrapper*)state;
    return w->game;
}

bool chess_game_finished(GameStateInterface* state)
{
    ChessGameWrapper* w = (ChessGameWrapper*)state;
    return w->base.finished;
}

int  chess_state_get_hover_x(const ChessGameWrapper* w) { return w->hover_x; }
int  chess_state_get_hover_y(const ChessGameWrapper* w) { return w->hover_y; }
bool chess_state_is_dragging(const ChessGameWrapper* w) { return w->dragging; }

// Finished callback
static bool chess_is_finished(GameStateInterface* self)
{
    if (self->has_been_popped) return false;
    return self->finished;
}

// Music per turn
static void chess_update_music_for_turn(const ChessGame *game)
{
    ChessTurn t = chess_game_get_turn(game);

    if (t == TURN_WHITE)
        chess_audio_play_music_looping("true_love");
    else
        chess_audio_play_music_looping("night_of_the_streets");
}

// Input handling
static void handle_middle_click(ChessGameWrapper* w, int mx, int my)
{
    // If dialog already open, ignore further clicks
    if (w->dialog_active)           return;

    int bx = (mx - w->offset_x) / TILE_SIZE;
    int by = (my - w->offset_y) / TILE_SIZE;

    if (bx < 0 || bx >= w->board_w) return;
    if (by < 0 || by >= w->board_h) return;

    ChessPiece*       p_logic  = chess_game_get_piece_ptr(w->game, bx, by);
    ChessPieceVisual* p_visual = &w->visuals[by][bx];

    if (!p_logic || p_logic->type == PIECE_NONE)    return;

    const char* type_name = chess_piece_type_to_string(p_logic->type);
    const char* display   = p_visual->display_name ? p_visual->display_name : "Unknown Unit";

    // Build the dialog text
    snprintf(w->dialog_text, sizeof(w->dialog_text), "%s\nType: %s", display, type_name);

    // Activate dialog mode
    w->dialog_active = true;
}

static void handle_mouse_click(ChessGameWrapper* w, int mx, int my, bool left)
{

    // If game is over or a move is currently animating, ignore clicks
    if (w->game_over || w->animating_move)  return;

    ChessTurn turn = chess_game_get_turn(w->game);

    // 1) Block input if AI controls this side
    if ((turn == TURN_WHITE && w->ai_plays_white) || (turn == TURN_BLACK && w->ai_plays_black))
    {
        return;
    }

    //2) Block input if this is a network game and it's NOT our color's turn TODO
    if (w->is_network_game)
    {
        bool i_am_white = w->net_i_am_white;
        bool my_turn = (turn == TURN_WHITE && i_am_white) || (turn == TURN_BLACK && !i_am_white);

        if (!my_turn)   return;
    }

    int bx = (mx - w->offset_x) / TILE_SIZE;
    int by = (my - w->offset_y) / TILE_SIZE;

    if (bx < 0 || bx >= w->board_w) return;
    if (by < 0 || by >= w->board_h) return;

    if (left)
    {
        // NO SELECTION YET → TRY TO SELECT A PIECE
        if (!chess_game_has_selection(w->game))
        {
            if (chess_game_select_square(w->game, bx, by))
            {
                chess_audio_play("menu_open");
                w->legal_count = chess_game_get_legal_moves_for_selected(w->game, w->legal_moves);
            }
        } else {

            // SPECIAL CASE: King selected → click rook to castle
            {
                int sel_x = -1;
                int sel_y = -1;

                if (chess_game_get_selection(w->game, &sel_x, &sel_y))
                {
                    ChessPiece* sel_piece = chess_game_get_piece_ptr(w->game, sel_x, sel_y);
                    ChessPiece* clicked = chess_game_get_piece_ptr(w->game, bx, by);

                    if (sel_piece && sel_piece->type == PIECE_KING && clicked && clicked->type == PIECE_ROOK && clicked->color == sel_piece->color && sel_y == by)
                    {
                        for (int i = 0; i < w->legal_count; ++i)
                        {
                            ChessMove* m = &w->legal_moves[i];

                            // Kingside castle: rook on file 7, king moves to file 6.
                            if (m->is_castling && bx == 7 && m->to_x == 6)
                            {
                                if (w->is_network_game && w->net) //TODO
                                {
                                    NetMovePacket mp;

                                    mp.from_x = m->from_x;
                                    mp.from_y = m->from_y;
                                    mp.to_x   = m->to_x;
                                    mp.to_y   = m->to_y;

                                    chessnet_send_move(w->net, &mp);
                                }

                                chess_start_move_animation(w, m, false);
                                chess_game_clear_selection(w->game);

                                w->legal_count = 0;

                                return;
                            }

                            // Queenside castle: rook on file 0, king moves to file 2.
                            if (m->is_castling && bx == 0 && m->to_x == 2)
                            {
                                if (w->is_network_game && w->net) //TODO
                                {
                                    NetMovePacket mp;

                                    mp.from_x = m->from_x;
                                    mp.from_y = m->from_y;
                                    mp.to_x   = m->to_x;
                                    mp.to_y   = m->to_y;

                                    chessnet_send_move(w->net, &mp);

                                }

                                chess_start_move_animation(w, m, false);
                                chess_game_clear_selection(w->game);

                                w->legal_count = 0;

                                return;
                            }
                        }
                    }
                }
            }

            // PIECE IS SELECTED → TRY TO APPLY A NORMAL MOVE (ANIMATED)
            for (int i = 0; i < w->legal_count; i++)
            {

                if (w->legal_moves[i].to_x == bx && w->legal_moves[i].to_y == by)
                {
                    ChessMove* m = &w->legal_moves[i];

                    // NETWORK: send move to peer TODO
                    if (w->is_network_game && w->net)
                    {
                        NetMovePacket mp;
                        mp.from_x = m->from_x;
                        mp.from_y = m->from_y;
                        mp.to_x   = m->to_x;
                        mp.to_y   = m->to_y;
                        chessnet_send_move(w->net, &mp);
                    }

                    // Start animated move for the player
                    chess_start_move_animation(w, m, false);
                    break;
                }
            }

            // CLEAR SELECTION AFTER ATTEMPTING MOVE
            chess_game_clear_selection(w->game);
            w->legal_count = 0;
        }

    } else {
        // RIGHT CLICK → CLEAR SELECTION
        chess_game_clear_selection(w->game);
        w->legal_count = 0;
    }
}

static void update(GameStateInterface* self, uint32_t delta_ms)
{
    ChessGameWrapper* w = (ChessGameWrapper*)self;

    if (!w->game)   return;

    // Terminate the game.
    if (input_pressed(INPUT_BUTTON_ESCAPE))
    {
        w->ai_thinking = false;
        w->ai_move_ready = false;
        (void)chess_platform_request_exit();
        return;
    }

    float dt = delta_ms / 1000.0f;

    w->anim_t += dt;

    if (w->check_flash_t > 0.0f)
    {
        w->check_flash_t -= dt;

        if (w->check_flash_t < 0.0f)
            w->check_flash_t = 0.0f;
    }

    if (w->dialog_active && !w->fen_input_active) {

        bool any_input = false;

        for (int i = 0; i < INPUT_BUTTON_COUNT; ++i)
        {
            if (input_pressed((InputButton)i))
            {
                any_input = true;
                break;
            }
        }

        if (input_pressed(INPUT_BUTTON_MOUSE_LEFT) || input_pressed(INPUT_BUTTON_MOUSE_RIGHT) || input_pressed(INPUT_BUTTON_MOUSE_MIDDLE))
            any_input = true;

        if (any_input)
            w->dialog_active = false;

        // Block normal game input while dialog is displayed.
        return;
    }

    // GAME OVER / WAITING FOR ACK  Wait for ENTER/CONFIRM or ESC/CANCEL.
    if (w->waiting_for_ack)
    {
        // if (input_pressed(INPUT_BUTTON_ESCAPE))
        // {
        //     w->ai_thinking = false;
        //     w->ai_move_ready = false;
        //     (void)chess_platform_request_exit();
        //     return;
        // }

        if (input_pressed(INPUT_BUTTON_CANCEL))
        {
            w->ai_thinking = false;
            w->ai_move_ready = false;
            self->finished = true;
            return;
        }
    // if (w->waiting_for_ack)
    // {
    //     if (input_pressed(INPUT_BUTTON_ESCAPE) || input_pressed(INPUT_BUTTON_CANCEL))
    //     {
    //         w->ai_thinking = false;
    //         w->ai_move_ready = false;
    //         self->finished = true;
    //         return;
    //     }

        if (input_pressed(INPUT_BUTTON_CONFIRM) || input_pressed(INPUT_BUTTON_MOUSE_LEFT))
        {
            w->ai_thinking = false;
            w->ai_move_ready = false;
            chess_wrapper_reset(w);
            return;
        }

        return;
    }

    // if (w->waiting_for_ack) {
    //
    //     /*
    //      * Escape -> leave chess state.
    //      */
    //    if (input_pressed(INPUT_BUTTON_ESCAPE) || input_pressed(INPUT_BUTTON_CANCEL))
    //     {
    //
    //         /*
    //          * Ensure AI thread is finished before leaving state.
    //          */
    //
    //         if (w->ai_thinking) {
    //
    //             w->ai_thinking = false;
    //             w->ai_move_ready = false;
    //
    //         }
    //
    //         self->finished = true;
    //         return;
    //     }
    //
    //     /*
    //      * Confirm -> reset game.
    //      */
    //    if (input_pressed(INPUT_BUTTON_CONFIRM))
    //     {
    //         chess_wrapper_reset(w);
    //         return;
    //     }
    //
    //     /*
    //      * Nothing else is allowed while waiting for acknowledgement.
    //      */
    //     return;
    // }

    // if (w->fen_input_active) {
    //
    //     /*
    //      * Cancel FEN entry.
    //      */
    //     if (input_pressed(INPUT_BUTTON_ESCAPE) || input_pressed(INPUT_BUTTON_CANCEL))
    //     {
    //
    //         w->fen_input_active = false;
    //
    //        input_text_stop();
    //
    //         return;
    //     }
    //
    //
    //     /*
    //      * Confirm + load FEN.
    //      */
    //    if (input_pressed(INPUT_BUTTON_CONFIRM))
    //     {
    //
    //         chess_game_load_fen(
    //             w->game,
    //             w->fen_input_buffer
    //         );
    //
    //         chess_sync_piece_render_positions(w);
    //
    //         w->fen_input_active = false;
    //
    //        input_text_stop();
    //
    //         safe_strcpy_trunc(
    //             w->dialog_text,
    //             sizeof(w->dialog_text),
    //             "FEN loaded."
    //         );
    //
    //         w->dialog_active = true;
    //
    //         return;
    //     }
    //
    //
    //     /*
    //      * Backspace.
    //      */
    //    if (input_pressed(INPUT_BUTTON_BACKSPACE) && w->fen_input_len > 0)
    //     {
    //
    //         w->fen_input_len--;
    //
    //         w->fen_input_buffer[
    //             w->fen_input_len
    //         ] = '\0';
    //     }
    //
    //
    //     {
    //         char text[64];
    //
    //         int len = input_get_text(text, sizeof(text));
    //
    //             if (len > 0) {
    //                 int remaining =
    //                 (int)sizeof(w->fen_input_buffer)
    //                 - w->fen_input_len
    //                 - 1;
    //
    //                 if (remaining > 0) {
    //                     int copy_len = len;
    //
    //                     if (copy_len > remaining)
    //                         copy_len = remaining;
    //
    //                     memcpy(
    //                         w->fen_input_buffer + w->fen_input_len,
    //                         text,
    //                         (size_t)copy_len
    //                     );
    //
    //                     w->fen_input_len += copy_len;
    //
    //                     w->fen_input_buffer[w->fen_input_len] = '\0';
    //                 }
    //             }
    //             // Consume the backend text regardless of whether we had room for it.
    //             if (len > 0)
    //                 input_text_clear();
    //     }
    //
    //
    //
    //     /*
    //      * Block normal chess input while typing FEN.
    //      */
    //     return;
    // }






    if (w->fen_input_active)
    {
        char text[256];
        int len;

        /* Cancel */
        //if (input_pressed(INPUT_BUTTON_ESCAPE) || input_pressed(INPUT_BUTTON_CANCEL))
        if (input_pressed(INPUT_BUTTON_CANCEL))
        {
            w->fen_input_active = false;
            w->dialog_active = false;

            input_text_stop();
            input_text_clear();

            return;
        }

        /* Backspace */
        if (input_pressed(INPUT_BUTTON_BACKSPACE))
        {
            if (w->fen_input_len > 0)
            {
                --w->fen_input_len;

                w->fen_input_buffer[w->fen_input_len] = '\0';
            }

            return;
        }

        /*
         * Transfer incoming text.
         *
         * The platform input buffer contains newly received
         * characters. The game buffer stores the complete FEN.
         */
        len = input_get_text(text, sizeof(text));

        if (len > 0)
        {
            int capacity = (int)sizeof(w->fen_input_buffer);
            int remaining = capacity - w->fen_input_len - 1;

            if (len > remaining)
                len = remaining;

            if (len > 0)
            {
                memcpy(
                    w->fen_input_buffer + w->fen_input_len,
                    text,
                    (size_t)len
                );

                w->fen_input_len += len;

                w->fen_input_buffer[w->fen_input_len] = '\0';
            }

            input_text_clear();
        }

        /* Confirm */
        if (input_pressed(INPUT_BUTTON_CONFIRM) || input_pressed(INPUT_BUTTON_ENTER))
        {
            if (w->fen_input_len > 0)
            {
                bool loaded = chess_game_load_fen(
                    w->game,
                    w->fen_input_buffer
                );

                if (loaded)
                {
                    chess_sync_piece_render_positions(w);

                    w->legal_count = 0;
                    w->animating_move = false;
                    w->preview_active = false;
                    w->ai_thinking = false;
                    w->ai_move_ready = false;

                    chess_game_clear_selection(w->game);

                    safe_strcpy_trunc(
                        w->dialog_text,
                        sizeof(w->dialog_text),
                                      "FEN loaded."
                    );
                }
                else
                {
                    safe_strcpy_trunc(
                        w->dialog_text,
                        sizeof(w->dialog_text),
                                      "Invalid FEN."
                    );
                }

                w->dialog_active = true;
            }

            w->fen_input_active = false;

            input_text_stop();
            input_text_clear();

            return;
        }

        return;
    }



    // if (w->fen_input_active)
    // {
    //     if (input_pressed(INPUT_BUTTON_ESCAPE) || input_pressed(INPUT_BUTTON_CANCEL))
    //     {
    //         w->fen_input_active = false;
    //         w->dialog_active = false;
    //         return;
    //     }
    //
    //     if (input_pressed(INPUT_BUTTON_BACKSPACE) && w->fen_input_len > 0)
    //     {
    //         --w->fen_input_len;
    //         w->fen_input_buffer[w->fen_input_len] = '\0';
    //     }
    //
    //     if (input_pressed(INPUT_BUTTON_CONFIRM))
    //     {
    //         if (w->fen_input_len > 0)
    //         {
    //             chess_game_load_fen(w->game, w->fen_input_buffer);
    //             chess_sync_piece_render_positions(w);
    //             w->legal_count = 0;
    //             w->animating_move = false;
    //             w->fen_input_active = false;
    //             w->dialog_active = true;
    //             safe_strcpy_trunc(w->dialog_text, sizeof(w->dialog_text), "FEN load requested.");
    //         }
    //
    //         return;
    //     }
    //
    //     return;
    // }

    // MOUSE POSITION / HOVER
    {
        int mx = input_mouse_x();
        int my = input_mouse_y();
        int bx = (mx - w->offset_x) / TILE_SIZE;
        int by = (my - w->offset_y) / TILE_SIZE;

        if (bx >= 0 && bx < w->board_w && by >= 0 && by < w->board_h)
        {
            w->hover_x = bx;
            w->hover_y = by;
        }
        else
        {
            w->hover_x = -1;
            w->hover_y = -1;
        }

        if (input_pressed(INPUT_BUTTON_MOUSE_MIDDLE))
        {
            handle_middle_click(w, mx, my);
            return;
        }

        if (input_pressed(INPUT_BUTTON_MOUSE_LEFT))
        {
            handle_mouse_click(w, mx, my, true);
        }
        else if (input_pressed(INPUT_BUTTON_MOUSE_RIGHT))
        {
            handle_mouse_click(w, mx, my, false);
        }
    }

    // if (input_pressed(INPUT_BUTTON_ESCAPE) || input_pressed(INPUT_BUTTON_CANCEL))
    // {
    //     self->finished = true;
    //     return;
    // }

    if (input_pressed(INPUT_BUTTON_F5))
    {
        w->ai_plays_white = !w->ai_plays_white;
        w->ai_plays_black = !w->ai_plays_black;

        snprintf(w->dialog_text, sizeof(w->dialog_text),
                 "AI toggled: White=%s, Black=%s",
                 w->ai_plays_white ? "ON" : "OFF",
                 w->ai_plays_black ? "ON" : "OFF");

        w->dialog_active = true;
        w->ai_move_ready = false;
        return;
    }

    if (input_pressed(INPUT_BUTTON_F6))
    {
        w->ai_difficulty = (w->ai_difficulty + 1) % DIFF_COUNT;

        chess_ai_destroy(w->ai);

        {
            ChessAIConfig cfg = { .max_depth = w->ai_difficulty + 1 };
            w->ai = chess_ai_create(&cfg);
        }

        snprintf(w->dialog_text, sizeof(w->dialog_text),
                 "AI Difficulty: %s", DIFF_NAMES[w->ai_difficulty]);

        w->dialog_active = true;
        return;
    }

    if (input_pressed(INPUT_BUTTON_F7))
    {
        if (chess_game_undo_move(w->game))
        {
            chess_sync_piece_render_positions(w);
            w->animating_move = false;
            w->preview_active = false;
            w->legal_count = 0;
            chess_game_clear_selection(w->game);

            w->ai_thinking = false;
            w->ai_move_ready = false;
            w->ai_preview_active = false;
            w->ai_preview_delay = 0.0f;
            w->ai_post_delay = 0.0f;

            safe_strcpy_trunc(w->dialog_text, sizeof(w->dialog_text), "Move undone.");
            w->dialog_active = true;
        }

        return;
    }

    if (input_pressed(INPUT_BUTTON_F8))
    {
        w->fen_input_active = true;
        w->fen_input_len = 0;

        memset(
            w->fen_input_buffer,
            0,
            sizeof(w->fen_input_buffer)
        );

        input_text_stop();
        input_text_clear();
        input_text_start();

        safe_strcpy_trunc(
            w->dialog_text,
            sizeof(w->dialog_text),
                          "Enter FEN"
        );

        w->dialog_active = true;
        return;
    }
    // if (input_pressed(INPUT_BUTTON_F8))
    // {
    //     safe_strcpy_trunc(w->dialog_text, sizeof(w->dialog_text), "FEN text input is not available in this PNO build.");
    //     w->dialog_active = true;
    //     return;
    // }

    if (input_pressed(INPUT_BUTTON_F9))
    {
        chess_game_load_fen(w->game, "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 2 3");

        chess_sync_piece_render_positions(w);
        w->legal_count = 0;
        w->animating_move = false;
        chess_game_clear_selection(w->game);

        safe_strcpy_trunc(w->dialog_text, sizeof(w->dialog_text), "Loaded test FEN.");
        w->dialog_active = true;
        return;
    }

    // {
    //     int mx = input_mouse_x() / SCALE;
    //     int my = input_mouse_y() / SCALE;
    //
    //     int bx =
    //         (mx - w->offset_x) / TILE_SIZE;
    //
    //     int by =
    //         (my - w->offset_y) / TILE_SIZE;
    //
    //     if (bx >= 0 &&
    //         bx < w->board_w &&
    //         by >= 0 &&
    //         by < w->board_h) {
    //
    //         w->hover_x = bx;
    //         w->hover_y = by;
    //
    //     } else {
    //
    //         w->hover_x = -1;
    //         w->hover_y = -1;
    //     }
    // }
    //
    //
    // if (input_pressed(INPUT_BUTTON_MOUSE_LEFT) ||
    //     input_pressed(INPUT_BUTTON_MOUSE_RIGHT) ||
    //     input_pressed(INPUT_BUTTON_MOUSE_MIDDLE)) {
    //
    //
    //     //Convert screen coordinates to game coordinates.
    //
    //     int mx = input_mouse_x() / SCALE;
    //     int my = input_mouse_y() / SCALE;
    //
    //
    //     //BLOCK HUMAN CLICKS IF AI CONTROLS THIS SIDE.
    //
    //     ChessTurn turn =
    //         chess_game_get_turn(w->game);
    //
    //     bool ai_turn =
    //         (turn == TURN_WHITE && w->ai_plays_white) ||
    //         (turn == TURN_BLACK && w->ai_plays_black);
    //
    //     if (!ai_turn) {
    //
    //
    //         //Middle click -> unit information popup.
    //
    //         if (input_pressed(INPUT_BUTTON_MOUSE_MIDDLE)) {
    //
    //             handle_middle_click(
    //                 w,
    //                 mx,
    //                 my
    //             );
    //
    //         } else {
    //
    //
    //             // Left/right click -> normal chess input.
    //
    //             if (input_pressed(INPUT_BUTTON_MOUSE_LEFT)) {
    //
    //                 handle_mouse_click(
    //                     w,
    //                     mx,
    //                     my,
    //                     true
    //                 );
    //
    //             } else if (input_pressed(INPUT_BUTTON_MOUSE_RIGHT)) {
    //
    //                 handle_mouse_click(
    //                     w,
    //                     mx,
    //                     my,
    //                     false
    //                 );
    //             }
    //         }
    //     }
    // }
    //
    //
    // // ESCAPE
    //
    // if (input_pressed(INPUT_BUTTON_ESCAPE) ||
    //     input_pressed(INPUT_BUTTON_CANCEL)) {
    //
    //     self->finished = true;  // TODO return to starter menu; but do not popp ALL game states!
    //
    //     return;
    // }
    //
    //
    //
    // // AI TOGGLE -> NOTE: F5, cause F1 to F4 is used by the OS!
    //
    // if (input_pressed(INPUT_BUTTON_F5)) {
    //
    //
    //     // Toggle AI for both sides.
    //     w->ai_plays_white =
    //         !w->ai_plays_white;
    //
    //     w->ai_plays_black =
    //         !w->ai_plays_black;
    //
    //
    //     snprintf(
    //         w->dialog_text,
    //         sizeof(w->dialog_text),
    //         "AI toggled: White=%s, Black=%s",
    //         w->ai_plays_white ? "ON" : "OFF",
    //         w->ai_plays_black ? "ON" : "OFF"
    //     );
    //
    //
    //     w->dialog_active = true;
    //
    //     w->ai_move_ready = false;
    //
    //     return;
    // }
    //
    // // AI DIFFICULTY
    // if (input_pressed(INPUT_BUTTON_F6)) {
    //
    //
    //     // Cycle difficulty.
    //
    //     w->ai_difficulty =
    //         (w->ai_difficulty + 1) % DIFF_COUNT;
    //
    //
    //
    //     // Recreate AI.
    //     chess_ai_destroy(w->ai);
    //
    //     ChessAIConfig cfg = {
    //         .max_depth = w->ai_difficulty
    //     };
    //
    //     w->ai = chess_ai_create(&cfg);
    //
    //
    //     snprintf(
    //         w->dialog_text,
    //         sizeof(w->dialog_text),
    //         "AI Difficulty: %s",
    //         DIFF_NAMES[w->ai_difficulty]
    //     );
    //
    //
    //     w->dialog_active = true;
    //
    //     return;
    // }
    //
    //
    //  // UNDO MOVE
    // if (input_pressed(INPUT_BUTTON_F7)) {
    //
    //
    //     // Stop/wait for AI first.
    //
    //     if (chess_game_undo_move(w->game)) {
    //
    //
    //         // Reset visuals.
    //
    //         chess_sync_piece_render_positions(w);
    //
    //
    //         // Clear animations and previews.
    //
    //         w->animating_move = false;
    //         w->preview_active = false;
    //
    //         chess_game_clear_selection(
    //             w->game
    //         );
    //
    //
    //
    //         // Reset AI state.
    //         w->ai_thinking       = false;
    //         w->ai_move_ready     = false;
    //         w->ai_preview_active = false;
    //         w->ai_preview_delay  = 0.0f;
    //         w->ai_post_delay     = 0.0f;
    //
    //
    //         safe_strcpy_trunc(
    //             w->dialog_text,
    //             sizeof(w->dialog_text),
    //             "Move undone."
    //         );
    //
    //
    //         w->dialog_active = true;
    //     }
    //
    //     return;
    // }
    //
    //
    // //FEN INPUT
    //
    // if (input_pressed(INPUT_BUTTON_F8)) {
    //
    //     w->fen_input_active = true;
    //
    //     w->fen_input_len = 0;
    //
    //     w->fen_input_buffer[0] = '\0';
    //
    //
    //     input_text_start();
    //
    //
    //     safe_strcpy_trunc(
    //         w->dialog_text,
    //         sizeof(w->dialog_text),
    //         "Enter FEN"
    //     );
    //
    //
    //     w->dialog_active = true;
    //
    //     return;
    // }
    //
    //
    // // LOAD TEST FEN
    // if (input_pressed(INPUT_BUTTON_F9)) {
    //
    //     chess_game_load_fen(
    //         w->game,
    //         "r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 2 3"
    //     );
    //
    //     chess_sync_piece_render_positions(w);
    //
    //
    //     safe_strcpy_trunc(
    //         w->dialog_text,
    //         sizeof(w->dialog_text),
    //         "Loaded test FEN."
    //     );
    //
    //
    //     w->dialog_active = true;
    //
    //     return;
    // }


    // 1) MOVE ANIMATION
    // Player and AI animations are handled here.

    if (w->animating_move)
    {

        bool finished = chess_advance_move_animation(w, dt);

        // Update per-piece idle/move frames.
        for (int y = 0; y < 8; y++)
        {

            for (int x = 0; x < 8; x++)
            {

                ChessPiece* logic = chess_game_get_piece_ptr(w->game, x, y);

                ChessPieceVisual* vis = &w->visuals[y][x];

                if (!logic || logic->type == PIECE_NONE)
                    continue;

                chess_update_piece_anim(vis, vis->is_moving);
            }
        }


        if (finished)
        {
            ChessMove* m = &w->anim_move;

            // Play sound at end of animation.
            if (m->is_capture)
                chess_audio_play("hit");
            else
                chess_audio_play("footsteps");


            // Common post-move logic.
            chess_update_music_for_turn(w->game);

            ChessColor next = (chess_game_get_turn(w->game) == TURN_WHITE) ? CHESS_WHITE : CHESS_BLACK;

            // Check.
            if (chess_game_is_in_check(w->game, next))
            {
                chess_audio_play("crit");
                w->check_flash_t = 0.4f;
            }

            // Checkmate.
            if (chess_game_is_checkmate(w->game, next))
            {
                w->game_over        = true;
                w->waiting_for_ack  = true;

                w->winner = (next == CHESS_WHITE) ? CHESS_BLACK : CHESS_WHITE;

                if (w->winner == CHESS_WHITE)
                    chess_audio_play("victory_2");
                else
                    chess_audio_play("defeat_2");
            }

            // Stalemate.
            else if (chess_game_is_stalemate(w->game, next))
            {
                w->game_over       = true;
                w->waiting_for_ack  = true;
                w->winner           = -1;

                chess_audio_play("defeat_1");
            }

            // AI-specific cleanup.
            if (w->anim_move_is_ai)
            {
                w->ai_move_ready = false;
                w->ai_thinking   = false;
            }
        }

        // While animating, do nothing else.
        return;
    }

    // 2) IDLE ANIMATIONS
    for (int y = 0; y < 8; y++)
    {
        for (int x = 0; x < 8; x++)
        {
            ChessPiece* logic = chess_game_get_piece_ptr(w->game, x, y);

            ChessPieceVisual* vis = &w->visuals[y][x];

            if (!logic || logic->type == PIECE_NONE)    continue;

            chess_update_piece_anim(vis, vis->is_moving);
        }
    }

    // 2.5) PLAYER MOVE PREVIEW ARROW
    {
        w->preview_active = false;

        if (chess_game_has_selection(w->game) && w->hover_x >= 0 && w->hover_x < w->board_w && w->hover_y >= 0 && w->hover_y < w->board_h)
        {
            for (int i = 0; i < w->legal_count; ++i)
            {
                ChessMove* m = &w->legal_moves[i];

                if (m->to_x == w->hover_x && m->to_y == w->hover_y)
                {
                    chess_build_preview_path(w, m);
                    break;
                }
            }
        }
    }

    // 3) AI PREVIEW PHASE
    if (w->ai_preview_active)
    {
        w->ai_preview_delay -= dt;

        if (w->ai_preview_delay <= 0.0f)
        {
            w->ai_preview_active = false;
            w->ai_preview_delay  = 0.0f;

            chess_start_move_animation(w, &w->ai_best_move, true);
        }

        return;
    }

    // 4) AI FINISHED THINKING -> START PREVIEW
    if (w->ai_move_ready && w->ai_post_delay <= 0.0f)
    {
        w->ai_preview_active = true;
        w->ai_preview_delay  = 0.25f;

        return;
    }

    // 5) AI POST-THINK DELAY
    if (w->ai_post_delay > 0.0f)
    {
        w->ai_post_delay -= dt;

        if (w->ai_post_delay <= 0.0f)
        {
            w->ai_post_delay     = 0.0f;
            w->ai_preview_active = true;
            w->ai_preview_delay  = 0.25f;
        }

        return;
    }

    // TODO 5.5) NETWORKING
    // Receive opponent moves and detect disconnects.

/*
    if (w->is_network_game && !w->game_over) {

        uint32_t now = g_frame_time.ticks;



        // No network object -> hard disconnect.
        if (!w->net) {

            w->game_over = true;
            w->winner    = -2;

           audio_play_sound("defeat_1");

            return;
        }

        // Connection currently reported as disconnected.

        if (!w->net->connected) {


            // Start grace period only after JS has actually reported a close.

            if (!w->net_disconnected &&
                w->net->js_reported_close) {

                w->net_disconnected = true;

                w->net_disconnect_start_ms =
                    now;
            }



            // Check grace-period timeout.

            if (w->net_disconnected) {

                uint32_t elapsed =
                    now -
                    w->net_disconnect_start_ms;


                if (elapsed >= w->net_grace_ms) {

                    w->game_over = true;
                    w->winner    = -2;

                    audio_play_sound("defeat_1");

                    return;
                }
            }



            // Still inside grace window.

            return;

        } else {


            // Connection healthy again.

            w->net_disconnected = false;
            w->net_disconnect_start_ms = 0;
        }

        // Poll incoming network packets.

        NetPacketHeader hdr;
        NetMovePacket   mp;


        if (chessnet_poll_packet(
                w->net,
                &hdr,
                &mp,
                sizeof(mp))) {

            if (hdr.type == NET_PACKET_MOVE) {

                ChessMove m = {0};

                m.from_x = mp.from_x;
                m.from_y = mp.from_y;

                m.to_x = mp.to_x;
                m.to_y = mp.to_y;


                chess_start_move_animation(
                    w,
                    &m,
                    false
                );
            }
        }


        // No AI in network games.

        return;
    }

*/


    // AI LOGIC
    // Offline games only.
    if (!w->game_over)
    {
        // Explicitly no AI in network games. //TODO
        if (w->is_network_game) return;

        ChessTurn turn = chess_game_get_turn(w->game);

        bool ai_turn = (turn == TURN_WHITE && w->ai_plays_white) || (turn == TURN_BLACK && w->ai_plays_black);

        if (ai_turn && !w->ai_thinking && !w->ai_move_ready)
        {
            // Remember which side the AI is calculating for.
            w->ai_expected_turn = turn;

            // Synchronous AI search.
            w->ai_thinking = true;

            // hda_pcm_stop();     // HACK to fix nasty "brrr" noises
            // speaker_disable();  // HACK pls stop! 🔇

            chess_platform_audio_stop_tone();

            chess_ai_compute_move(w);

            //hda_pcm_start();
        }
    }
}

static void render(GameStateInterface* self)
{
    ChessGameWrapper* w;

    w = (ChessGameWrapper*)self;

    chess_render(w->game, w);

    if (w->dialog_active)
        chess_draw_dialog_box(w);
}

//Enter / Exit
static void chess_on_enter(GameStateInterface* self)
{
    ChessGameWrapper* w = (ChessGameWrapper*)self;

    chess_update_music_for_turn(w->game);
}

static void chess_on_exit(GameStateInterface* self)
{
    ChessGameWrapper* w = (ChessGameWrapper*)self;

    if (!w) return;

    // Destroy AI instance if it exists
    if (w->ai)
    {
        chess_ai_destroy(w->ai);
        w->ai = NULL;
    }

//TODO    audio_stop_music();

    chess_platform_audio_stop_tone();
    // hda_pcm_stop(); // 🪵+🔨 Methode "Holzhammer"
    // speaker_disable();

    if (w->game)
    {
        chess_game_destroy(w->game);
        w->game = NULL;
    }

    // Close the network connection
    if (w->is_network_game && w->net)
    {
        chessnet_close(w->net);
        w->net = NULL;
    }

    //pool_free(w);
    chess_platform_free(w);
}

static uint32_t chess_generate_seed(void)
{
    uint32_t seed = chess_platform_ticks() ^ 0x5457494Cu;

    seed ^= seed >> 16;
    seed *= 0x7FEB352Du;
    seed ^= seed >> 15;
    seed *= 0x846CA68Bu;
    seed ^= seed >> 16;

    return seed ? seed : 0xA341316Cu;
}

//DE-BUG
// #include "kprintf.h"

// Factory
GameStateInterface* create_chess_game_state(void)
{
    //DE-BUG
    // PoolStats before, after;
    // pool_get_stats(&before);
    //DE-BUG

    ChessGameWrapper* w = (ChessGameWrapper*)chess_platform_alloc(sizeof(ChessGameWrapper), 16);    // TODO fix alignment

    uint32_t seed;

    if (!w) return NULL;

    memset(w, 0, sizeof(ChessGameWrapper));

    //rng_seed(&w->rng, 0x5457494Cu);
    seed = chess_generate_seed();
    rng_seed(&w->rng, seed);

    // GAME CONFIG
    ChessGameConfig game_cfg =
    {
        .grid_width  = 8,
        .grid_height = 8,
        //.rng_seed    = 0,
        .rng_seed = seed,
    };

    w->game = chess_game_create(&game_cfg);
    if (!w->game)
    {
        //pool_free(w);
        chess_platform_free(w);
        return NULL;
    }

    chess_sync_piece_render_positions(w);

    w->board_w = game_cfg.grid_width;
    w->board_h = game_cfg.grid_height;

    w->hover_x  = -1;
    w->hover_y  = -1;
    w->dragging = false;
    w->anim_t   = 0.0f;
    w->legal_count = 0;
    w->check_flash_t = 0.0f;

    int board_px = 8 * TILE_SIZE;
    w->offset_x = (WINDOW_WIDTH  - board_px) / 2;
    w->offset_y = (WINDOW_HEIGHT - board_px) / 2;

    w->base.is_finished  = chess_is_finished;
    w->base.finished     = false;
    w->base.on_enter     = chess_on_enter;
    w->base.update       = update;
    w->base.render       = render;
    w->base.on_exit      = chess_on_exit;

    // AI CONFIG
    w->ai_difficulty = 3 - 1; // default = Positronic Computer (search depth 3)
    ChessAIConfig ai_cfg = { .max_depth = w->ai_difficulty + 1 };

    w->ai = chess_ai_create(&ai_cfg);
    w->ai_plays_white = false;
    w->ai_plays_black = true;

    //DE-BUG
    // pool_get_stats(&after);
    // kprintf("CHESS mem Chess: %u bytes\n", (uint32_t)(after.allocated_bytes - before.allocated_bytes));
    //NOTE: CHESS mem Chess: 68400 bytes
    //DE-BUG

    return (GameStateInterface*)w;
}

//TODO
GameStateInterface* create_chess_game_state_net(ChessNetConnection* net, bool i_am_white)
{
    ChessGameWrapper* w = (ChessGameWrapper*)chess_platform_alloc(sizeof(ChessGameWrapper), 16); // TODO

    uint32_t seed;

    if (!w) return NULL;

    memset(w, 0, sizeof(ChessGameWrapper));

    //rng_seed(&w->rng, 0x5457494Cu);
    seed = chess_generate_seed();
    rng_seed(&w->rng, seed);

    ChessGameConfig game_cfg =
    {
        .grid_width  = 8,
        .grid_height = 8,
        .rng_seed    = 0,
    };

    w->game = chess_game_create(&game_cfg);
    if (!w->game) {

        //pool_free(w);
        chess_platform_free(w);
        return NULL;
    }

    chess_sync_piece_render_positions(w);

    w->board_w = game_cfg.grid_width;
    w->board_h = game_cfg.grid_height;

    // Common initialization
    w->hover_x  = -1;
    w->hover_y  = -1;
    w->dragging = false;
    w->anim_t   = 0.0f;
    w->legal_count = 0;
    w->check_flash_t = 0.0f;

    w->ai_preview_active = false;
    w->ai_preview_delay  = 0.0f;
    w->ai_post_delay     = 0.0f;
    w->ai_move_ready     = false;
    w->ai_thinking       = false;

    // Center board
    int board_px = 8 * TILE_SIZE;
    w->offset_x = (WINDOW_WIDTH  - board_px) / 2;
    w->offset_y = (WINDOW_HEIGHT - board_px) / 2;

    // GameState interface
    w->base.is_finished  = chess_is_finished;
    w->base.finished     = false;
    w->base.on_enter     = chess_on_enter;
    w->base.update       = update;
    w->base.render       = render;
    w->base.on_exit      = chess_on_exit;

    // No AI in network games
    w->ai = NULL;
    w->ai_plays_white = false;
    w->ai_plays_black = false;

    // Networking
    w->is_network_game = true;
    w->net             = net;
    w->net_i_am_white  = i_am_white;
    w->net_connected   = (net != NULL);

    w->net_disconnected        = false;
    w->net_disconnect_start_ms = 0;
    w->net_grace_ms            = 2000; // 2 seconds grace period

    return (GameStateInterface*)w;
}
