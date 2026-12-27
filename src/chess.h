/* ANetCHESS -- the board and the rules: a C port of the board representation
 * and move generation of chess.js (Jeff Hlywa, BSD license; see
 * docs/THIRD-PARTY.txt), checked with perft (tests/test_rules.c).
 * Draws, notation and what a move is called are in rules.c. */
#ifndef ANETCHESS_CHESS_H
#define ANETCHESS_CHESS_H

#include <stddef.h>
#include <stdint.h>

#define CHESS_WHITE 'w'
#define CHESS_BLACK 'b'

#define CHESS_PAWN   'p'
#define CHESS_KNIGHT 'n'
#define CHESS_BISHOP 'b'
#define CHESS_ROOK   'r'
#define CHESS_QUEEN  'q'
#define CHESS_KING   'k'

#define CHESS_EMPTY_SQ (-1)

/* Move flag bits -- same values as chess.js's BITS object, so a
 * flags integer can be tested/OR'd the same way. */
#define CHESS_NORMAL       1u
#define CHESS_CAPTURE      2u
#define CHESS_BIG_PAWN     4u
#define CHESS_EP_CAPTURE   8u
#define CHESS_PROMOTION    16u
#define CHESS_KSIDE_CASTLE 32u
#define CHESS_QSIDE_CASTLE 64u

#define CHESS_MAX_MOVES 256
#define CHESS_MAX_HISTORY 2048      /* half moves; rules.c calls a game a draw before that */
#define CHESS_FEN_MAX 128

typedef struct {
    char type;   /* CHESS_PAWN/KNIGHT/BISHOP/ROOK/QUEEN/KING, or 0 = empty */
    char color;  /* CHESS_WHITE or CHESS_BLACK; meaningless if type == 0 */
} ChessPiece;

typedef struct {
    char color;          /* side that made the move */
    int from, to;        /* 0x88 squares */
    unsigned int flags;  /* CHESS_* bits above, OR'd together */
    char piece;          /* piece type that moved (pre-promotion) */
    char captured;       /* captured piece type, or 0 if none */
    char promotion;      /* promotion piece type, or 0 if none */
} ChessMove;

typedef struct {
    ChessMove move;
    int kings[2];
    char turn;
    int castling[2];
    int ep_square;
    int half_moves;
    int move_number;
    uint64_t hash;
} ChessHistoryEntry;

typedef struct {
    ChessPiece board[128];
    int kings[2];         /* index via chess_color_index() */
    char turn;
    int castling[2];      /* bitmask of CHESS_KSIDE_CASTLE|CHESS_QSIDE_CASTLE */
    int ep_square;         /* CHESS_EMPTY_SQ if none */
    int half_moves;
    int move_number;
    uint64_t hash;         /* the position: same pieces, turn, castling and en passant rights = same number */
    ChessHistoryEntry history[CHESS_MAX_HISTORY];
    int history_len;
} ChessGame;

/* Standard starting position. */
void chess_init(ChessGame *g);

/* Wipes the board (no pieces, white to move, no castling rights). */
void chess_clear(ChessGame *g);

/* Loads a FEN string. Returns 1 on success, 0 if the FEN is malformed
 * (board left unchanged on failure). */
int chess_load_fen(ChessGame *g, const char *fen);

/* Writes the current position as a FEN string into out (must be at
 * least CHESS_FEN_MAX bytes). */
void chess_generate_fen(const ChessGame *g, char *out, size_t outsize);

/* Square helpers. `square` is algebraic notation, e.g. "e4". Returns
 * CHESS_EMPTY_SQ for an invalid square name. */
int chess_square_from_algebraic(const char *square);
void chess_algebraic_from_square(int sq, char out[3]);

/* Board access by algebraic square name. chess_get returns 1 and
 * fills type/color (via the pointers) if a piece is present, 0 (leaving them
 * untouched) if the square is empty or invalid. chess_put returns 0
 * if the piece/square is invalid, or a second king of the same color
 * would be placed. chess_remove returns 1 if a piece was removed. */
int chess_get(const ChessGame *g, const char *square, char *type, char *color);
int chess_put(ChessGame *g, char type, char color, const char *square);
int chess_remove(ChessGame *g, const char *square);

/* Generates moves for the side to move into `out` (capacity
 * `max_out`, CHESS_MAX_MOVES is always enough for any real position).
 * If `square` is non-NULL, only moves from that square are generated
 * (used for a UI asking "what can this piece do"). If `legal` is
 * false, pseudo-legal moves are returned (may leave the mover's own
 * king in check) -- used internally by check detection; callers
 * building a move list for a player should always pass legal=1.
 * Returns the number of moves written. */
int chess_generate_moves(ChessGame *g, ChessMove *out, int max_out,
                          const char *square, int legal);

/* Applies a move (must be one chess_generate_moves actually
 * produced -- this does not itself validate legality). */
void chess_make_move(ChessGame *g, const ChessMove *move);

/* Undoes the last move. Returns 1 and fills *out if there was a move
 * to undo, 0 (history empty) otherwise. */
int chess_undo_move(ChessGame *g, ChessMove *out);

int chess_in_check(ChessGame *g);
int chess_attacked(const ChessGame *g, char by, int square);     /* does that color attack it? */
int chess_king_attacked(const ChessGame *g, char color);
int chess_in_checkmate(ChessGame *g);
int chess_in_stalemate(ChessGame *g);

/* Node-counting move-generation exerciser, ported from chess.js's own
 * perft(). Not used at runtime -- exists so this engine's move
 * generator can be verified against published perft reference values
 * (chessprogramming.org/Perft_Results) independently of chess.js,
 * the same way a real chess engine test suite would. */
long chess_perft(ChessGame *g, int depth);

/* Standard relative piece values (pawn=100 .. queen=900, king=0),
 * scaled x100 for integer math. Shared by chess_ai.c's evaluation and
 * the UI's material-score display so both agree on one definition. */
int chess_piece_value(char type);

#endif /* ANETCHESS_CHESS_H */
