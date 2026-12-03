
/*
TODO
FEN exporter
PGN exporter
Move notation (SAN)
Zobrist hashing
Opening book support
*/

// chess_game.c

/*
 * Part of Penetrizzel
 * Copyright (c) 2026 ArChanum
 */

#include "chess_game.h"
#include "../../libc_compat.h"
#include "chess_platform.h"


typedef struct
{
    ChessMove move;

    ChessPiece moved_from;   // original piece before move (with flags)
    ChessPiece captured;     // piece that was on the target square

    int from_x, from_y;
    int to_x,   to_y;

    int prev_ep_x, prev_ep_y;
    int prev_halfmove_clock;
    int prev_fullmove_number;

    int prev_king_white_x, prev_king_white_y;
    int prev_king_black_x, prev_king_black_y;

    ChessTurn prev_turn;

    ChessPiece castling_rook;

} ChessHistoryEntry;

struct ChessGame
{
    ChessPiece        board[8][8]; // 😭 not a Bitboard; feelsbad
    ChessTurn         turn;

    ChessHistoryEntry history[CHESS_MAX_HISTORY];
    int               history_count;

    // Selection
    int  sel_x, sel_y;
    bool has_selection;

    // King positions
    int king_white_x, king_white_y;
    int king_black_x, king_black_y;

    // En passant target square (-1 if none)
    int ep_x, ep_y;

    // Halfmove / fullmove clocks
    int halfmove_clock;
    int fullmove_number;
};

typedef struct
{
    ChessPiece board[8][8];
    int king_white_x, king_white_y;
    int king_black_x, king_black_y;

} ChessAttackState;

typedef struct
{
    int count;
    int x[5], y[5];
    ChessPiece pieces[5];
    int king_white_x, king_white_y;
    int king_black_x, king_black_y;

} ChessAttackUndo;


float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

static void set_piece(ChessPiece* p,
                      ChessPieceType type,
                      ChessColor color,
                      bool is_kings_side)
{
    p->type  = type;
    p->color = color;

    p->flags = 0;
    if (is_kings_side)
        p->flags |= 0x02;   // bit 1 = king’s‑side piece
}

static void clear_piece(ChessPiece* p)
{
    p->type  = PIECE_NONE;
    p->color = CHESS_WHITE;   // arbitrary default
    p->flags = 0;
}

static int in_bounds(int x, int y)
{
    return (x >= 0 && x < 8 && y >= 0 && y < 8);
}

static ChessPiece* get_piece_mut(ChessGame* g, int x, int y)
{
    if (!in_bounds(x, y)) return NULL;

    return &g->board[y][x];
}

static void chess_game_setup_startpos(ChessGame* game)
{
    memset(game->board, 0, sizeof(game->board));

    game->has_selection   = false;
    game->history_count   = 0;
    game->ep_x            = -1;
    game->ep_y            = -1;
    game->halfmove_clock  = 0;
    game->fullmove_number = 1;
    game->turn            = TURN_WHITE;

    // White back rank (y = 0)
    set_piece(&game->board[0][0], PIECE_ROOK,   CHESS_WHITE, false);
    set_piece(&game->board[0][1], PIECE_KNIGHT, CHESS_WHITE, false);
    set_piece(&game->board[0][2], PIECE_BISHOP, CHESS_WHITE, false);

    set_piece(&game->board[0][3], PIECE_QUEEN,  CHESS_WHITE, false);
    set_piece(&game->board[0][4], PIECE_KING,   CHESS_WHITE, true);

    set_piece(&game->board[0][5], PIECE_BISHOP, CHESS_WHITE, true);
    set_piece(&game->board[0][6], PIECE_KNIGHT, CHESS_WHITE, true);
    set_piece(&game->board[0][7], PIECE_ROOK,   CHESS_WHITE, true);

    // White pawns (y = 1)
    for (int x = 0; x < 8; x++)
    {
        set_piece(&game->board[1][x], PIECE_PAWN, CHESS_WHITE, false);
    }

    // Black back rank (y = 7)
    set_piece(&game->board[7][0], PIECE_ROOK,   CHESS_BLACK, false);
    set_piece(&game->board[7][1], PIECE_KNIGHT, CHESS_BLACK, false);
    set_piece(&game->board[7][2], PIECE_BISHOP, CHESS_BLACK, false);

    set_piece(&game->board[7][3], PIECE_QUEEN,  CHESS_BLACK, false);
    set_piece(&game->board[7][4], PIECE_KING,   CHESS_BLACK, true);

    set_piece(&game->board[7][5], PIECE_BISHOP, CHESS_BLACK, true);
    set_piece(&game->board[7][6], PIECE_KNIGHT, CHESS_BLACK, true);
    set_piece(&game->board[7][7], PIECE_ROOK,   CHESS_BLACK, true);

    // Black pawns (y = 6)
    for (int x = 0; x < 8; x++)
    {
        set_piece(&game->board[6][x], PIECE_PAWN, CHESS_BLACK, false);
    }

    // King positions
    game->king_white_x = 4; game->king_white_y = 0; // e1
    game->king_black_x = 4; game->king_black_y = 7; // e8
}

// Attack detection (for check / castling / legality)

static int square_attacked_on_board(const ChessPiece board[8][8], int x, int y, ChessColor by)
{
    // 1) Pawn attacks
    int dir = (by == CHESS_WHITE) ? 1 : -1;

    int px1 = x - 1;
    int px2 = x + 1;
    int py  = y - dir;

    if (py >= 0 && py < 8)
    {
        if (px1 >= 0)
        {
            const ChessPiece* p = &board[py][px1];
            if (p->type == PIECE_PAWN && p->color == by)
                return 1;
        }
        if (px2 < 8)
        {
            const ChessPiece* p = &board[py][px2];
            if (p->type == PIECE_PAWN && p->color == by)
                return 1;
        }
    }

    // 2) Knight attacks
    static const int kdx[8] = { 1, 2, 2, 1, -1, -2, -2, -1 };
    static const int kdy[8] = { 2, 1, -1, -2, -2, -1, 1, 2 };

    for (int i = 0; i < 8; i++)
    {
        int nx = x + kdx[i];
        int ny = y + kdy[i];

        // NOTE: faster than: if (nx >= 0 && nx < 8)
        if ((unsigned)nx < 8 && (unsigned)ny < 8) {
            const ChessPiece* p = &board[ny][nx];
            if (p->type == PIECE_KNIGHT && p->color == by)
                return 1;
        }
    }

    // 3) King attacks (adjacent squares)
    static const int kx_off[8] = { -1, 0, 1, -1, 1, -1, 0, 1 };
    static const int ky_off[8] = { -1,-1,-1,  0, 0,  1, 1, 1 };

    for (int i = 0; i < 8; i++)
    {
        int nx = x + kx_off[i];
        int ny = y + ky_off[i];
        if ((unsigned)nx < 8 && (unsigned)ny < 8) {
            const ChessPiece* p = &board[ny][nx];
            if (p->type == PIECE_KING && p->color == by)
                return 1;
        }
    }

    // 4) Rook / Queen (straight lines)
    static const int rdx[4] = { 1, -1, 0, 0 };
    static const int rdy[4] = { 0, 0, 1, -1 };

    for (int d = 0; d < 4; d++)
    {
        int nx = x + rdx[d];
        int ny = y + rdy[d];

        while ((unsigned)nx < 8 && (unsigned)ny < 8)
        {
            const ChessPiece* p = &board[ny][nx];

            if (p->type != PIECE_NONE)
            {
                if (p->color == by && (p->type == PIECE_ROOK || p->type == PIECE_QUEEN))
                    return 1;
                break; // blocked
            }

            nx += rdx[d];
            ny += rdy[d];
        }
    }

    // 5) Bishop / Queen (diagonals)
    static const int bdx[4] = { 1, 1, -1, -1 };
    static const int bdy[4] = { 1, -1, 1, -1 };

    for (int d = 0; d < 4; d++)
    {
        int nx = x + bdx[d];
        int ny = y + bdy[d];

        while ((unsigned)nx < 8 && (unsigned)ny < 8)
        {
            const ChessPiece* p = &board[ny][nx];

            if (p->type != PIECE_NONE)
            {
                if (p->color == by && (p->type == PIECE_BISHOP || p->type == PIECE_QUEEN))
                    return 1;
                break; // blocked
            }

            nx += bdx[d];
            ny += bdy[d];
        }
    }

    return 0;
}

static int square_attacked_by_color(const ChessGame* g, int x, int y, ChessColor by)
{
    return square_attacked_on_board(g->board, x, y, by);
}

// Public API
ChessGame* chess_game_create(const ChessGameConfig* cfg)
{
    (void)cfg;

    ChessGame* g = (ChessGame*)chess_platform_alloc(sizeof(ChessGame), 16u);

    if (!g) return NULL;

    memset(g, 0, sizeof(ChessGame));
    chess_game_reset(g);

    return g;
}

void chess_game_destroy(ChessGame* game)
{
    if (!game) return;

    chess_platform_free(game);
}

ChessGame* chess_game_clone(const ChessGame* src)
{
    if (!src) return NULL;

    ChessGame* clone = (ChessGame*)chess_platform_alloc(sizeof(ChessGame), 16u);

    if (!clone) return NULL;

    memcpy(clone, src, sizeof(ChessGame));

    return clone;
}

ChessGame* chess_game_clone_for_search(const ChessGame* src)
{
    if (!src) return NULL;

    ChessGame* clone = (ChessGame*)chess_platform_alloc(sizeof(ChessGame), 16u);
    if (!clone) return NULL;

    memcpy(clone->board, src->board, sizeof(clone->board));
    clone->turn = src->turn;
    clone->history_count = 0;   // NOTE: This is intentional.
    clone->sel_x = 0;
    clone->sel_y = 0;
    clone->has_selection = false;
    clone->king_white_x = src->king_white_x;
    clone->king_white_y = src->king_white_y;
    clone->king_black_x = src->king_black_x;
    clone->king_black_y = src->king_black_y;
    clone->ep_x = src->ep_x;
    clone->ep_y = src->ep_y;
    clone->halfmove_clock = src->halfmove_clock;
    clone->fullmove_number = src->fullmove_number;

    return clone;
}

void chess_game_reset(ChessGame* game)
{
    memset(game, 0, sizeof(*game));
    chess_game_load_fen(game, "startpos");
}

static int file_to_x(char f)
{
    return f - 'a';
}

static ChessPieceType fen_char_to_piece(char c)
{
    switch (c)
    {
        case 'p': case 'P': return PIECE_PAWN;
        case 'n': case 'N': return PIECE_KNIGHT;
        case 'b': case 'B': return PIECE_BISHOP;
        case 'r': case 'R': return PIECE_ROOK;
        case 'q': case 'Q': return PIECE_QUEEN;
        case 'k': case 'K': return PIECE_KING;
        default: return PIECE_NONE;
    }
}

// TODO: FEN exporter (convert board → FEN) maybe via F7 Key?
static inline char piece_to_fen_char(ChessPieceType type, ChessColor color)
{
    char c = '?';

    switch (type) {
        case PIECE_PAWN:   c = 'p'; break;
        case PIECE_KNIGHT: c = 'n'; break;
        case PIECE_BISHOP: c = 'b'; break;
        case PIECE_ROOK:   c = 'r'; break;
        case PIECE_QUEEN:  c = 'q'; break;
        case PIECE_KING:   c = 'k'; break;
        default: return '?';
    }

    return (color == CHESS_WHITE) ? (c - 32) : c; // uppercase for white
}

void chess_game_to_fen(const ChessGame* game, char* out, size_t out_size)
{
    if (!game || !out || out_size == 0) return;

    char fen[256];
    char* p = fen;

    // 1. Piece placement (rank 8 to 1)
    for (int y = 7; y >= 0; y--)
    {
        int empty = 0;

        for (int x = 0; x < 8; x++)
        {
            const ChessPiece* pc = &game->board[y][x];

            if (pc->type == PIECE_NONE)
            {
                empty++;
                continue;
            }

            if (empty > 0)
            {
                *p++ = '0' + empty;
                empty = 0;
            }

            char c = piece_to_fen_char(pc->type, pc->color);
            *p++ = c;
        }

        if (empty > 0) {
            *p++ = '0' + empty;
        }

        if (y > 0)
            *p++ = '/';
    }

    *p++ = ' ';

    // 2. Side to move
    *p++ = (game->turn == TURN_WHITE) ? 'w' : 'b';
    *p++ = ' ';

    // 3. Castling rights
    bool any_castling = false;

    // White king-side rook (h1)
    const ChessPiece* wrk_h1 = &game->board[0][7];
    if (wrk_h1->type == PIECE_ROOK && wrk_h1->color == CHESS_WHITE && !piece_has_moved(wrk_h1))
    {
        *p++ = 'K';
        any_castling = true;
    }

    // White queen-side rook (a1)
    const ChessPiece* wrk_a1 = &game->board[0][0];
    if (wrk_a1->type == PIECE_ROOK && wrk_a1->color == CHESS_WHITE && !piece_has_moved(wrk_a1))
    {
        *p++ = 'Q';
        any_castling = true;
    }

    // Black king-side rook (h8)
    const ChessPiece* brk_h8 = &game->board[7][7];
    if (brk_h8->type == PIECE_ROOK && brk_h8->color == CHESS_BLACK && !piece_has_moved(brk_h8))
    {
        *p++ = 'k';
        any_castling = true;
    }

    // Black queen-side rook (a8)
    const ChessPiece* brk_a8 = &game->board[7][0];
    if (brk_a8->type == PIECE_ROOK && brk_a8->color == CHESS_BLACK && !piece_has_moved(brk_a8))
    {
        *p++ = 'q';
        any_castling = true;
    }

    if (!any_castling)
        *p++ = '-';

    *p++ = ' ';

    // 4. En passant target
    if (game->ep_x >= 0 && game->ep_y >= 0)
    {
        *p++ = 'a' + game->ep_x;
        *p++ = '1' + game->ep_y;
    } else
    {
        *p++ = '-';
    }

    *p++ = ' ';

    // 5. Halfmove clock
    p += snprintf(
        p,
        sizeof(fen) - (size_t)(p - fen),
        "%d ",
        game->halfmove_clock
    );

    // 6. Fullmove number
    p += snprintf(
        p,
        sizeof(fen) - (size_t)(p - fen),
        "%d",
        game->fullmove_number
    );

    // Null-terminate and copy to output
    *p = '\0';
    strncpy(out, fen, out_size);
    out[out_size - 1] = '\0';
}

//void chess_game_load_fen(ChessGame* game, const char* fen)
bool chess_game_load_fen(ChessGame* game, const char* fen)
{
    // if (!game || !fen) return;
    //
    // // Recognize the special keyword
    // if (strcmp(fen, "startpos") == 0) {
    //     chess_game_setup_startpos(game);
    //     return;
    // }

    if (!game || !fen)
        return false;

    // Recognize special keyword.
    if (strcmp(fen, "startpos") == 0)
    {
        chess_game_setup_startpos(game);
        return true;
    }

    // Otherwise parse full FEN
    memset(game->board, 0, sizeof(game->board));
    game->ep_x = -1;
    game->ep_y = -1;

    const char* p = fen;

    // 1. Piece placement
    int x = 0, y = 7;

    while (*p && y >= 0)
    {
        if (*p == '/')
        {
            y--;
            x = 0;
            p++;
            continue;
        }

        if (*p >= '1' && *p <= '8')
        {
            int empty = *p - '0';
            for (int i = 0; i < empty; i++)
            {
                clear_piece(&game->board[y][x]);
                x++;
            }
            p++;
            continue;
        }

        ChessPieceType type = fen_char_to_piece(*p);
        if (type != PIECE_NONE)
        {
            ChessColor color = (*p >= 'a' && *p <= 'z') ? CHESS_BLACK : CHESS_WHITE;

            bool is_kings_side = false;
            if (type == PIECE_ROOK || type == PIECE_KNIGHT || type == PIECE_BISHOP)
            {
                is_kings_side = (x >= 4);
            }

            set_piece(&game->board[y][x], type, color, is_kings_side);

            if (type == PIECE_KING)
            {
                if (color == CHESS_WHITE)
                {
                    game->king_white_x = x;
                    game->king_white_y = y;
                } else {
                    game->king_black_x = x;
                    game->king_black_y = y;
                }
            }

            x++;
            p++;
            continue;
        }

        break;
    }

    // 2. Side to move
    while (*p == ' ') p++;
    if (*p == 'w') game->turn = TURN_WHITE;
    else if (*p == 'b') game->turn = TURN_BLACK;
    p++;

    // 3. Castling rights
    while (*p == ' ')
        p++;

    if (*p == '-') {
        p++;
    } else
    {
        while (*p && *p != ' ')
        {
            char c = *p++;

            // White king-side rook (h1)
            if (c == 'K')
            {
                ChessPiece* rook = &game->board[0][7];
                piece_set_has_moved(rook, false);
            }

            // White queen-side rook (a1)
            if (c == 'Q')
            {
                ChessPiece* rook = &game->board[0][0];
                piece_set_has_moved(rook, false);
            }

            // Black king-side rook (h8)
            if (c == 'k')
            {
                ChessPiece* rook = &game->board[7][7];
                piece_set_has_moved(rook, false);
            }

            // Black queen-side rook (a8)
            if (c == 'q')
            {
                ChessPiece* rook = &game->board[7][0];
                piece_set_has_moved(rook, false);
            }
        }
    }

    // 4. En passant target square
    while (*p == ' ')
        p++;

    if (*p != '-')
    {
        int file = file_to_x(p[0]);
        int rank = p[1] - '1';
        game->ep_x = file;
        game->ep_y = rank;
        p += 2;
    } else
    {
        p++;
    }

    // 5. Halfmove clock
    while (*p == ' ') p++;

    bool ok;
    game->halfmove_clock = string_to_int(p, &ok);
    if (!ok)
        game->halfmove_clock = 0;


    // 6. Fullmove number
    while (*p && *p != ' ')
        p++;
    while (*p == ' ')
        p++;

    game->fullmove_number = string_to_int(p, &ok);

    if (!ok)
        game->fullmove_number = 1;

    return true;
}

// Check / mate / stalemate
bool chess_game_is_in_check(const ChessGame* game, ChessColor color) {
    // Get king position without branches
    int kx = (color == CHESS_WHITE) ? game->king_white_x : game->king_black_x;
    int ky = (color == CHESS_WHITE) ? game->king_white_y : game->king_black_y;

    // Opponent color
    ChessColor attacker = (color ^ 1); // flips WHITE<->BLACK

    // Check if king square is attacked
    return square_attacked_by_color(game, kx, ky, attacker);
}

// Forward declare
static int chess_game_generate_legal_moves_for_side(const ChessGame* game,
                                                    ChessColor side,
                                                    ChessMove* out,
                                                    int max_moves);

bool chess_game_is_checkmate(const ChessGame* game, ChessColor color)
{
    if (!game || !chess_game_is_in_check(game, color))
        return false;

    ChessMove moves[CHESS_MAX_MOVES];
    return chess_game_generate_legal_moves_for_side(game, color, moves, CHESS_MAX_MOVES) == 0;
}

bool chess_game_is_stalemate(const ChessGame* game, ChessColor color)
{
    if (!game || chess_game_is_in_check(game, color))
        return false;

    ChessMove moves[CHESS_MAX_MOVES];
    return chess_game_generate_legal_moves_for_side(game, color, moves, CHESS_MAX_MOVES) == 0;
}

static inline void add_move_safe(ChessMove* out, int* count, int max_moves,
                                 int fx, int fy, int tx, int ty,
                                 ChessPieceType promo,
                                 bool is_capture, bool is_castling, bool is_ep)
{
    if (*count >= max_moves)
        return;

    out[*count] = (ChessMove){
        .from_x = fx, .from_y = fy,
        .to_x   = tx, .to_y   = ty,
        .promotion    = promo,
        .is_capture   = is_capture,
        .is_castling  = is_castling,
        .is_en_passant = is_ep
    };

    (*count)++;
}

static void generate_pawn_moves(const ChessGame* g,
                                int x, int y,
                                ChessColor color,
                                ChessMove* out, int* count, int max_moves)
{
    int dir        = (color == CHESS_WHITE) ? 1 : -1;
    int start_rank = (color == CHESS_WHITE) ? 1 : 6;
    int last_rank  = (color == CHESS_WHITE) ? 7 : 0;

    int ny = y + dir;

    // 1) Forward move (one square)
    if ((unsigned)ny < 8)
    {

        const ChessPiece* fwd = &g->board[ny][x];

        if (fwd->type == PIECE_NONE)
        {

            // Promotion?
            if (ny == last_rank)
            {
                add_move_safe(out, count, max_moves, x, y, x, ny, PIECE_QUEEN,  false, false, false);
                add_move_safe(out, count, max_moves, x, y, x, ny, PIECE_ROOK,   false, false, false);
                add_move_safe(out, count, max_moves, x, y, x, ny, PIECE_BISHOP, false, false, false);
                add_move_safe(out, count, max_moves, x, y, x, ny, PIECE_KNIGHT, false, false, false);
            } else
            {
                add_move_safe(out, count, max_moves, x, y, x, ny, PIECE_NONE, false, false, false);

                // Double push
                if (y == start_rank)
                {
                    int ny2 = y + 2 * dir;
                    if ((unsigned)ny2 < 8)
                    {
                        const ChessPiece* fwd2 = &g->board[ny2][x];
                        if (fwd2->type == PIECE_NONE) {
                            add_move_safe(out, count, max_moves, x, y, x, ny2, PIECE_NONE, false, false, false);
                        }
                    }
                }
            }
        }
    }

    // 2) Captures (left + right)
    int nyc = y + dir;
    if ((unsigned)nyc < 8)
    {

        // Left capture
        int nx = x - 1;
        if ((unsigned)nx < 8)
        {
            const ChessPiece* tgt = &g->board[nyc][nx];
            if (tgt->type != PIECE_NONE && tgt->color != color)
            {

                if (nyc == last_rank)
                {
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_QUEEN,  true, false, false);
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_ROOK,   true, false, false);
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_BISHOP, true, false, false);
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_KNIGHT, true, false, false);
                } else
                {
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_NONE, true, false, false);
                }
            }
        }

        // Right capture
        nx = x + 1;
        if ((unsigned)nx < 8)
        {
            const ChessPiece* tgt = &g->board[nyc][nx];
            if (tgt->type != PIECE_NONE && tgt->color != color)
            {

                if (nyc == last_rank)
                {
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_QUEEN,  true, false, false);
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_ROOK,   true, false, false);
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_BISHOP, true, false, false);
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_KNIGHT, true, false, false);
                } else
                {
                    add_move_safe(out, count, max_moves, x, y, nx, nyc, PIECE_NONE, true, false, false);
                }
            }
        }
    }

    // 3) En passant
    if (g->ep_x >= 0)
    {
        int nx = g->ep_x;
        int ny_ep = g->ep_y;

        if (ny_ep == y + dir && (nx == x - 1 || nx == x + 1))
        {
            add_move_safe(out, count, max_moves,
                          x, y, nx, ny_ep,
                          PIECE_NONE, true, false, true);
        }
    }
}

static void generate_knight_moves(const ChessGame* g,
                                  int x, int y,
                                  ChessColor color,
                                  ChessMove* out, int* count, int max_moves)
{
    static const int offsets[8][2] =
    {
        { 1,  2}, { 2,  1}, { 2, -1}, { 1, -2},
        {-1, -2}, {-2, -1}, {-2,  1}, {-1,  2}
    };

    for (int i = 0; i < 8; i++)
    {

        int nx = x + offsets[i][0];
        int ny = y + offsets[i][1];

        // Fast unsigned bounds check
        if ((unsigned)nx >= 8 || (unsigned)ny >= 8)
            continue;

        const ChessPiece* tgt = &g->board[ny][nx];

        // Empty square
        if (tgt->type == PIECE_NONE)
        {
            add_move_safe(out, count, max_moves,
                          x, y, nx, ny,
                          PIECE_NONE, false, false, false);
        }
        // Capture
        else if (tgt->color != color)
        {
            add_move_safe(out, count, max_moves,
                          x, y, nx, ny,
                          PIECE_NONE, true, false, false);
        }
    }
}

static void generate_sliding_moves(const ChessGame* g,
                                   int x, int y,
                                   ChessColor color,
                                   const int dirs[][2], int dir_count,
                                   ChessMove* out, int* count, int max_moves)
{
    for (int d = 0; d < dir_count; d++)
    {
        int dx = dirs[d][0];
        int dy = dirs[d][1];

        int nx = x + dx;
        int ny = y + dy;

        while ((unsigned)nx < 8 && (unsigned)ny < 8)
        {

            const ChessPiece* tgt = &g->board[ny][nx];

            if (tgt->type == PIECE_NONE)
            {
                add_move_safe(out, count, max_moves,
                              x, y, nx, ny,
                              PIECE_NONE, false, false, false);
            } else
            {
                if (tgt->color != color)
                {
                    add_move_safe(out, count, max_moves,
                                  x, y, nx, ny,
                                  PIECE_NONE, true, false, false);
                }
                break; // blocked
            }

            nx += dx;
            ny += dy;
        }
    }
}

static void generate_bishop_moves(const ChessGame* g,
                                  int x, int y,
                                  ChessColor color,
                                  ChessMove* out, int* count, int max_moves)
{
    static const int dirs[4][2] = {{ 1,  1}, { 1, -1}, {-1,  1}, {-1, -1}};
    generate_sliding_moves(g, x, y, color, dirs, 4, out, count, max_moves);
}

static void generate_rook_moves(const ChessGame* g,
                                int x, int y,
                                ChessColor color,
                                ChessMove* out, int* count, int max_moves)
{
    static const int dirs[4][2] = {{ 1,  0}, {-1,  0}, { 0,  1}, { 0, -1}};
    generate_sliding_moves(g, x, y, color, dirs, 4, out, count, max_moves);
}

static void generate_queen_moves(const ChessGame* g,
                                 int x, int y,
                                 ChessColor color,
                                 ChessMove* out, int* count, int max_moves)
{
    static const int dirs[8][2] = {{ 1,  0}, {-1,  0}, { 0,  1}, { 0, -1}, { 1,  1}, { 1, -1}, {-1,  1}, {-1, -1}};
    generate_sliding_moves(g, x, y, color, dirs, 8, out, count, max_moves);
}

static void generate_king_moves(const ChessGame* g,
                                int x, int y,
                                ChessColor color,
                                ChessMove* out, int* count, int max_moves)
{
    // Normal king moves
    for (int dy = -1; dy <= 1; dy++)
    {
        for (int dx = -1; dx <= 1; dx++)
        {
            if (dx == 0 && dy == 0)
                continue;

            int nx = x + dx;
            int ny = y + dy;

            if ((unsigned)nx >= 8 || (unsigned)ny >= 8)
                continue;

            const ChessPiece* tgt = &g->board[ny][nx];

            if (tgt->type == PIECE_NONE)
            {
                add_move_safe(out, count, max_moves,
                              x, y, nx, ny,
                              PIECE_NONE, false, false, false);
            } else if (tgt->color != color)
            {
                add_move_safe(out, count, max_moves,
                              x, y, nx, ny,
                              PIECE_NONE, true, false, false);
            }
        }
    }

    // Castling
    const ChessPiece* king = &g->board[y][x];
    if (king->type != PIECE_KING || piece_has_moved(king))
        return;

    int rank = (color == CHESS_WHITE) ? 0 : 7;
    ChessColor enemy = color ^ 1;

    // King cannot castle out of check
    if (square_attacked_by_color(g, x, y, enemy))
        return;

    // Kingside castle
    {
        const ChessPiece* rook = &g->board[rank][7];
        if (rook->type == PIECE_ROOK && !piece_has_moved(rook))
        {

            const ChessPiece* f  = &g->board[rank][5];
            const ChessPiece* g2 = &g->board[rank][6];

            if (f->type == PIECE_NONE && g2->type == PIECE_NONE)
            {
                if (!square_attacked_by_color(g, 5, rank, enemy) && !square_attacked_by_color(g, 6, rank, enemy))
                {

                    add_move_safe(out, count, max_moves,
                                  x, y, 6, rank,
                                  PIECE_NONE, false, true, false);
                }
            }
        }
    }

    // Queenside castle
    {
        const ChessPiece* rook = &g->board[rank][0];
        if (rook->type == PIECE_ROOK && !piece_has_moved(rook))
        {

            const ChessPiece* d = &g->board[rank][3];
            const ChessPiece* c = &g->board[rank][2];
            const ChessPiece* b = &g->board[rank][1];

            if (d->type == PIECE_NONE && c->type == PIECE_NONE && b->type == PIECE_NONE)
            {

                if (!square_attacked_by_color(g, 3, rank, enemy) && !square_attacked_by_color(g, 2, rank, enemy))
                {

                    add_move_safe(out, count, max_moves,
                                  x, y, 2, rank,
                                  PIECE_NONE, false, true, false);
                }
            }
        }
    }
}

static void attack_state_save_square(const ChessAttackState* state, ChessAttackUndo* undo, int x, int y)
{
    for (int i = 0; i < undo->count; i++)
        if (undo->x[i] == x && undo->y[i] == y)
            return;

    int i = undo->count++;
    undo->x[i] = x;
    undo->y[i] = y;
    undo->pieces[i] = state->board[y][x];
}

static void attack_state_make_move(ChessAttackState* state, const ChessMove* m, ChessAttackUndo* undo)
{
    int fx = m->from_x, fy = m->from_y;
    int tx = m->to_x, ty = m->to_y;
    ChessPiece moved = state->board[fy][fx];

    undo->count = 0;
    undo->king_white_x = state->king_white_x;
    undo->king_white_y = state->king_white_y;
    undo->king_black_x = state->king_black_x;
    undo->king_black_y = state->king_black_y;

    attack_state_save_square(state, undo, fx, fy);
    attack_state_save_square(state, undo, tx, ty);

    if (m->is_en_passant)
    {
        int dir = moved.color == CHESS_WHITE ? -1 : 1;
        attack_state_save_square(state, undo, tx, ty + dir);
    }

    int rank = moved.color == CHESS_WHITE ? 0 : 7;
    int rook_from_x = tx == 6 ? 7 : 0;
    int rook_to_x = tx == 6 ? 5 : 3;

    if (m->is_castling)
    {
        attack_state_save_square(state, undo, rook_from_x, rank);
        attack_state_save_square(state, undo, rook_to_x, rank);
    }

    if (m->is_en_passant)
    {
        int dir = moved.color == CHESS_WHITE ? -1 : 1;
        ChessPiece* captured = &state->board[ty + dir][tx];
        captured->type = PIECE_NONE;
        captured->flags = 0;
    }

    state->board[ty][tx] = moved;
    state->board[fy][fx].type = PIECE_NONE;
    state->board[fy][fx].flags = 0;

    if (m->promotion != PIECE_NONE)
        state->board[ty][tx].type = m->promotion;

    if (moved.type == PIECE_KING)
    {
        if (moved.color == CHESS_WHITE)
        {
            state->king_white_x = tx;
            state->king_white_y = ty;
        }
        else
        {
            state->king_black_x = tx;
            state->king_black_y = ty;
        }
    }

    if (m->is_castling)
    {
        ChessPiece* rook_from = &state->board[rank][rook_from_x];
        ChessPiece* rook_to = &state->board[rank][rook_to_x];

        *rook_to = *rook_from;
        rook_from->type = PIECE_NONE;
        rook_from->flags = 0;
    }
}

static void attack_state_unmake_move(ChessAttackState* state, const ChessAttackUndo* undo)
{
    for (int i = 0; i < undo->count; i++)
        state->board[undo->y[i]][undo->x[i]] = undo->pieces[i];

    state->king_white_x = undo->king_white_x;
    state->king_white_y = undo->king_white_y;
    state->king_black_x = undo->king_black_x;
    state->king_black_y = undo->king_black_y;
}

static int attack_state_is_in_check(const ChessAttackState* state, ChessColor color)
{
    int kx = color == CHESS_WHITE ? state->king_white_x : state->king_black_x;
    int ky = color == CHESS_WHITE ? state->king_white_y : state->king_black_y;
    return square_attacked_on_board(state->board, kx, ky, (ChessColor)(color ^ 1));
}

static int chess_game_generate_legal_moves_for_side(const ChessGame* game,
                                                    ChessColor side,
                                                    ChessMove* out,
                                                    int max_moves)
{
    if (!game || !out || max_moves <= 0)
        return 0;

    if (max_moves > CHESS_MAX_MOVES)
        max_moves = CHESS_MAX_MOVES;

    // 1) Generate pseudo-legal moves
    ChessMove pseudo[CHESS_MAX_MOVES];
    int pseudo_count = 0;

    for (int y = 0; y < 8; y++)
    {
        const ChessPiece* row = game->board[y];   // cache row pointer

        for (int x = 0; x < 8; x++)
        {

            const ChessPiece* p = &row[x];
            if (p->type == PIECE_NONE || p->color != side)
                continue;

            switch (p->type) {
                case PIECE_PAWN:
                    generate_pawn_moves(game, x, y, side, pseudo, &pseudo_count, max_moves);
                    break;

                case PIECE_KNIGHT:
                    generate_knight_moves(game, x, y, side,   pseudo, &pseudo_count, max_moves);
                    break;

                case PIECE_BISHOP:
                    generate_bishop_moves(game, x, y, side,   pseudo, &pseudo_count, max_moves);
                    break;

                case PIECE_ROOK:
                    generate_rook_moves(game, x, y, side, pseudo, &pseudo_count, max_moves);
                    break;

                case PIECE_QUEEN:
                    generate_queen_moves(game, x, y, side,  pseudo, &pseudo_count, max_moves);
                    break;

                case PIECE_KING:
                    generate_king_moves(game, x, y, side, pseudo, &pseudo_count, max_moves);
                    break;

                case PIECE_NONE: // No moves for empty square
                    break;
            }

            if (pseudo_count >= max_moves)
                goto filtering;
        }
    }

    filtering:
    {
        int legal_count = 0;
        ChessAttackState test;

        memcpy(test.board, game->board, sizeof(test.board));
        test.king_white_x = game->king_white_x;
        test.king_white_y = game->king_white_y;
        test.king_black_x = game->king_black_x;
        test.king_black_y = game->king_black_y;

        for (int i = 0; i < pseudo_count && legal_count < max_moves; i++)
        {
            ChessAttackUndo undo;
            attack_state_make_move(&test, &pseudo[i], &undo);

            if (!attack_state_is_in_check(&test, side))
                out[legal_count++] = pseudo[i];

            attack_state_unmake_move(&test, &undo);
        }

        return legal_count;
    }
}

int chess_game_generate_legal_moves(const ChessGame* game,
                                    ChessMove* out,
                                    int max_moves)
{
    if (!game)
        return 0;

    ChessColor side = game->turn == TURN_WHITE ? CHESS_WHITE : CHESS_BLACK;
    return chess_game_generate_legal_moves_for_side(game, side, out, max_moves);
}

bool chess_game_apply_move(ChessGame* game, const ChessMove* move)
{
    if (!game || !move) return false;
    if (game->history_count >= CHESS_MAX_HISTORY) return false;

    ChessPiece* from = get_piece_mut(game, move->from_x, move->from_y);
    if (!from || from->type == PIECE_NONE) return false;

    ChessPiece* to = get_piece_mut(game, move->to_x, move->to_y);
    if (!to) return false;

    ChessPiece moved = *from;

    ChessPiece* ep_capture = NULL;
    ChessPiece* rook_from = NULL;
    ChessPiece* rook_to = NULL;

    int rank = moved.color == CHESS_WHITE ? 0 : 7;

    if (move->is_en_passant)
    {
        int dir = moved.color == CHESS_WHITE ? -1 : 1;

        ep_capture = get_piece_mut(game, move->to_x, move->to_y + dir);

        if (!ep_capture || ep_capture->type != PIECE_PAWN || ep_capture->color == moved.color || to->type != PIECE_NONE)    return false;
    }

    if (move->is_castling)
    {
        int rook_x    = move->to_x == 6 ? 7 : move->to_x == 2 ? 0 : -1;
        int rook_to_x = move->to_x == 6 ? 5 : move->to_x == 2 ? 3 : -1;

        if (moved.type != PIECE_KING || move->from_y != rank || move->to_y != rank || rook_x < 0)   return false;

        rook_from = get_piece_mut(game, rook_x, rank);
        rook_to   = get_piece_mut(game, rook_to_x, rank);

        if (!rook_from || !rook_to || rook_from->type != PIECE_ROOK || rook_from->color != moved.color || rook_to->type != PIECE_NONE)  return false;
    }

    ChessHistoryEntry* h = &game->history[game->history_count];

    h->move = *move;
    h->from_x = move->from_x;
    h->from_y = move->from_y;
    h->to_x = move->to_x;
    h->to_y = move->to_y;

    h->moved_from = moved;
    h->captured = move->is_en_passant ? *ep_capture : *to;
    h->castling_rook = move->is_castling ? *rook_from : (ChessPiece){0};

    h->prev_ep_x = game->ep_x;
    h->prev_ep_y = game->ep_y;
    h->prev_halfmove_clock = game->halfmove_clock;
    h->prev_fullmove_number = game->fullmove_number;

    h->prev_king_white_x = game->king_white_x;
    h->prev_king_white_y = game->king_white_y;
    h->prev_king_black_x = game->king_black_x;
    h->prev_king_black_y = game->king_black_y;

    h->prev_turn = game->turn;

    int is_pawn_move = moved.type == PIECE_PAWN;
    int is_capture = move->is_capture;

    if (move->is_en_passant)
        clear_piece(ep_capture);

    *to = moved;
    clear_piece(from);

    if (move->promotion != PIECE_NONE)
        to->type = move->promotion;

    piece_set_has_moved(to, true);

    if (to->type == PIECE_KING)
    {
        if (to->color == CHESS_WHITE)
        {
            game->king_white_x = move->to_x;
            game->king_white_y = move->to_y;
        }
        else
        {
            game->king_black_x = move->to_x;
            game->king_black_y = move->to_y;
        }
    }

    if (move->is_castling)
    {
        *rook_to = *rook_from;
        clear_piece(rook_from);
        piece_set_has_moved(rook_to, true);
    }

    if (is_pawn_move || is_capture)
        game->halfmove_clock = 0;
    else
        game->halfmove_clock++;

    game->ep_x = -1;
    game->ep_y = -1;

    if (is_pawn_move && moved.color == CHESS_WHITE && move->from_y == 1 && move->to_y == 3)
    {
        game->ep_x = move->to_x;
        game->ep_y = 2;
    }
    else if (is_pawn_move && moved.color == CHESS_BLACK && move->from_y == 6 && move->to_y == 4)
    {
        game->ep_x = move->to_x;
        game->ep_y = 5;
    }

    if (game->turn == TURN_BLACK)
        game->fullmove_number++;

    game->turn = game->turn == TURN_WHITE ? TURN_BLACK : TURN_WHITE;

    game->history_count++;
    return true;
}

bool chess_game_undo_move(ChessGame* game)
{
    if (!game || game->history_count == 0) return false;

    game->history_count--;

    ChessHistoryEntry* h = &game->history[game->history_count];
    const ChessMove* m = &h->move;

    game->ep_x = h->prev_ep_x;
    game->ep_y = h->prev_ep_y;
    game->halfmove_clock = h->prev_halfmove_clock;
    game->fullmove_number = h->prev_fullmove_number;
    game->turn = h->prev_turn;

    game->king_white_x = h->prev_king_white_x;
    game->king_white_y = h->prev_king_white_y;
    game->king_black_x = h->prev_king_black_x;
    game->king_black_y = h->prev_king_black_y;

    ChessPiece* from = &game->board[h->from_y][h->from_x];
    ChessPiece* to = &game->board[h->to_y][h->to_x];

    clear_piece(from);
    clear_piece(to);

    *from = h->moved_from;

    if (m->is_en_passant)
    {
        int dir = h->moved_from.color == CHESS_WHITE ? -1 : 1;

        ChessPiece* cap_sq = &game->board[h->to_y + dir][h->to_x];

        *cap_sq = h->captured;
    }
    else
    {
        *to = h->captured;
    }

    if (m->is_castling)
    {
        int rank = h->moved_from.color == CHESS_WHITE ? 0 : 7;

        if (m->to_x == 6)
        {
            ChessPiece* rook_from = &game->board[rank][5];
            ChessPiece* rook_to = &game->board[rank][7];

            *rook_to = h->castling_rook;
            clear_piece(rook_from);
        }
        else if (m->to_x == 2)
        {
            ChessPiece* rook_from = &game->board[rank][3];
            ChessPiece* rook_to = &game->board[rank][0];

            *rook_to = h->castling_rook;
            clear_piece(rook_from);
        }
    }

    return true;
}

// Input helpers
bool chess_game_select_square(ChessGame* game, int x, int y)
{
    if (!in_bounds(x, y))
        return false;

    game->sel_x = x;
    game->sel_y = y;
    game->has_selection = true;
    return true;
}

bool chess_game_has_selection(const ChessGame* game)
{
    return game->has_selection;
}

void chess_game_clear_selection(ChessGame* game)
{
    game->has_selection = false;
}

int chess_game_get_legal_moves_for_selected(const ChessGame* game, ChessMove* out)
{
    if (!game || !out || !game->has_selection)
        return 0;

    ChessMove all[CHESS_MAX_MOVES];
    int total = chess_game_generate_legal_moves(game, all, CHESS_MAX_MOVES);

    if (total < 0 || total > CHESS_MAX_MOVES) return 0;

    int count = 0;

    for (int i = 0; i < total && count < CHESS_MAX_MOVES; i++)
    {
        if (all[i].from_x == game->sel_x && all[i].from_y == game->sel_y)
        {
            out[count++] = all[i];
        }
    }

    if (count < 0 || count > CHESS_MAX_MOVES) return 0;

    return count;
}

// Getters
bool chess_game_get_selection(const ChessGame* game, int* out_x, int* out_y)
{
    if (!game->has_selection)
        return false;

    if (out_x) *out_x = game->sel_x;
    if (out_y) *out_y = game->sel_y;

    return true;
}

bool chess_game_get_last_move(const ChessGame* game, ChessMove* out)
{
    if (game->history_count == 0)
        return false;

    *out = game->history[game->history_count - 1].move;
    return true;
}

ChessPiece* chess_game_get_piece_ptr(ChessGame* g, int x, int y)
{
    return &g->board[y][x];
}

ChessTurn chess_game_get_turn(const ChessGame* game)
{
    return game->turn;
}

void chess_game_force_turn(ChessGame* game, ChessTurn turn)
{
    if (!game) return;
    game->turn = turn;
}

ChessPiece chess_game_get_piece_at(const ChessGame* game, int x, int y)
{
    ChessPiece empty = { .type = PIECE_NONE, .color = CHESS_WHITE, .flags = 0 };

    if (!game)
        return empty;

    if ((unsigned)x >= 8 || (unsigned)y >= 8)
        return empty;

    return game->board[y][x];
}

