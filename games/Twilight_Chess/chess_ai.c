
//  chess_ai.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_ai.h"
#include "../../libc_compat.h" // IWYU pragma: keep
#include "chess_platform.h"

#define INT_MIN INT32_MIN
#define INT_MAX INT32_MAX


//BEGIN qsort replacement
typedef int (*ChessSortCompare)(const void *a, const void *b);

static void swap_bytes(unsigned char *a, unsigned char *b, size_t size)
{
    while (size--)
    {
        unsigned char temp = *a;
        *a++ = *b;
        *b++ = temp;
    }
}

static void chess_sort(void *base, size_t count, size_t element_size, ChessSortCompare compare)
{
    size_t i;
    size_t j;

    if (!base || !compare || count < 2 || element_size == 0)
        return;

    unsigned char *data = (unsigned char *)base;

    // Simple insertion sort. Chess move lists are small, so simplicity is more valuable here than a complicated general-purpose sort.
    for (i = 1; i < count; ++i)
    {
        j = i;

        while (j > 0)
        {
            unsigned char *a = data + ((j - 1) * element_size);
            unsigned char *b = data + (j * element_size);

            if (compare(a, b) <= 0)
                break;

            swap_bytes(a, b, element_size);

            --j;
        }
    }
}

//END qsort replacement

enum { AI_MAX_PLY = 32 };

struct ChessAI
{
    int max_depth;

    // Killer move heuristic: up to 2 killer moves per ply
    ChessMove killer_moves[AI_MAX_PLY][2];
    int       killer_count[AI_MAX_PLY];
};

ChessAI* chess_ai_create(const ChessAIConfig* cfg)
{
    ChessAI* ai = (ChessAI*)chess_platform_alloc(sizeof(ChessAI), 16u);

    if (!ai) return NULL;

    memset(ai, 0, sizeof(ChessAI));

    ai->max_depth = (cfg && cfg->max_depth > 0) ? cfg->max_depth : 2;

    return ai;
}

void chess_ai_destroy(ChessAI* ai)
{
    if (!ai) return;

    chess_platform_free(ai);
}

static int piece_value(ChessPieceType t)
{
    switch (t) {
        case PIECE_PAWN:   return 100;
        case PIECE_KNIGHT: return 320;
        case PIECE_BISHOP: return 330;
        case PIECE_ROOK:   return 500;
        case PIECE_QUEEN:  return 900;
        case PIECE_KING:   return 20000;
        default:           return 0;
    }
}

// Move ordering: captures first, then killer moves, then quiet
static int score_move(const ChessGame* game, const ChessMove* m)
{
    if (m->is_capture)
    {
        if (m->is_en_passant)
            return 1100 + piece_value(PIECE_PAWN);

        ChessPiece victim = chess_game_get_piece_at(game, m->to_x, m->to_y);
        return 1000 + piece_value(victim.type);
    }

    return 0;
}

static int move_cmp(const void* a, const void* b)
{
    const ChessMove* ma = (const ChessMove*)a;
    const ChessMove* mb = (const ChessMove*)b;
    return mb->ordering_score - ma->ordering_score; // descending
}

static bool same_move(const ChessMove* a, const ChessMove* b)
{
    return a->from_x == b->from_x &&
    a->from_y == b->from_y &&
    a->to_x == b->to_x &&
    a->to_y == b->to_y &&
    a->promotion == b->promotion;
}

static void store_killer(ChessAI* ai, int ply, const ChessMove* m)
{
    if (ply < 0 || ply >= AI_MAX_PLY) return;
    if (m->is_capture) return; // killers are usually quiet moves

    // Avoid duplicates
    if (ai->killer_count[ply] > 0 && same_move(&ai->killer_moves[ply][0], m))
        return;
    if (ai->killer_count[ply] > 1 && same_move(&ai->killer_moves[ply][1], m))
        return;

    // Insert as most recent killer
    ai->killer_moves[ply][1] = ai->killer_moves[ply][0];
    ai->killer_moves[ply][0] = *m;
    ai->killer_count[ply] = (ai->killer_count[ply] < 2) ? ai->killer_count[ply] + 1 : 2;
}

int chess_ai_evaluate(const ChessGame* game)
{
    int score = 0;

    for (int y = 0; y < 8; ++y)
    {
        for (int x = 0; x < 8; ++x)
        {
            ChessPiece p = chess_game_get_piece_at(game, x, y);
            if (p.type == PIECE_NONE) continue;

            int val = piece_value(p.type);
            if (p.color == CHESS_WHITE)
                score += val;
            else
                score -= val;
        }
    }

    return score; // White perspective
}

// Minimax with alpha–beta + move ordering + killer moves
static int minimax(ChessAI* ai,
                   ChessGame* game,
                   int depth,
                   int alpha,
                   int beta,
                   bool maximizing_player)
{

    ChessColor side_to_move = (chess_game_get_turn(game) == TURN_WHITE) ? CHESS_WHITE : CHESS_BLACK;

    // Terminal or depth reached
    if (depth == 0)
    {

        // Still detect checkmate/stalemate at depth 0
        ChessMove tmp_moves[CHESS_MAX_MOVES];
        int tmp_count = chess_game_generate_legal_moves(game, tmp_moves, CHESS_MAX_MOVES);

        if (tmp_count == 0)
        {
            if (chess_game_is_in_check(game, side_to_move))
            {
                int mate_score = 200000; // large value
                return (side_to_move == CHESS_WHITE) ? -mate_score : mate_score;
            } else
            {
                return 0; // stalemate
            }
        }

        // Otherwise evaluate normally
        return chess_ai_evaluate(game);
    }

    // Generate legal moves
    ChessMove moves[CHESS_MAX_MOVES];
    int move_count = chess_game_generate_legal_moves(game, moves, CHESS_MAX_MOVES);

    if (move_count == 0)
    {
        if (chess_game_is_in_check(game, side_to_move))
        {
            int mate_score = 200000 - (ai->max_depth - depth);
            return (side_to_move == CHESS_WHITE) ? -mate_score : mate_score;
        } else
        {
            return 0; // stalemate
        }
    }

    int ply = ai->max_depth - depth;
    if (ply < 0) ply = 0;
    if (ply >= AI_MAX_PLY) ply = AI_MAX_PLY - 1;

    // Score moves for ordering
    for (int i = 0; i < move_count; i++)
    {
        moves[i].ordering_score = score_move(game, &moves[i]);

        // Killer move bonus (quiet moves only)
        if (!moves[i].is_capture) {
            if (ai->killer_count[ply] > 0 && same_move(&moves[i], &ai->killer_moves[ply][0]))
            {
                moves[i].ordering_score += 5000;

            } else if (ai->killer_count[ply] > 1 && same_move(&moves[i], &ai->killer_moves[ply][1]))
            {
                moves[i].ordering_score += 4000;
            }
        }
    }

    // Sort moves (best first)
    //qsort(moves, move_count, sizeof(ChessMove), move_cmp);
    chess_sort(
        moves,
        (size_t)move_count,
        sizeof(ChessMove),
        move_cmp
    );

    if (maximizing_player)
    {
        int best = INT_MIN;

        for (int i = 0; i < move_count; ++i)
        {
            chess_game_apply_move(game, &moves[i]);
            int val = minimax(ai, game, depth - 1, alpha, beta, false);
            chess_game_undo_move(game);

            if (val > best) best = val;
            if (val > alpha) alpha = val;

            if (beta <= alpha)
            {
                // Store killer move on cutoff
                store_killer(ai, ply, &moves[i]);
                break;
            }
        }
        return best;

    } else
    {
        int best = INT_MAX;

        for (int i = 0; i < move_count; ++i)
        {
            chess_game_apply_move(game, &moves[i]);
            int val = minimax(ai, game, depth - 1, alpha, beta, true);
            chess_game_undo_move(game);

            if (val < best) best = val;
            if (val < beta) beta = val;

            if (beta <= alpha)
            {
                // Store killer move on cutoff
                store_killer(ai, ply, &moves[i]);
                break;
            }
        }
        return best;
    }
}

// Top-level AI move search (also uses move ordering + killers)
bool chess_ai_find_best_move(ChessAI* ai,
                             ChessGame* game,
                             ChessMove* out_move)
{
    if (!ai || !game || !out_move)
        return false;

    ChessTurn turn = chess_game_get_turn(game);
    bool ai_is_white = (turn == TURN_WHITE);

    ChessMove moves[CHESS_MAX_MOVES];

    int move_count = chess_game_generate_legal_moves(
        game,
        moves,
        CHESS_MAX_MOVES
    );

    if (move_count <= 0)
        return false;

    int ply = 0;

    // Score moves for ordering at the root ply.
    for (int i = 0; i < move_count; ++i)
    {
        moves[i].ordering_score = score_move(game, &moves[i]);

        // Killer move bonus for quiet moves.
        if (!moves[i].is_capture)
        {
            if (ai->killer_count[ply] > 0 && same_move(&moves[i], &ai->killer_moves[ply][0]))
            {
                moves[i].ordering_score += 5000;
            }
            else if (ai->killer_count[ply] > 1 && same_move(&moves[i], &ai->killer_moves[ply][1]))
            {
                moves[i].ordering_score += 4000;
            }
        }
    }

    // Sort moves from highest to lowest ordering score.
    chess_sort(
        moves,
        (size_t)move_count,
        sizeof(ChessMove),
        move_cmp
    );

    // Initialize the best score and alpha-beta bounds.
    int alpha = INT_MIN;
    int beta = INT_MAX;

    int best_score = ai_is_white ? INT_MIN : INT_MAX;
    int best_index = 0;

    // Search each legal root move.
    for (int i = 0; i < move_count; ++i)
    {
        chess_game_apply_move(game, &moves[i]);

        int score = minimax(
            ai,
            game,
            ai->max_depth - 1,
            alpha,
            beta,
            !ai_is_white
        );

        chess_game_undo_move(game);

        if (ai_is_white)
        {
            // White maximizes the evaluation score.
            if (score > best_score)
            {
                best_score = score;
                best_index = i;
            }

            // Reuse the best score to prune later searches.
            if (best_score > alpha)
                alpha = best_score;
        }
        else
        {
            // Black minimizes the evaluation score.
            if (score < best_score)
            {
                best_score = score;
                best_index = i;
            }

            // Reuse the best score to prune later searches.
            if (best_score < beta)
                beta = best_score;
        }
    }

    // Return the best move found.
    *out_move = moves[best_index];

    return true;
}
