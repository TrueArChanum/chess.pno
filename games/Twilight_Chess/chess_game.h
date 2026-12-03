
// chess_game.h

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

enum { CHESS_MAX_MOVES = 256 };
enum { CHESS_MAX_HISTORY = 512 };

typedef enum
{
    PIECE_NONE = 0,
    PIECE_PAWN,
    PIECE_KNIGHT,
    PIECE_BISHOP,
    PIECE_ROOK,
    PIECE_QUEEN,
    PIECE_KING

} ChessPieceType;

typedef enum
{
    CHESS_WHITE = 0,
    CHESS_BLACK = 1

} ChessColor;

typedef enum
{
    DIR_DOWN = 0,
    DIR_LEFT = 1,
    DIR_RIGHT = 2,
    DIR_UP = 3

} ChessDirection;

typedef struct
{
    ChessPieceType type;
    ChessColor     color;
    uint8_t        flags;   // bit 0 = has_moved, bit 1 = is_kings_side

} ChessPiece;

typedef struct
{
    int            from_x, from_y;
    int            to_x,   to_y;
    ChessPieceType promotion;
    bool           is_capture;
    bool           is_castling;
    bool           is_en_passant;

    int ordering_score; // for AI

} ChessMove;

typedef enum
{
    TURN_WHITE = 0,
    TURN_BLACK = 1

} ChessTurn;

typedef struct
{
    int      grid_width;
    int      grid_height;
    uint32_t rng_seed;

} ChessGameConfig;

typedef struct ChessGame ChessGame;

// Helper functions
static inline bool piece_is_kings_side(const ChessPiece* p)
{
    return (p->flags & 0x02) != 0;
}

static inline void piece_set_kings_side(ChessPiece* p, bool v)
{
    if (v) p->flags |= 0x02;
    else   p->flags &= ~0x02;
}

static inline bool piece_has_moved(const ChessPiece* p)
{
    return (p->flags & 0x01) != 0;
}

static inline void piece_set_has_moved(ChessPiece* p, bool v)
{
    if (v) p->flags |= 0x01;
    else   p->flags &= ~0x01;
}

// Creation / destruction
ChessGame* chess_game_create(const ChessGameConfig* cfg);
void       chess_game_destroy(ChessGame* game);

ChessGame* chess_game_clone(const ChessGame* src);
ChessGame* chess_game_clone_for_search(const ChessGame* src);

// Game flow
void       chess_game_reset(ChessGame* game);
//void       chess_game_load_fen(ChessGame* game, const char* fen);
bool        chess_game_load_fen(ChessGame* game, const char* fen);

// Turn
ChessTurn  chess_game_get_turn(const ChessGame* game);

// Moves
int chess_game_generate_legal_moves(const ChessGame* game,
                                    ChessMove* out,
                                    int max_moves);

bool       chess_game_apply_move(ChessGame* game, const ChessMove* move);
bool       chess_game_undo_move(ChessGame* game);

// Queries
ChessPiece chess_game_get_piece_at(const ChessGame* game, int x, int y);

// Check / mate
bool       chess_game_is_in_check(const ChessGame* game, ChessColor color);
bool       chess_game_is_checkmate(const ChessGame* game, ChessColor color);
bool       chess_game_is_stalemate(const ChessGame* game, ChessColor color);

// Input helpers (RTS-style)
bool       chess_game_select_square(ChessGame* game, int x, int y);
bool       chess_game_has_selection(const ChessGame* game);
void       chess_game_clear_selection(ChessGame* game);
int        chess_game_get_legal_moves_for_selected(const ChessGame* game, ChessMove* out);

// Getters
bool       chess_game_get_selection(const ChessGame* game, int* out_x, int* out_y);
bool       chess_game_get_last_move(const ChessGame* game, ChessMove* out);
ChessPiece* chess_game_get_piece_ptr(ChessGame* g, int x, int y);
void        chess_game_force_turn(ChessGame* game, ChessTurn turn);

//helpers
float lerp(float a, float b, float t);
void chess_game_to_fen(const ChessGame* game, char* out, size_t out_size);

