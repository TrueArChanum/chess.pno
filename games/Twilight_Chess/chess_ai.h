
//  chess_ai.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#pragma once
#include "chess_game.h"


typedef struct
{
    int max_depth;      // e.g. 2–4
    bool use_quiescence; // TODO

} ChessAIConfig;

typedef struct ChessAI ChessAI;


ChessAI* chess_ai_create(const ChessAIConfig* cfg);
void     chess_ai_destroy(ChessAI* ai);

// Returns true if a move was found.
// Writes best move into out_move.
bool chess_ai_find_best_move(ChessAI* ai,
                             ChessGame* game,
                             ChessMove* out_move);

// Optional: quick evaluation helper if you want to expose it
int chess_ai_evaluate(const ChessGame* game);
