/* ANetCHESS -- the board and the rules.  See chess.h. */
#include "chess.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define RANK_1 7
#define RANK_2 6
#define RANK_3 5
#define RANK_4 4
#define RANK_5 3
#define RANK_6 2
#define RANK_7 1
#define RANK_8 0

#define SQ_A8 0
#define SQ_H1 119
#define SQ_A1 112
#define SQ_H8 7

static int cidx(char color) { return color == CHESS_WHITE ? 0 : 1; }
static char swap_color(char c) { return c == CHESS_WHITE ? CHESS_BLACK : CHESS_WHITE; }
static int rank_of(int sq) { return sq >> 4; }
static int file_of(int sq) { return sq & 15; }

static const int PAWN_OFFSETS[2][4] = {
    { -16, -32, -17, -15 },  /* white */
    {  16,  32,  17,  15 },  /* black */
};

static const int KNIGHT_OFFSETS[8] = { -18, -33, -31, -14, 18, 33, 31, 14 };
static const int BISHOP_OFFSETS[4] = { -17, -15, 17, 15 };
static const int ROOK_OFFSETS[4]   = { -16, 1, 16, -1 };
static const int QUEEN_OFFSETS[8]  = { -17, -16, -15, 1, 17, 16, 15, -1 };
static const int KING_OFFSETS[8]   = { -17, -16, -15, 1, 17, 16, 15, -1 };

static void piece_offsets(char type, const int **offs, int *count)
{
    switch (type) {
        case CHESS_KNIGHT: *offs = KNIGHT_OFFSETS; *count = 8; return;
        case CHESS_BISHOP: *offs = BISHOP_OFFSETS; *count = 4; return;
        case CHESS_ROOK:   *offs = ROOK_OFFSETS;   *count = 4; return;
        case CHESS_QUEEN:  *offs = QUEEN_OFFSETS;  *count = 8; return;
        case CHESS_KING:   *offs = KING_OFFSETS;   *count = 8; return;
        default:           *offs = NULL;           *count = 0; return;
    }
}

static int piece_shift(char type)
{
    switch (type) {
        case CHESS_PAWN:   return 0;
        case CHESS_KNIGHT: return 1;
        case CHESS_BISHOP: return 2;
        case CHESS_ROOK:   return 3;
        case CHESS_QUEEN:  return 4;
        case CHESS_KING:   return 5;
        default:           return 0;
    }
}

typedef struct { int square; unsigned int flag; } RookSpot;
static const RookSpot ROOKS[2][2] = {
    { { SQ_A1, CHESS_QSIDE_CASTLE }, { SQ_H1, CHESS_KSIDE_CASTLE } }, /* white */
    { { SQ_A8, CHESS_QSIDE_CASTLE }, { SQ_H8, CHESS_KSIDE_CASTLE } }, /* black */
};

/* Transcribed verbatim from chess.js's ATTACKS table. Indexed by
 * (attacker_square - target_square) + 119. Each entry is a bitmask of
 * which piece types (via piece_shift) could attack along that
 * relative offset, IF the path isn't blocked (see RAYS below). */
static const int ATTACKS[239] = {
    20, 0, 0, 0, 0, 0, 0, 24,  0, 0, 0, 0, 0, 0,20, 0,
     0,20, 0, 0, 0, 0, 0, 24,  0, 0, 0, 0, 0,20, 0, 0,
     0, 0,20, 0, 0, 0, 0, 24,  0, 0, 0, 0,20, 0, 0, 0,
     0, 0, 0,20, 0, 0, 0, 24,  0, 0, 0,20, 0, 0, 0, 0,
     0, 0, 0, 0,20, 0, 0, 24,  0, 0,20, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0,20, 2, 24,  2,20, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0, 2,53, 56, 53, 2, 0, 0, 0, 0, 0, 0,
    24,24,24,24,24,24,56,  0, 56,24,24,24,24,24,24, 0,
     0, 0, 0, 0, 0, 2,53, 56, 53, 2, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0,20, 2, 24,  2,20, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0,20, 0, 0, 24,  0, 0,20, 0, 0, 0, 0, 0,
     0, 0, 0,20, 0, 0, 0, 24,  0, 0, 0,20, 0, 0, 0, 0,
     0, 0,20, 0, 0, 0, 0, 24,  0, 0, 0, 0,20, 0, 0, 0,
     0,20, 0, 0, 0, 0, 0, 24,  0, 0, 0, 0, 0,20, 0, 0,
    20, 0, 0, 0, 0, 0, 0, 24,  0, 0, 0, 0, 0, 0,20,
};

/* Also verbatim from chess.js. Same indexing as ATTACKS; gives the
 * step direction to walk from the attacker toward the target square
 * when checking whether a sliding piece's path is blocked. */
static const int RAYS[239] = {
     17,  0,  0,  0,  0,  0,  0, 16,  0,  0,  0,  0,  0,  0, 15, 0,
      0, 17,  0,  0,  0,  0,  0, 16,  0,  0,  0,  0,  0, 15,  0, 0,
      0,  0, 17,  0,  0,  0,  0, 16,  0,  0,  0,  0, 15,  0,  0, 0,
      0,  0,  0, 17,  0,  0,  0, 16,  0,  0,  0, 15,  0,  0,  0, 0,
      0,  0,  0,  0, 17,  0,  0, 16,  0,  0, 15,  0,  0,  0,  0, 0,
      0,  0,  0,  0,  0, 17,  0, 16,  0, 15,  0,  0,  0,  0,  0, 0,
      0,  0,  0,  0,  0,  0, 17, 16, 15,  0,  0,  0,  0,  0,  0, 0,
      1,  1,  1,  1,  1,  1,  1,  0, -1, -1,  -1,-1, -1, -1, -1, 0,
      0,  0,  0,  0,  0,  0,-15,-16,-17,  0,  0,  0,  0,  0,  0, 0,
      0,  0,  0,  0,  0,-15,  0,-16,  0,-17,  0,  0,  0,  0,  0, 0,
      0,  0,  0,  0,-15,  0,  0,-16,  0,  0,-17,  0,  0,  0,  0, 0,
      0,  0,  0,-15,  0,  0,  0,-16,  0,  0,  0,-17,  0,  0,  0, 0,
      0,  0,-15,  0,  0,  0,  0,-16,  0,  0,  0,  0,-17,  0,  0, 0,
      0,-15,  0,  0,  0,  0,  0,-16,  0,  0,  0,  0,  0,-17,  0, 0,
    -15,  0,  0,  0,  0,  0,  0,-16,  0,  0,  0,  0,  0,  0,-17,
};

/* ------------------------------------------------------------------ */
/*  A number for every position                                        */
/* ------------------------------------------------------------------ */
static uint64_t key_of(unsigned i)             /* splitmix64: no table to fill */
{
    uint64_t z = (i + 1) * 0x9E3779B97F4A7C15ULL;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ z >> 27) * 0x94D049BB133111EBULL;
    return z ^ z >> 31;
}
static uint64_t KEYS[12 * 128 + 32];
static uint64_t piece_key(ChessPiece p, int sq) { return KEYS[(piece_shift(p.type) + (p.color == CHESS_WHITE ? 0 : 6)) * 128 + sq]; }
#define KEY_TURN   KEYS[12 * 128]
#define KEY_CASTLE(ci, bits) KEYS[12 * 128 + 1 + (ci) * 4 + ((bits) >> 5)]     /* the two flags are bits 5 and 6 */
#define KEY_EP(f)  KEYS[12 * 128 + 9 + (f)]
static uint64_t state_key(const ChessGame *g)  /* everything but the pieces */
{
    uint64_t h = g->turn == CHESS_WHITE ? 0 : KEY_TURN;
    h ^= KEY_CASTLE(0, g->castling[0]) ^ KEY_CASTLE(1, g->castling[1]);
    if (g->ep_square != CHESS_EMPTY_SQ) {      /* only where a pawn is there to take */
        int from = g->ep_square + (g->turn == CHESS_WHITE ? 16 : -16), d;
        for (d = -1; d <= 1; d += 2) if (!((from + d) & 0x88) && g->board[from + d].type == CHESS_PAWN && g->board[from + d].color == g->turn) { h ^= KEY_EP(g->ep_square & 7); break; }
    }
    return h;
}
static void rehash(ChessGame *g)
{
    int i;
    if (!KEYS[0]) for (i = (int)(sizeof KEYS / sizeof KEYS[0]) - 1; i >= 0; i--) KEYS[i] = key_of((unsigned)i);
    g->hash = state_key(g);
    for (i = 0; i < 128; i++) if (!(i & 0x88) && g->board[i].type) g->hash ^= piece_key(g->board[i], i);
}

int chess_square_from_algebraic(const char *square)
{
    if (!square || square[0] < 'a' || square[0] > 'h' ||
        square[1] < '1' || square[1] > '8' || square[2] != '\0') {
        return CHESS_EMPTY_SQ;
    }
    int f = square[0] - 'a';
    int r = '8' - square[1];
    return r * 16 + f;
}

void chess_algebraic_from_square(int sq, char out[3])
{
    int f = file_of(sq);
    int r = rank_of(sq);
    out[0] = (char)('a' + f);
    out[1] = (char)('8' - r);
    out[2] = '\0';
}

static void update_kings_and_castling_for_clear(ChessGame *g)
{
    g->kings[0] = CHESS_EMPTY_SQ;
    g->kings[1] = CHESS_EMPTY_SQ;
    g->castling[0] = 0;
    g->castling[1] = 0;
}

void chess_clear(ChessGame *g)
{
    memset(g->board, 0, sizeof(g->board));
    update_kings_and_castling_for_clear(g);
    g->turn = CHESS_WHITE;
    g->ep_square = CHESS_EMPTY_SQ;
    g->half_moves = 0;
    g->move_number = 1;
    g->history_len = 0;
    rehash(g);
}

int chess_get(const ChessGame *g, const char *square, char *type, char *color)
{
    int sq = chess_square_from_algebraic(square);
    if (sq == CHESS_EMPTY_SQ || sq & 0x88) return 0;
    if (g->board[sq].type == 0) return 0;
    *type = g->board[sq].type;
    *color = g->board[sq].color;
    return 1;
}

int chess_put(ChessGame *g, char type, char color, const char *square)
{
    if (!strchr("pnbrqk", type)) return 0;
    if (color != CHESS_WHITE && color != CHESS_BLACK) return 0;
    int sq = chess_square_from_algebraic(square);
    if (sq == CHESS_EMPTY_SQ || sq & 0x88) return 0;

    if (type == CHESS_KING) {
        int ci = cidx(color);
        if (g->kings[ci] != CHESS_EMPTY_SQ && g->kings[ci] != sq) return 0;
    }

    g->board[sq].type = type;
    g->board[sq].color = color;
    if (type == CHESS_KING) {
        g->kings[cidx(color)] = sq;
    }
    rehash(g);
    return 1;
}

int chess_remove(ChessGame *g, const char *square)
{
    int sq = chess_square_from_algebraic(square);
    if (sq == CHESS_EMPTY_SQ || sq & 0x88) return 0;
    if (g->board[sq].type == 0) return 0;
    if (g->board[sq].type == CHESS_KING) {
        g->kings[cidx(g->board[sq].color)] = CHESS_EMPTY_SQ;
    }
    g->board[sq].type = 0;
    g->board[sq].color = 0;
    rehash(g);
    return 1;
}

void chess_generate_fen(const ChessGame *g, char *out, size_t outsize)
{
    char pos[80];
    size_t pos_len = 0;
    int empty = 0;

    for (int i = SQ_A8; i <= SQ_H1; i++) {
        if (g->board[i].type == 0) {
            empty++;
        } else {
            if (empty > 0) {
                pos[pos_len++] = (char)('0' + empty);
                empty = 0;
            }
            char c = g->board[i].type;
            pos[pos_len++] = (g->board[i].color == CHESS_WHITE) ?
                (char)(c - 32) : c;
        }

        if ((i + 1) & 0x88) {
            if (empty > 0) {
                pos[pos_len++] = (char)('0' + empty);
                empty = 0;
            }
            if (i != SQ_H1) {
                pos[pos_len++] = '/';
            }
            i += 8;
        }
    }
    pos[pos_len] = '\0';

    char cflags[5];
    int cf = 0;
    if (g->castling[cidx(CHESS_WHITE)] & CHESS_KSIDE_CASTLE) cflags[cf++] = 'K';
    if (g->castling[cidx(CHESS_WHITE)] & CHESS_QSIDE_CASTLE) cflags[cf++] = 'Q';
    if (g->castling[cidx(CHESS_BLACK)] & CHESS_KSIDE_CASTLE) cflags[cf++] = 'k';
    if (g->castling[cidx(CHESS_BLACK)] & CHESS_QSIDE_CASTLE) cflags[cf++] = 'q';
    if (cf == 0) cflags[cf++] = '-';
    cflags[cf] = '\0';

    char epstr[3];
    if (g->ep_square == CHESS_EMPTY_SQ) {
        epstr[0] = '-'; epstr[1] = '\0';
    } else {
        chess_algebraic_from_square(g->ep_square, epstr);
    }

    snprintf(out, outsize, "%s %c %s %s %d %d",
        pos, g->turn, cflags, epstr, g->half_moves, g->move_number);
}

static int is_valid_castling_field(const char *s)
{
    if (strcmp(s, "-") == 0) return 1;
    if (*s == '\0') return 0;
    static const char order[] = "KQkq";
    int pos = -1;
    for (const char *p = s; *p; p++) {
        const char *found = strchr(order, *p);
        if (!found) return 0;
        int idx = (int)(found - order);
        if (idx <= pos) return 0;
        pos = idx;
    }
    return 1;
}

static int is_valid_ep_field(const char *s)
{
    if (strcmp(s, "-") == 0) return 1;
    if (strlen(s) != 2) return 0;
    if (s[0] < 'a' || s[0] > 'h') return 0;
    if (s[1] != '3' && s[1] != '6') return 0;
    return 1;
}

static int is_valid_position_field(const char *s)
{
    char rows[8][16];
    int nrows = 0;
    const char *start = s;
    for (const char *p = s; ; p++) {
        if (*p == '/' || *p == '\0') {
            size_t len = (size_t)(p - start);
            if (nrows >= 8 || len >= sizeof(rows[0])) return 0;
            memcpy(rows[nrows], start, len);
            rows[nrows][len] = '\0';
            nrows++;
            start = p + 1;
            if (*p == '\0') break;
        }
    }
    if (nrows != 8) return 0;

    for (int r = 0; r < 8; r++) {
        int sum = 0;
        int prev_was_digit = 0;
        for (const char *p = rows[r]; *p; p++) {
            if (*p >= '0' && *p <= '9') {
                if (prev_was_digit) return 0;
                sum += *p - '0';
                prev_was_digit = 1;
            } else {
                if (!strchr("prnbqkPRNBQK", *p)) return 0;
                sum += 1;
                prev_was_digit = 0;
            }
        }
        if (sum != 8) return 0;
    }
    return 1;
}

/* Splits s in place on spaces/tabs (NUL-terminating each piece) and
 * fills tokens[] with pointers into s. Deliberately not strtok_r --
 * that's a POSIX extension whose declaration isn't visible under a
 * strict -std=c99 build without the right feature-test macros, which
 * silently produces an implicit int-returning declaration that
 * truncates every returned pointer to 32 bits and crashes. Plain
 * ASCII whitespace splitting needs nothing beyond ISO C. */
static int split_ws(char *s, char *tokens[], int max_tokens)
{
    int n = 0;
    while (*s) {
        while (*s == ' ' || *s == '\t') *s++ = '\0';
        if (!*s) break;
        if (n >= max_tokens) return n;
        tokens[n++] = s;
        while (*s && *s != ' ' && *s != '\t') s++;
    }
    return n;
}

static int fen_is_valid(const char *fen)
{
    char buf[256];
    if (strlen(fen) >= sizeof(buf)) return 0;
    strcpy(buf, fen);

    char *tokens[8];
    int ntok = split_ws(buf, tokens, 8);
    if (ntok != 6) return 0;

    char *endp;
    long fullmove = strtol(tokens[5], &endp, 10);
    if (*endp != '\0' || fullmove <= 0) return 0;

    long halfmove = strtol(tokens[4], &endp, 10);
    if (*endp != '\0' || halfmove < 0) return 0;

    if (!is_valid_ep_field(tokens[3])) return 0;
    if (!is_valid_castling_field(tokens[2])) return 0;
    if (strcmp(tokens[1], "w") != 0 && strcmp(tokens[1], "b") != 0) return 0;
    if (!is_valid_position_field(tokens[0])) return 0;

    {
        const char *p;
        int wk = 0, bk = 0;
        for (p = tokens[0]; *p; p++) { wk += *p == 'K'; bk += *p == 'k'; }
        if (wk != 1 || bk != 1) return 0;                     /* a damaged file */
        if (strcspn(tokens[0], "/") && (strpbrk(strrchr(tokens[0], '/'), "Pp") || strcspn(tokens[0], "Pp") < strcspn(tokens[0], "/"))) return 0;    /* pawns on the last ranks */
    }

    if ((tokens[3][0] != '-' && tokens[3][1] == '3' && tokens[1][0] == 'w') ||
        (tokens[3][0] != '-' && tokens[3][1] == '6' && tokens[1][0] == 'b')) {
        return 0;
    }

    return 1;
}

int chess_load_fen(ChessGame *g, const char *fen)
{
    if (!fen_is_valid(fen)) return 0;

    char buf[256];
    strcpy(buf, fen);
    char *tokens[8];
    split_ws(buf, tokens, 8);
    char *position = tokens[0];
    char *turn_tok = tokens[1];
    char *castling_tok = tokens[2];
    char *ep_tok = tokens[3];
    char *half_tok = tokens[4];
    char *full_tok = tokens[5];

    chess_clear(g);

    int square = 0;
    for (const char *p = position; *p; p++) {
        if (*p == '/') {
            square += 8;
        } else if (*p >= '0' && *p <= '9') {
            square += (*p - '0');
        } else {
            char color = (*p < 'a') ? CHESS_WHITE : CHESS_BLACK;
            char type = (char)(color == CHESS_WHITE ? *p + 32 : *p);
            char algebraic[3];
            chess_algebraic_from_square(square, algebraic);
            chess_put(g, type, color, algebraic);
            square++;
        }
    }

    g->turn = turn_tok[0];

    if (strchr(castling_tok, 'K')) g->castling[cidx(CHESS_WHITE)] |= CHESS_KSIDE_CASTLE;
    if (strchr(castling_tok, 'Q')) g->castling[cidx(CHESS_WHITE)] |= CHESS_QSIDE_CASTLE;
    if (strchr(castling_tok, 'k')) g->castling[cidx(CHESS_BLACK)] |= CHESS_KSIDE_CASTLE;
    if (strchr(castling_tok, 'q')) g->castling[cidx(CHESS_BLACK)] |= CHESS_QSIDE_CASTLE;

    /* a castling right without its king and rook at home would move thin air */
    for (int ci = 0; ci < 2; ci++) {
        char col = ci ? CHESS_BLACK : CHESS_WHITE;
        for (int i = 0; i < 2; i++) {
            ChessPiece rook = g->board[ROOKS[ci][i].square];
            if (rook.type != CHESS_ROOK || rook.color != col || g->kings[ci] != (ci ? 4 : 116)) g->castling[ci] &= ~(int)ROOKS[ci][i].flag;
        }
    }

    g->ep_square = (strcmp(ep_tok, "-") == 0) ?
        CHESS_EMPTY_SQ : chess_square_from_algebraic(ep_tok);
    g->half_moves = (int)strtol(half_tok, NULL, 10);
    g->move_number = (int)strtol(full_tok, NULL, 10);
    if (g->ep_square != CHESS_EMPTY_SQ) {      /* nor one en passant without the pawn that just went by */
        ChessPiece p = g->board[g->ep_square + (g->turn == CHESS_WHITE ? 16 : -16)];
        if (g->board[g->ep_square].type || p.type != CHESS_PAWN || p.color == g->turn) g->ep_square = CHESS_EMPTY_SQ;
    }
    rehash(g);

    return 1;
}

void chess_init(ChessGame *g)
{
    chess_load_fen(g, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
}

static void add_move(ChessGame *g, ChessMove *out, int *n, int max_out,
                      int from, int to, unsigned int flags)
{
    char piece = g->board[from].type;
    char captured = 0;
    if (g->board[to].type != 0) {
        captured = g->board[to].type;
    } else if (flags & CHESS_EP_CAPTURE) {
        captured = CHESS_PAWN;
    }

    if (piece == CHESS_PAWN && (rank_of(to) == RANK_8 || rank_of(to) == RANK_1)) {
        static const char promos[4] = { CHESS_QUEEN, CHESS_ROOK, CHESS_BISHOP, CHESS_KNIGHT };
        for (int i = 0; i < 4; i++) {
            if (*n >= max_out) return;
            ChessMove *m = &out[(*n)++];
            m->color = g->turn;
            m->from = from;
            m->to = to;
            m->flags = flags | CHESS_PROMOTION;
            m->piece = piece;
            m->captured = captured;
            m->promotion = promos[i];
        }
    } else {
        if (*n >= max_out) return;
        ChessMove *m = &out[(*n)++];
        m->color = g->turn;
        m->from = from;
        m->to = to;
        m->flags = flags;
        m->piece = piece;
        m->captured = captured;
        m->promotion = 0;
    }
}

static int attacked(const ChessGame *g, char color, int square)
{
    for (int i = SQ_A8; i <= SQ_H1; i++) {
        if (i & 0x88) { i += 7; continue; }
        if (g->board[i].type == 0 || g->board[i].color != color) continue;

        char type = g->board[i].type;
        int difference = i - square;
        int index = difference + 119;

        if (ATTACKS[index] & (1 << piece_shift(type))) {
            if (type == CHESS_PAWN) {
                if (difference > 0) {
                    if (color == CHESS_WHITE) return 1;
                } else {
                    if (color == CHESS_BLACK) return 1;
                }
                continue;
            }

            if (type == CHESS_KNIGHT || type == CHESS_KING) return 1;

            int offset = RAYS[index];
            int j = i + offset;
            int blocked = 0;
            while (j != square) {
                if (g->board[j].type != 0) { blocked = 1; break; }
                j += offset;
            }
            if (!blocked) return 1;
        }
    }
    return 0;
}

static int king_attacked(const ChessGame *g, char color)
{
    return attacked(g, swap_color(color), g->kings[cidx(color)]);
}

int chess_attacked(const ChessGame *g, char by, int square) { return attacked(g, by, square); }
int chess_king_attacked(const ChessGame *g, char color) { return king_attacked(g, color); }

int chess_in_check(ChessGame *g)
{
    return king_attacked(g, g->turn);
}

static void push_history(ChessGame *g, const ChessMove *move)
{
    if (g->history_len >= CHESS_MAX_HISTORY) return; /* real games never get here */
    ChessHistoryEntry *h = &g->history[g->history_len++];
    h->move = *move;
    h->kings[0] = g->kings[0];
    h->kings[1] = g->kings[1];
    h->turn = g->turn;
    h->castling[0] = g->castling[0];
    h->castling[1] = g->castling[1];
    h->ep_square = g->ep_square;
    h->half_moves = g->half_moves;
    h->move_number = g->move_number;
    h->hash = g->hash;
}

void chess_make_move(ChessGame *g, const ChessMove *move)
{
    char us = g->turn;
    char them = swap_color(us);
    push_history(g, move);
    g->hash ^= state_key(g) ^ piece_key(g->board[move->from], move->from);
    if (move->flags & CHESS_EP_CAPTURE) { int s = move->to + (us == CHESS_BLACK ? -16 : 16); g->hash ^= piece_key(g->board[s], s); }
    else if (g->board[move->to].type) g->hash ^= piece_key(g->board[move->to], move->to);

    g->board[move->to] = g->board[move->from];
    g->board[move->from].type = 0;
    g->board[move->from].color = 0;

    if (move->flags & CHESS_EP_CAPTURE) {
        if (g->turn == CHESS_BLACK) {
            g->board[move->to - 16].type = 0; g->board[move->to - 16].color = 0;
        } else {
            g->board[move->to + 16].type = 0; g->board[move->to + 16].color = 0;
        }
    }

    if (move->flags & CHESS_PROMOTION) {
        g->board[move->to].type = move->promotion;
        g->board[move->to].color = us;
    }

    if (g->board[move->to].type == CHESS_KING) {
        g->kings[cidx(g->board[move->to].color)] = move->to;

        if (move->flags & CHESS_KSIDE_CASTLE) {
            int cto = move->to - 1;
            int cfrom = move->to + 1;
            g->hash ^= piece_key(g->board[cfrom], cfrom) ^ piece_key(g->board[cfrom], cto);
            g->board[cto] = g->board[cfrom];
            g->board[cfrom].type = 0;
            g->board[cfrom].color = 0;
        } else if (move->flags & CHESS_QSIDE_CASTLE) {
            int cto = move->to + 1;
            int cfrom = move->to - 2;
            g->hash ^= piece_key(g->board[cfrom], cfrom) ^ piece_key(g->board[cfrom], cto);
            g->board[cto] = g->board[cfrom];
            g->board[cfrom].type = 0;
            g->board[cfrom].color = 0;
        }

        g->castling[cidx(us)] = 0;
    }

    if (g->castling[cidx(us)]) {
        for (int i = 0; i < 2; i++) {
            if (move->from == ROOKS[cidx(us)][i].square &&
                (g->castling[cidx(us)] & ROOKS[cidx(us)][i].flag)) {
                g->castling[cidx(us)] ^= ROOKS[cidx(us)][i].flag;
                break;
            }
        }
    }

    if (g->castling[cidx(them)]) {
        for (int i = 0; i < 2; i++) {
            if (move->to == ROOKS[cidx(them)][i].square &&
                (g->castling[cidx(them)] & ROOKS[cidx(them)][i].flag)) {
                g->castling[cidx(them)] ^= ROOKS[cidx(them)][i].flag;
                break;
            }
        }
    }

    if (move->flags & CHESS_BIG_PAWN) {
        if (g->turn == CHESS_BLACK) {
            g->ep_square = move->to - 16;
        } else {
            g->ep_square = move->to + 16;
        }
    } else {
        g->ep_square = CHESS_EMPTY_SQ;
    }

    if (move->piece == CHESS_PAWN) {
        g->half_moves = 0;
    } else if (move->flags & (CHESS_CAPTURE | CHESS_EP_CAPTURE)) {
        g->half_moves = 0;
    } else {
        g->half_moves++;
    }

    if (g->turn == CHESS_BLACK) {
        g->move_number++;
    }
    g->turn = swap_color(g->turn);
    g->hash ^= state_key(g) ^ piece_key(g->board[move->to], move->to);
}

int chess_undo_move(ChessGame *g, ChessMove *out)
{
    if (g->history_len == 0) return 0;
    ChessHistoryEntry *old = &g->history[--g->history_len];
    ChessMove move = old->move;

    g->kings[0] = old->kings[0];
    g->kings[1] = old->kings[1];
    g->turn = old->turn;
    g->castling[0] = old->castling[0];
    g->castling[1] = old->castling[1];
    g->ep_square = old->ep_square;
    g->half_moves = old->half_moves;
    g->move_number = old->move_number;
    g->hash = old->hash;

    char us = g->turn;
    char them = swap_color(g->turn);

    g->board[move.from] = g->board[move.to];
    g->board[move.from].type = move.piece; /* undo promotion */
    g->board[move.to].type = 0;
    g->board[move.to].color = 0;

    if (move.flags & CHESS_CAPTURE) {
        g->board[move.to].type = move.captured;
        g->board[move.to].color = them;
    } else if (move.flags & CHESS_EP_CAPTURE) {
        int index = (us == CHESS_BLACK) ? move.to - 16 : move.to + 16;
        g->board[index].type = CHESS_PAWN;
        g->board[index].color = them;
    }

    if (move.flags & (CHESS_KSIDE_CASTLE | CHESS_QSIDE_CASTLE)) {
        int cto, cfrom;
        if (move.flags & CHESS_KSIDE_CASTLE) {
            cto = move.to + 1;
            cfrom = move.to - 1;
        } else {
            cto = move.to - 2;
            cfrom = move.to + 1;
        }
        g->board[cto] = g->board[cfrom];
        g->board[cfrom].type = 0;
        g->board[cfrom].color = 0;
    }

    if (out) *out = move;
    return 1;
}

int chess_generate_moves(ChessGame *g, ChessMove *out, int max_out,
                          const char *square, int legal)
{
    ChessMove pseudo[CHESS_MAX_MOVES];
    int n = 0;

    char us = g->turn;
    char them = swap_color(us);
    int second_rank[2];
    second_rank[cidx(CHESS_WHITE)] = RANK_2;
    second_rank[cidx(CHESS_BLACK)] = RANK_7;

    int first_sq = SQ_A8;
    int last_sq = SQ_H1;
    int single_square = 0;

    if (square) {
        int sq = chess_square_from_algebraic(square);
        if (sq == CHESS_EMPTY_SQ || (sq & 0x88)) return 0;
        first_sq = last_sq = sq;
        single_square = 1;
    }

    for (int i = first_sq; i <= last_sq; i++) {
        if (i & 0x88) { i += 7; continue; }

        ChessPiece piece = g->board[i];
        if (piece.type == 0 || piece.color != us) continue;

        if (piece.type == CHESS_PAWN) {
            int sq1 = i + PAWN_OFFSETS[cidx(us)][0];
            if (g->board[sq1].type == 0) {
                add_move(g, pseudo, &n, CHESS_MAX_MOVES, i, sq1, CHESS_NORMAL);

                int sq2 = i + PAWN_OFFSETS[cidx(us)][1];
                if (second_rank[cidx(us)] == rank_of(i) && g->board[sq2].type == 0) {
                    add_move(g, pseudo, &n, CHESS_MAX_MOVES, i, sq2, CHESS_BIG_PAWN);
                }
            }

            for (int j = 2; j < 4; j++) {
                int sq = i + PAWN_OFFSETS[cidx(us)][j];
                if (sq & 0x88) continue;

                if (g->board[sq].type != 0 && g->board[sq].color == them) {
                    add_move(g, pseudo, &n, CHESS_MAX_MOVES, i, sq, CHESS_CAPTURE);
                } else if (sq == g->ep_square) {
                    add_move(g, pseudo, &n, CHESS_MAX_MOVES, i, g->ep_square, CHESS_EP_CAPTURE);
                }
            }
        } else {
            const int *offs;
            int count;
            piece_offsets(piece.type, &offs, &count);
            for (int j = 0; j < count; j++) {
                int offset = offs[j];
                int sq = i;
                while (1) {
                    sq += offset;
                    if (sq & 0x88) break;

                    if (g->board[sq].type == 0) {
                        add_move(g, pseudo, &n, CHESS_MAX_MOVES, i, sq, CHESS_NORMAL);
                    } else {
                        if (g->board[sq].color == us) break;
                        add_move(g, pseudo, &n, CHESS_MAX_MOVES, i, sq, CHESS_CAPTURE);
                        break;
                    }

                    if (piece.type == CHESS_KNIGHT || piece.type == CHESS_KING) break;
                }
            }
        }
    }

    if (!single_square || last_sq == g->kings[cidx(us)]) {
        if (g->castling[cidx(us)] & CHESS_KSIDE_CASTLE) {
            int cfrom = g->kings[cidx(us)];
            int cto = cfrom + 2;
            if (g->board[cfrom + 1].type == 0 && g->board[cto].type == 0 &&
                !attacked(g, them, g->kings[cidx(us)]) &&
                !attacked(g, them, cfrom + 1) &&
                !attacked(g, them, cto)) {
                add_move(g, pseudo, &n, CHESS_MAX_MOVES, g->kings[cidx(us)], cto, CHESS_KSIDE_CASTLE);
            }
        }
        if (g->castling[cidx(us)] & CHESS_QSIDE_CASTLE) {
            int cfrom = g->kings[cidx(us)];
            int cto = cfrom - 2;
            if (g->board[cfrom - 1].type == 0 && g->board[cfrom - 2].type == 0 &&
                g->board[cfrom - 3].type == 0 &&
                !attacked(g, them, g->kings[cidx(us)]) &&
                !attacked(g, them, cfrom - 1) &&
                !attacked(g, them, cto)) {
                add_move(g, pseudo, &n, CHESS_MAX_MOVES, g->kings[cidx(us)], cto, CHESS_QSIDE_CASTLE);
            }
        }
    }

    if (!legal) {
        int m = n < max_out ? n : max_out;
        memcpy(out, pseudo, (size_t)m * sizeof(ChessMove));
        return m;
    }

    int out_n = 0;
    for (int i = 0; i < n; i++) {
        chess_make_move(g, &pseudo[i]);
        if (!king_attacked(g, us)) {
            if (out_n < max_out) out[out_n] = pseudo[i];
            out_n++;
        }
        chess_undo_move(g, NULL);
    }

    return out_n < max_out ? out_n : max_out;
}

int chess_in_checkmate(ChessGame *g)
{
    if (!chess_in_check(g)) return 0;
    ChessMove moves[CHESS_MAX_MOVES];
    return chess_generate_moves(g, moves, CHESS_MAX_MOVES, NULL, 1) == 0;
}

int chess_in_stalemate(ChessGame *g)
{
    if (chess_in_check(g)) return 0;
    ChessMove moves[CHESS_MAX_MOVES];
    return chess_generate_moves(g, moves, CHESS_MAX_MOVES, NULL, 1) == 0;
}

long chess_perft(ChessGame *g, int depth)
{
    ChessMove moves[CHESS_MAX_MOVES];
    int n = chess_generate_moves(g, moves, CHESS_MAX_MOVES, NULL, 0);
    long nodes = 0;
    char color = g->turn;

    for (int i = 0; i < n; i++) {
        chess_make_move(g, &moves[i]);
        if (!king_attacked(g, color)) {
            if (depth - 1 > 0) {
                nodes += chess_perft(g, depth - 1);
            } else {
                nodes++;
            }
        }
        chess_undo_move(g, NULL);
    }

    return nodes;
}

int chess_piece_value(char type)
{
    switch (type) {
        case CHESS_PAWN:   return 100;
        case CHESS_KNIGHT: return 300;
        case CHESS_BISHOP: return 325;
        case CHESS_ROOK:   return 500;
        case CHESS_QUEEN:  return 900;
        default:           return 0; /* king -- never captured */
    }
}
