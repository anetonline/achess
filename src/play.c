/* ANetCHESS -- a game on the board: against the computer, or two players at
 * one keyboard.  See play.h. */
#include "play.h"
#include "board.h"
#include "brain.h"
#include "caps.h"
#include "daily.h"
#include "hot.h"
#include "match.h"
#include "mates.h"
#include "points.h"
#include "prefs.h"
#include "rules.h"
#include "scorehub.h"
#include "snd.h"
#include "stage.h"
#include "ui.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static ChessGame g;
static GameInfo s_info;
static char s_player[64];
static int s_flip, s_pick = -1, s_cur = -1, s_from = -1, s_to = -1, s_hint_a = -1, s_hint_b = -1;      /* 0-63 */
static char s_typed[12], s_san[CHESS_MAX_HISTORY][9], s_note[120];
static uint8_t s_note_color;
static Match s_match;                                       /* the match on the board; s_side: 0 White, 1 Black */
static int s_side, s_there;                                 /* s_there: the other one is looking at it too */
static int (*s_tick)(void);                                 /* what to look out for while the player thinks */
static DailyRow s_day, s_day_was;                                      /* Today's Challenge, as it stands */
static int s_queued, s_scroll;                              /* a key pressed while the computer thought; moves scrolled back */

void play_start(const char *player) { snprintf(s_player, sizeof s_player, "%s", player); }
long play_worth(int level, int draw) { return points_value_computer(level, draw ? OUTCOME_DRAW : OUTCOME_WIN); }
static int s_taken;                                         /* this player has gone on with it in a newer session */
static void keep(void) { if (save_put(s_player, &g, &s_info) < 0) s_taken = 1; }
static int day_keep(const DailyRow *r) { int k = daily_put(&s_day_was, r); if (k < 0) s_taken = 1; return k; }
static void elsewhere(void)
{
    if (!term_online()) return;
    ui_page(" ON ANOTHER NODE ");
    scr_center(9, "You came in again, and this game went with you.", ATTR(YELLOW, BLACK));
    scr_center(11, "Nothing is lost: go on with it there, or from the main menu here.", ATTR(GRAY, BLACK));
    ui_footer("Any key or a click goes back"); hot_area(1, 1, 80, 24, KEY_ESC); scr_flush();
    ui_key(IDLE_MS);
}
static int my_turn(void) { return s_info.mode == MODE_TWO || g.turn == s_info.me; }
static void note(uint8_t color, const char *t) { snprintf(s_note, sizeof s_note, "%s", t); s_note_color = color; }

/* ------------------------------------------------------------------ */
/*  What's beside the board                                            */
/* ------------------------------------------------------------------ */
static const char *name_of(char color)
{
    static char b[40];
    if (s_info.mode == MODE_MATCH) return s_match.name[color == CHESS_BLACK];
    if (s_info.mode == MODE_TWO) return color == CHESS_WHITE ? "White" : "Black";
    if (color == s_info.me) return s_player;
    snprintf(b, sizeof b, "Computer (%s)", LEVEL_NAME[s_info.level]);
    return b;
}
static int worth(char color)
{
    int i, n = 0;
    for (i = 0; i < 64; i++) { ChessPiece p = g.board[SQ88(i)]; if (p.type && p.color == color) n += chess_piece_value(p.type) / 100; }
    return n;
}
/* a player's line, and under it the men they have taken */
static void side_player(int y, char color, int below)
{
    static const char T[] = "qrbnp";
    int x = board_side_x(), w = board_side_w(), i, k, n = 0, up = worth(color) - worth(color == CHESS_WHITE ? CHESS_BLACK : CHESS_WHITE), lit = g.turn == color && !game_over(&g);
    uint8_t a = lit ? ATTR(WHITE, BLUE) : ATTR(GRAY, BLACK);
    char b[40];
    scr_fill(x, y, w, 1, ' ', a);
    scr_putc(x, y, 0xDB, ATTR(color == CHESS_WHITE ? WHITE : DGRAY, lit ? BLUE : BLACK));
    snprintf(b, sizeof b, "%.*s", w - 2, name_of(color)); scr_put(x + 2, y, b, a);
    if (s_info.mode == MODE_MATCH && color != s_info.me && s_there) scr_put(x + w - 5, y, " here", lit ? ATTR(LGREEN, BLUE) : ATTR(LGREEN, BLACK));
    y += below ? 1 : -1;
    scr_fill(x, y, w, 1, ' ', ATTR(GRAY, BLACK));
    for (k = 0; k < 5; k++) for (i = 0; i < g.history_len; i++) if (g.history[i].move.color == color && g.history[i].move.captured == T[k] && n < w - 7) scr_putc(x + 2 + n++, y, (unsigned char)toupper(T[k]), ATTR(color == CHESS_WHITE ? BROWN : GRAY, BLACK));
    if (up > 0) scr_printf(x + 2 + n + (n > 0), y, ATTR(LGREEN, BLACK), "+%d", up);
}
static const char *date_words(long day)
{
    static const char *const M[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
    static char b[32];
    snprintf(b, sizeof b, "%s %ld", M[(day / 100 % 100 + 11) % 12], day % 100);
    return b;
}
static void side_daily(void)
{
    int x = board_side_x(), w = board_side_w(), i, mates = s_day.step == 2 ? 2 : 1;
    char b[80];
    scr_fill(x, 1, w, 20, ' ', ATTR(GRAY, BLACK)); scr_fill(x, 21, w, 3, ' ', ATTR(GRAY, BLACK));
    scr_put(x, 1, "TODAY'S CHALLENGE", ATTR(YELLOW, BLACK)); scr_put(x, 2, date_words(s_day.day), ATTR(GRAY, BLACK));
    for (i = 0; i < w; i++) { scr_putc(x + i, 3, 0xC4, ATTR(BROWN, BLACK)); scr_putc(x + i, 17, 0xC4, ATTR(BROWN, BLACK)); scr_putc(x + i, 21, 0xC4, ATTR(BROWN, BLACK)); }
    if (s_day.step < PUZZLES) {
        snprintf(b, sizeof b, "Puzzle %d of %d", s_day.step + 1, PUZZLES); scr_put(x, 5, b, ATTR(LCYAN, BLACK));
        scr_putc(x, 7, 0xDB, ATTR(s_info.me == CHESS_WHITE ? WHITE : DGRAY, BLACK));
        snprintf(b, sizeof b, "%s to move", s_info.me == CHESS_WHITE ? "White" : "Black"); scr_put(x + 2, 7, b, ATTR(WHITE, BLACK));
        scr_put(x, 9, mates == 1 ? "Checkmate in one!" : "Checkmate in two!", ATTR(WHITE, BLACK));
        scr_put(x, 11, "Tries left", ATTR(GRAY, BLACK));
        for (i = 0; i < 3; i++) scr_putc(x + 11 + i * 2, 11, 0xFE, ATTR(i < 3 - s_day.tries ? LGREEN : DGRAY, BLACK));
        for (i = 0; i < g.history_len && i < 3; i++) scr_put(x + i % 3 * 7, 14, s_san[i], ATTR(YELLOW, BLACK));
    }
    ui_wrap(x, 18, w, 2, s_note, s_note_color);
    if (s_typed[0]) scr_printf(x, 20, ATTR(WHITE, BLACK), "Move: %s_", s_typed);
    scr_printf(x, 23, ATTR(LGREEN, BLACK), "Score %ld", s_day.score);
}
static void side(void)
{
    int x = board_side_x(), w = board_side_w(), i, y, moves = (g.history_len + 1) / 2, first, col = w > 24 ? 13 : 8, black = g.history_len && g.history[0].move.color == CHESS_BLACK;
    char top = s_flip ? CHESS_WHITE : CHESS_BLACK, bottom = s_flip ? CHESS_BLACK : CHESS_WHITE;
    if (black) moves = g.history_len / 2 + 1;               /* a position where Black moved first */
    side_player(1, top, 1); side_player(23, bottom, 0);
    for (i = 0; i < w; i++) { scr_putc(x + i, 3, 0xC4, ATTR(BROWN, BLACK)); scr_putc(x + i, 17, 0xC4, ATTR(BROWN, BLACK)); scr_putc(x + i, 21, 0xC4, ATTR(BROWN, BLACK)); }
    ui_wrap(x, 4, w, 2, s_info.start[0] ? "" : opening_name(&g), ATTR(LCYAN, BLACK));
    scr_fill(x, 6, w, 11, ' ', ATTR(GRAY, BLACK));
    if (s_scroll > moves - 11) s_scroll = moves > 11 ? moves - 11 : 0;
    if (s_scroll < 0) s_scroll = 0;
    first = moves - 11 - s_scroll; if (first < 0) first = 0;
    for (y = 0; y < 11 && first + y < moves; y++) {
        int h = (first + y) * 2 - black, k;
        scr_printf(x, 6 + y, ATTR(DGRAY, BLACK), "%3d", first + y + 1);
        for (k = 0; k < 2; k++) if (h + k >= 0 && h + k < g.history_len) scr_put(x + 4 + k * col, 6 + y, s_san[h + k], h + k == g.history_len - 1 ? ATTR(YELLOW, BLACK) : ATTR(GRAY, BLACK));
    }
    ui_wrap(x, 18, w, 2, s_note, s_note_color);
    scr_fill(x, 20, w, 1, ' ', ATTR(GRAY, BLACK));
    if (s_typed[0]) scr_printf(x, 20, ATTR(WHITE, BLACK), "Move: %s_", s_typed);
    else if (s_cur >= 0) {                                  /* what the cursor is on */
        ChessPiece p = g.board[SQ88(s_cur)];
        char at[3];
        chess_algebraic_from_square(SQ88(s_cur), at);
        scr_printf(x, 20, ATTR(BROWN, BLACK), p.type ? "%s %s %s" : "%s", at, p.color == CHESS_WHITE ? "white" : "black", p.type == 'p' ? "pawn" : p.type == 'n' ? "knight" : p.type == 'b' ? "bishop" : p.type == 'r' ? "rook" : p.type == 'q' ? "queen" : "king");
    }
}
static void draw(void)
{
    unsigned char m[64];
    int i;
    memset(m, 0, sizeof m);
    if (s_from >= 0) { m[s_from] |= MK_LAST; m[s_to] |= MK_LAST; }
    for (i = 0; i < 2; i++) { char c = i ? CHESS_BLACK : CHESS_WHITE; if (chess_king_attacked(&g, c)) m[SQ64(g.kings[i])] |= MK_CHECK; }
    if (s_pick >= 0) {
        ChessMove l[CHESS_MAX_MOVES];
        char at[3];
        int n;
        chess_algebraic_from_square(SQ88(s_pick), at);
        n = chess_generate_moves(&g, l, CHESS_MAX_MOVES, at, 1);
        m[s_pick] |= MK_PICK;
        for (i = 0; i < n; i++) m[SQ64(l[i].to)] |= l[i].captured ? MK_TAKE : MK_DOT;
    }
    if (s_hint_a >= 0) { m[s_hint_a] |= MK_HINT; m[s_hint_b] |= MK_HINT; }
    if (s_cur >= 0) m[s_cur] |= MK_CURSOR;
    board_set(&g, m);
    if (s_info.mode == MODE_DAILY) side_daily(); else side();
    scr_flush();
}
static void footer(void)
{
    int help = s_info.practice || s_info.mode == MODE_TWO;
    if (s_info.mode == MODE_MATCH && s_pick < 0) { ui_footer(my_turn() ? "Click, arrows, or type e2e4   ~Say   ~View   ~Menu   ~Leave" : "~Say something   ~View other side   ~Menu   ~Leave"); return; }
    ui_footer(s_info.mode == MODE_DAILY && s_pick < 0 ? "Click, arrows, or type e2e4   ~View other side   ~Leave"
              : s_pick >= 0 ? "Click or arrows and ~Enter to place it   ~Esc puts it back"
              : help && s_info.mode == MODE_COMPUTER ? "~? hint   ~Take back   ~View other side   ~Menu   ~Leave"
              : help ? "Click, or type e2e4   ~Take back   ~View other side   ~Menu   ~Leave" : "Click, arrows, or type e2e4   ~View other side   ~Menu   ~Leave");
}
static void open_board(void) { ui_forget(); board_open(s_flip); g_ui_raw_click = 1; footer(); draw(); }

/* ------------------------------------------------------------------ */
/*  Moves                                                              */
/* ------------------------------------------------------------------ */
static void names_again(void)                               /* the move list, after a load or a take-back */
{
    int i, n = g.history_len;
    ChessMove *l = malloc(sizeof *l * (size_t)(n + 1));
    if (!l) return;
    for (i = 0; i < n; i++) l[i] = g.history[i].move;
    while (chess_undo_move(&g, NULL)) ;
    for (i = 0; i < n; i++) { move_san(&g, &l[i], s_san[i], sizeof s_san[i]); chess_make_move(&g, &l[i]); }
    free(l);
}
static void last_marks(void)
{
    s_from = s_to = s_hint_a = s_hint_b = s_pick = -1; s_scroll = 0;
    if (g.history_len) { s_from = SQ64(g.history[g.history_len - 1].move.from); s_to = SQ64(g.history[g.history_len - 1].move.to); }
}
static void make(const ChessMove *m)
{
    int castle = m->flags & (CHESS_KSIDE_CASTLE | CHESS_QSIDE_CASTLE), row = m->from & 0x70;
    ChessMove v = *m;
    s_pick = s_hint_a = s_hint_b = -1; s_typed[0] = 0;
    draw();
    move_san(&g, &v, s_san[g.history_len], sizeof s_san[0]);
    board_slide(SQ64(v.from), SQ64(v.to));
    if (castle) board_slide(SQ64(row | (castle & CHESS_KSIDE_CASTLE ? 7 : 0)), SQ64(row | (castle & CHESS_KSIDE_CASTLE ? 5 : 3)));
    chess_make_move(&g, &v);
    last_marks();
    if (s_info.mode == MODE_COMPUTER || s_info.mode == MODE_TWO) keep();
    snd_sfx(chess_king_attacked(&g, g.turn) ? SFX_CHECK : v.promotion ? SFX_CROWN : castle ? SFX_CASTLE : v.captured ? SFX_TAKE : SFX_MOVE);
}
/* asks in the side panel; 0: no */
static int ask(const char *q, const char *keys)
{
    int x = board_side_x(), i, k;
    g_ui_hover = NULL; g_ui_tick = NULL; s_cur = -1;
    snd_sfx(SFX_PICK);
    note(ATTR(WHITE, BLACK), q); s_typed[0] = 0; draw();
    for (i = 0; keys[i]; i++) { char b[8]; snprintf(b, sizeof b, " %c ", keys[i]); hot(x + 1 + i * 5, 20, b, (unsigned char)keys[i], ATTR(YELLOW, BLUE)); }
    ui_footer("Press a key or click   ~Esc never mind"); scr_flush();
    for (;;) {
        k = ui_key(IDLE_MS);
        if (k == KEY_CLICK) continue;
        if (k == KEY_ENTER) k = (unsigned char)keys[0];
        if (k == KEY_NONE || k == KEY_ESC || strchr(keys, k)) break;
    }
    hot_clear(); note(ATTR(GRAY, BLACK), ""); footer();
    return k == KEY_NONE || k == KEY_ESC ? 0 : k;
}
static int promote(ChessMove *m)                            /* which man it becomes */
{
    ChessMove l[CHESS_MAX_MOVES];
    int k = ask("Pick what the pawn turns into.", "QRBN"), n, i;
    if (!k) return 0;
    n = chess_generate_moves(&g, l, CHESS_MAX_MOVES, NULL, 1);
    for (i = 0; i < n; i++) if (l[i].from == m->from && l[i].to == m->to && l[i].promotion == tolower(k)) { *m = l[i]; return 1; }
    return 0;
}
/* a square was clicked or chosen: 1 = *m is a move */
static int touch(int sq, ChessMove *m)
{
    ChessMove l[CHESS_MAX_MOVES];
    ChessPiece p = g.board[SQ88(sq)];
    char at[3];
    int n, i;
    if (s_pick >= 0 && s_pick != sq) {
        chess_algebraic_from_square(SQ88(s_pick), at);
        n = chess_generate_moves(&g, l, CHESS_MAX_MOVES, at, 1);
        for (i = 0; i < n; i++) if (l[i].to == SQ88(sq)) { *m = l[i]; return m->promotion ? promote(m) : 1; }
    }
    if (s_pick == sq) { s_pick = -1; snd_sfx(SFX_PICK); return 0; }
    if (p.type && p.color == g.turn) {
        chess_algebraic_from_square(SQ88(sq), at);
        if (chess_generate_moves(&g, l, CHESS_MAX_MOVES, at, 1)) { s_pick = sq; note(ATTR(GRAY, BLACK), ""); snd_sfx(SFX_PICK); return 0; }
        s_pick = -1; note(ATTR(LRED, BLACK), chess_king_attacked(&g, g.turn) ? "That won't stop the check." : "That man has no move right now.");
    } else if (s_pick >= 0) { s_pick = -1; note(ATTR(LRED, BLACK), chess_king_attacked(&g, g.turn) ? "That won't stop the check." : "It can't go there."); }
    else note(ATTR(GRAY, BLACK), p.type ? "That man isn't yours." : "Pick one of your men first.");
    snd_sfx(SFX_BAD);
    return 0;
}
static int typed(ChessMove *m, int entered)
{
    int r = move_read(&g, s_typed, m);
    if (!entered && !(strlen(s_typed) == 4 && isdigit((unsigned char)s_typed[1]) && isdigit((unsigned char)s_typed[3]))) return 0;
    if (r == 1) return 1;
    if (r == -1) return promote(m);
    s_typed[0] = 0; snd_sfx(SFX_BAD);
    note(ATTR(LRED, BLACK), r == -2 ? "Which one? Say it like Rad1." : "That isn't a legal move here.");
    return 0;
}
static void hovered(void)
{
    int at = board_at(g_mouse_x, g_mouse_y);
    if (at == s_cur || (at < 0 && s_cur < 0)) return;
    s_cur = at; draw();
}

/* ------------------------------------------------------------------ */
/*  The other player                                                   */
/* ------------------------------------------------------------------ */
static int s_think_hint;
static int thinking(void)
{
    static uint64_t last;
    static int dots;
    int k = ui_poll();
    if (!term_online()) return 1;
    if (k == ' ' && !s_think_hint) return 1;
    if (k != KEY_NONE && k != KEY_CLICK) s_queued = k >= 'a' && k <= 'z' ? k - 32 : k;
    if (term_now() - last > 400) {
        last = term_now(); dots = (dots + 1) % 4;
        scr_printf(board_side_x(), 20, ATTR(LCYAN, BLACK), "Thinking%.*s   ", dots, "..."); scr_flush();
    }
    return 0;
}
static void computer(void)
{
    static const int MS[BRAIN_LEVELS] = { 500, 700, 1500, 3000, 6000, 12000 };
    uint64_t start = term_now();
    BrainNote n;
    ChessMove m;
    s_think_hint = 0;
    draw();
    if (!brain_move(&g, s_info.level, (unsigned)time(NULL) * 2654435761u ^ (unsigned)start, MS[s_info.level], thinking, &m, &n) || !term_online()) return;
    while (term_online() && term_now() - start < 700) { int k = ui_poll(); if (k != KEY_NONE && k != KEY_CLICK) s_queued = k; term_sleep(30); }
    make(&m);
    if (chess_king_attacked(&g, g.turn)) note(ATTR(LRED, BLACK), "Check!");
    else note(ATTR(GRAY, BLACK), g.history_len < 4 && !g_mouse_x ? "Your move. You can type it too: e2e4" : "Your move.");
}
static void hint(void)
{
    BrainNote n;
    ChessMove m;
    char b[60], san[12];
    s_think_hint = 1; note(ATTR(LCYAN, BLACK), "Let me look..."); draw();
    if (!brain_move(&g, BRAIN_EXPERT, 7, 2500, thinking, &m, &n)) return;
    move_san(&g, &m, san, sizeof san);
    s_hint_a = SQ64(m.from); s_hint_b = SQ64(m.to); s_pick = -1;
    snprintf(b, sizeof b, n.score > BRAIN_MATE - 100 ? "Try %s: there is a mate in it!" : "Try %s.", san);
    note(ATTR(LCYAN, BLACK), b); snd_sfx(SFX_HINT);
}
static void take_back(void)
{
    int n = s_info.mode == MODE_TWO ? 1 : g.turn == s_info.me ? 2 : 1;
    if (g.history_len < n) { note(ATTR(GRAY, BLACK), "There is nothing to take back."); snd_sfx(SFX_BAD); return; }
    while (n--) chess_undo_move(&g, NULL);
    last_marks(); s_typed[0] = 0; keep();
    note(ATTR(GRAY, BLACK), "Taken back."); snd_sfx(SFX_MOVE);
}
static int draw_offered(void)                               /* does the computer take it? */
{
    BrainNote n;
    ChessMove m;
    s_think_hint = 1;
    if (!brain_move(&g, BRAIN_HARD, 7, 1000, thinking, &m, &n)) return 0;
    return n.score > 60 || (g.history_len > 80 && n.score > -30);        /* n: from the player's side */
}

/* ------------------------------------------------------------------ */
/*  The end                                                            */
/* ------------------------------------------------------------------ */
enum { END_LEFT, END_BOARD, END_RESIGNED, END_AGREED };
static int finished(int how)                                /* 1: another one like it */
{
    int why = game_over(&g), draw_ = how == END_AGREED || (how == END_BOARD && why != OVER_MATE), won, k;
    char loser = g.turn, b[120], t[80];
    long pts = 0, total = 0;
    s_pick = s_hint_a = s_hint_b = s_cur = -1; s_typed[0] = 0;
    won = !draw_ && loser != s_info.me;
    if (!save_end(s_player)) { elsewhere(); return 0; }
    if (s_info.mode == MODE_COMPUTER && !s_info.practice) {
        PointsRow *r = malloc(sizeof *r * 1024);
        int i, n;
        points_vs_computer(s_player, s_info.level, draw_ ? OUTCOME_DRAW : won ? OUTCOME_WIN : OUTCOME_LOSS);
        hub_spawn_sync();
        pts = draw_ ? play_worth(s_info.level, 1) : won ? play_worth(s_info.level, 0) : 0;
        if (r) { n = points_load(r, 1024); for (i = 0; i < n; i++) if (!strcmp(r[i].name, s_player)) total = r[i].total; free(r); }
    }
    if (draw_) snprintf(b, sizeof b, "A draw%s%s.", how == END_AGREED ? ", agreed" : ": ", how == END_AGREED ? "" : over_words(why));
    else if (s_info.mode == MODE_TWO) snprintf(b, sizeof b, "%s! %s wins.", how == END_RESIGNED ? "Resigned" : "Checkmate", loser == CHESS_WHITE ? "Black" : "White");
    else snprintf(b, sizeof b, how == END_RESIGNED ? "You resigned." : won ? "Checkmate! You win!" : "Checkmate. The computer wins.");
    if (how == END_BOARD) {                                 /* a look at the last position first */
        note(draw_ ? ATTR(YELLOW, BLACK) : won || s_info.mode == MODE_TWO ? ATTR(LGREEN, BLACK) : ATTR(LRED, BLACK), b); draw();
    }
    snd_music(MUS_NONE); snd_sfx(draw_ ? SFX_DRAW : won || s_info.mode == MODE_TWO ? SFX_WIN : SFX_LOSE);
    if (how == END_BOARD) {
        hot_clear(); ui_footer("~Enter goes on   ~View other side"); scr_flush();
        while ((k = ui_key(IDLE_MS)) == 'V' || k == KEY_CLICK) if (k == 'V') { s_flip = !s_flip; ui_forget(); board_open(s_flip); ui_footer("~Enter goes on   ~View other side"); draw(); } else break;
        if (k == KEY_NONE) return 0;
    }
    ui_forget(); st_still(PIC_END, 13);
    scr_center(15, b, draw_ ? ATTR(YELLOW, BLACK) : won || s_info.mode == MODE_TWO ? ATTR(LGREEN, BLACK) : ATTR(LRED, BLACK));
    snprintf(t, sizeof t, "%d move%s%s%s", (g.history_len + 1) / 2, g.history_len > 2 ? "s" : "", !s_info.start[0] && *opening_name(&g) ? "   " : "", s_info.start[0] ? "" : opening_name(&g)); scr_center(17, t, ATTR(GRAY, BLACK));
    if (s_info.mode == MODE_COMPUTER) {
        if (s_info.practice) snprintf(t, sizeof t, "A practice game: no points.");
        else if (pts) snprintf(t, sizeof t, "+%ld points: %ld in your career", pts, total);
        else snprintf(t, sizeof t, "No points this time. You have %ld in your career.", total);
        scr_center(19, t, ATTR(pts ? YELLOW : GRAY, BLACK));
        if (won && s_info.level < BRAIN_MASTER) { snprintf(t, sizeof t, "Ready for %s?", LEVEL_NAME[s_info.level + 1]); scr_center(21, t, ATTR(LCYAN, BLACK)); }
    }
    ui_footer("~Again   ~Q main menu"); scr_flush();
    do k = ui_key(IDLE_MS); while (k != KEY_NONE && k != 'A' && k != 'Q' && k != KEY_ESC && k != KEY_ENTER);
    return k == 'A';
}

/* ------------------------------------------------------------------ */
/*  Playing                                                            */
/* ------------------------------------------------------------------ */
static void help(void)
{
    static const char *const H[] = {
        "With the mouse: click one of your men, then where it goes.",
        "With the keyboard: arrows to a man, Enter, arrows to a square, Enter.",
        "Or type the move: e2e4, or the way books write it: Nf3, exd5, O-O.",
        "",
        "Dots show where a man can go, and corners what it can take.",
        "To castle, move the king two squares.",
        "A pawn on the last row becomes a queen, rook, bishop or knight.",
        "",
        "A draw: no legal move without check, neither side has enough left to",
        "mate, the same position three times, or 50 moves without a pawn move",
        "or a capture.",
        "",
        "? gives a hint and T takes a move back, in practice games.",
        "Up and Down scroll the moves in the menu's move list.",
        "Every move is saved: leave any time, or lose the line, and come back." };
    int i;
    ui_page(" HOW TO PLAY ");
    for (i = 0; i < (int)(sizeof H / sizeof H[0]) && i < 13; i++) scr_put(6, 4 + i, H[i], ATTR(GRAY, BLACK));
    scr_put(6, 18, H[14], ATTR(LCYAN, BLACK));
    ui_footer("Any key or a click goes back"); hot_area(1, 1, 80, 24, KEY_ESC); scr_flush();
    ui_key(IDLE_MS);
}
/* it's the other one's move and has been for two weeks */
static int away(void) { return s_info.mode == MODE_MATCH && g.turn != s_info.me && (long long)time(NULL) - s_match.since > MATCH_AWAY_DAYS * 86400LL; }
/* Esc or M: 0 = back to the game, else END_* + 1 */
static int menu(void)
{
    enum { M_BACK, M_VIEW, M_DRAW, M_RESIGN, M_HELP, M_LEAVE, M_COUNT };
    static const char *const T[M_COUNT] = { "Back to the game", "View other side", "Offer a draw", "Resign", "How to play", "Leave: it's saved" };
    static const char KEYS[] = "BVORHL";
    int sel = 0, i, k, x = board_side_x(), w = board_side_w();
    s_pick = -1; s_typed[0] = 0; note(ATTR(GRAY, BLACK), ""); snd_sfx(SFX_SELECT); s_cur = -1; g_ui_hover = NULL; g_ui_tick = NULL;
    draw();
    for (;;) {
        hot_clear();
        scr_fill(x, 6, w, 11, ' ', ATTR(GRAY, BLACK));
        for (i = 0; i < M_COUNT; i++) { char b[40]; int n; n = snprintf(b, sizeof b, " %-*s", w - 1, i == M_DRAW && away() ? "Our win: they left" : T[i]); ui_word(x, 7 + i, b, n > w ? w : n, 2, i == sel); hot_area(x, 7 + i, w, 1, KEYS[i]); }
        ui_footer("~Up/~Down   ~Enter   ~Esc back to the game"); scr_flush();
        k = ui_key(IDLE_MS);
        if (k == KEY_NONE) return END_LEFT + 1;
        if (k == KEY_UP || k == KEY_DOWN) { sel = (sel + (k == KEY_UP ? M_COUNT - 1 : 1)) % M_COUNT; snd_sfx(SFX_SELECT); continue; }
        if (k == KEY_ESC) k = 'B';
        if (k == KEY_ENTER) k = KEYS[sel];
        if (!strchr(KEYS, k)) continue;
        hot_clear();
        if (k == 'V') s_flip = !s_flip;
        if (k == 'H') help();
        if (k == 'V' || k == 'H' || k == 'B') return 0;
        if (k == 'L') return END_LEFT + 1;
        if (k == 'R') return ask("Resign this game?", "YN") == 'Y' ? END_RESIGNED + 1 : 0;
        if (s_info.mode == MODE_MATCH) return END_AGREED + 1;
        if (s_info.mode == MODE_TWO) return ask("Do both of you agree to a draw?", "YN") == 'Y' ? END_AGREED + 1 : 0;
        if (g.history_len < 40) { note(ATTR(GRAY, BLACK), "Too early: ask after move 20."); return 0; }
        if (!draw_offered()) return END_AGREED + 1;
        note(ATTR(LRED, BLACK), "The computer wants to play on."); return 0;
    }
}
/* The player's move: 1 and *m.  0: gone, or silent too long.  Else a key that isn't about moving. */
static int human(ChessMove *m)
{
    while (term_online()) {
        int k, sq;
        g_ui_hover = hovered; g_ui_tick = s_tick;
        draw();
        k = s_queued; s_queued = 0;
        if (!k) k = ui_key_typed(IDLE_MS);
        if (k == KEY_NONE) return 0;
        if (k == KEY_CLICK) {
            sq = board_at(g_mouse_x, g_mouse_y); s_typed[0] = 0;
            if (sq >= 0 && touch(sq, m)) return 1;
            footer(); continue;
        }
        if (k == KEY_UP || k == KEY_DOWN || k == KEY_LEFT || k == KEY_RIGHT) {
            int v = s_cur < 0 ? s_to >= 0 ? s_to : g.turn == CHESS_WHITE ? 52 : 12 : s_cur;
            if (s_cur >= 0) {
                int c = v & 7, r = v >> 3, d = s_flip ? -1 : 1;
                if (k == KEY_LEFT) c -= d; else if (k == KEY_RIGHT) c += d; else if (k == KEY_UP) r -= d; else r += d;
                if (c < 0 || c > 7 || r < 0 || r > 7) continue;
                v = r * 8 + c;
            }
            s_cur = v; continue;
        }
        if (k == KEY_BKSP) { if (s_typed[0]) s_typed[strlen(s_typed) - 1] = 0; continue; }
        if (k == KEY_ESC && s_typed[0]) { s_typed[0] = 0; continue; }
        if (k == KEY_ESC && s_pick >= 0) { s_pick = -1; footer(); continue; }
        if (k == KEY_ENTER || k == ' ') {
            int go = 0;
            if (s_typed[0]) go = typed(m, 1);
            else if (s_cur >= 0) go = touch(s_cur, m);
            else note(ATTR(GRAY, BLACK), "Choose a man with the arrows.");
            if (go) return 1;
            footer(); continue;
        }
        if (k < 256 && (s_typed[0] ? isalnum(k) || k == '-' || k == '=' : strchr("abcdefghNBRQKOnrqko0", k) != NULL)) {
            size_t n = strlen(s_typed);
            if (n < sizeof s_typed - 1) { s_typed[n] = (char)k; s_typed[n + 1] = 0; }
            s_pick = -1;
            if (typed(m, 0)) return 1;
            footer(); continue;
        }
        k = k < 256 ? toupper(k) : k;
        if (k == 'V') { s_flip = !s_flip; s_cur = -1; open_board(); }
        else return k;
    }
    return 0;
}
/* somebody challenged this player, or made a move, while they were at something else */
static int news(void)
{
    static int had = -1;
    int o, n, more;
    if (had >= 0 && !match_changed()) return 0;
    n = match_waiting(s_player, &o); n += o; more = had >= 0 && n > had; had = n;
    return more;
}
static int table(void)                                      /* END_* */
{
    ChessMove m;
    open_board();
    snd_music(MUS_THINK); snd_sfx(SFX_START);
    s_queued = 0; s_tick = news;
    while (term_online()) {
        int k;
        if (s_taken) return END_LEFT;
        if (game_over(&g)) return END_BOARD;
        if (!my_turn()) { g_ui_hover = NULL; s_cur = -1; computer(); footer(); continue; }
        k = human(&m);
        if (k == 1) { make(&m); note(ATTR(GRAY, BLACK), ""); footer(); }
        else if (!k || k == 'L') return END_LEFT;
        else if (k == KEY_TICK) { note(ATTR(YELLOW, BLACK), "A caller waits for you: see Matches."); snd_sfx(SFX_TURN); }
        else if (k == '?' && s_info.mode == MODE_COMPUTER) { if (s_info.practice) hint(); else { note(ATTR(GRAY, BLACK), "Hints are for practice games."); snd_sfx(SFX_BAD); } }
        else if (k == 'T') { if (s_info.practice || s_info.mode == MODE_TWO) take_back(); else { note(ATTR(GRAY, BLACK), "Taking back is for practice games."); snd_sfx(SFX_BAD); } }
        else if (k == 'M' || k == KEY_ESC) { int r = menu(); if (r) return r - 1; open_board(); }
    }
    return END_LEFT;
}

/* ------------------------------------------------------------------ */
/*  Today's Challenge                                                  */
/* ------------------------------------------------------------------ */
/* 100, 60 or 30 for the first, second or third try, and a point for each second under 50 */
static long daily_points(int tries, long seconds) { static const long P[3] = { 100, 60, 30 }; return P[tries] + (seconds < 50 ? 50 - seconds : 0); }
static int right_move(const ChessMove *m)                   /* it mates, or in a mate in two it still forces it */
{
    int ok;
    chess_make_move(&g, m);
    ok = chess_in_checkmate(&g) || (s_day.step == 2 && g.history_len == 1 && mate_forced(&g));
    chess_undo_move(&g, NULL);
    return ok;
}
static void why_not(const ChessMove *m)
{
    ChessMove r;
    char a[12], b[12] = "", t[80];
    int over, check;
    move_san(&g, m, a, sizeof a);
    chess_make_move(&g, m);
    over = game_over(&g); check = chess_king_attacked(&g, g.turn);
    if (!over && mate_reply(&g, &r)) move_san(&g, &r, b, sizeof b);
    chess_undo_move(&g, NULL);
    if (over == OVER_STALEMATE) snprintf(t, sizeof t, "%s is stalemate: a draw!", a);
    else if (!check && s_day.step < 2) snprintf(t, sizeof t, "%s isn't even check.", a);
    else snprintf(t, sizeof t, "Not %s: there's %s.", a, b[0] ? b : "a way out");
    note(ATTR(LRED, BLACK), t); snd_sfx(SFX_BAD);
}
static void answer(void)                                    /* plays it out */
{
    ChessMove m;
    if (s_day.step == 2 && !g.history_len) {
        if (!mate_in_2(&g, &m, 1)) return;
        make(&m); draw(); term_sleep(700);
        if (!mate_reply(&g, &m)) return;
        make(&m); draw(); term_sleep(700);
    }
    if (mate_in_1(&g, &m)) { make(&m); draw(); }
}
static int goes_on(const char *foot)                        /* 0: gone */
{
    int k;
    g_ui_hover = NULL; s_cur = -1; hot_clear(); ui_footer(foot); draw();
    do k = ui_key(IDLE_MS); while (k != KEY_NONE && k != KEY_ENTER && k != ' ' && k != KEY_CLICK);
    return k != KEY_NONE;
}
static int one_puzzle(void)                            /* 1: done, right or not; 0: left */
{
    uint64_t start;
    int right = 0, fresh = !s_day.seen;                     /* leaving to think it over costs the quick points */
    long pts = 0;
    char b[80];
    if (!chess_load_fen(&g, g_puzzle[daily_index(s_day.day)][s_day.step])) return 0;
    s_tick = NULL; s_info.me = g.turn; s_flip = g.turn == CHESS_BLACK; last_marks(); s_cur = -1; s_typed[0] = 0; s_queued = 0;
    note(ATTR(GRAY, BLACK), fresh ? "Find the mate. Quick answers score more." : "Welcome back.");
    s_day.seen = 1; if (day_keep(&s_day) < 0) return 0;
    open_board(); snd_sfx(SFX_START);
    start = term_now();
    while (!right && s_day.tries < 3) {
        ChessMove m;
        int k = human(&m);
        if (!k || k == 'L' || k == 'Q' || k == KEY_ESC) return 0;
        if (k != 1) continue;
        if (!right_move(&m)) {
            s_pick = -1; s_typed[0] = 0; s_day.tries++; if (day_keep(&s_day) < 0) return 0;      /* counted at once: hanging up doesn't undo it */
            why_not(&m); footer(); continue;
        }
        note(ATTR(LGREEN, BLACK), ""); make(&m);
        if (chess_in_checkmate(&g)) right = 1;
        else { note(ATTR(LGREEN, BLACK), "Yes! Now finish it."); draw(); term_sleep(500); if (mate_reply(&g, &m)) make(&m); footer(); }
    }
    if (!term_online()) return 0;
    if (right) { pts = daily_points(s_day.tries, fresh ? (long)((term_now() - start) / 1000) : 50); s_day.solved++; snd_sfx(SFX_CROWN); }
    else { note(ATTR(YELLOW, BLACK), "Here is how."); draw(); term_sleep(900); answer(); }
    s_day.score += pts;
    if (s_day.step == PUZZLES - 1) s_day.streak++;
    { DailyRow r = s_day; int k; r.step++; r.tries = r.seen = 0; k = day_keep(&r); if (k < 0) return 0; if (k && r.step == PUZZLES) { hub_queue(s_player, r.score, HUB_TODAY); hub_spawn_sync(); } }      /* the panel still shows this one */
    if (right) snprintf(b, sizeof b, "Checkmate! +%ld points", pts);
    else snprintf(b, sizeof b, "It was %s.", g.history_len ? s_san[0] : "there");
    note(right ? ATTR(LGREEN, BLACK) : ATTR(YELLOW, BLACK), b);
    if (!goes_on(s_day.step < PUZZLES - 1 ? "~Enter next puzzle" : "~Enter today's scores")) return 0;
    s_day.step++; s_day.tries = s_day.seen = 0;
    return 1;
}
void play_daily(void)
{
    memset(&s_info, 0, sizeof s_info); s_info.mode = MODE_DAILY;
    daily_get(s_player, daily_today(), &s_day); s_day_was = s_day; s_taken = 0;
    if (s_day.step < PUZZLES) snd_music(MUS_PUZZLE);
    while (s_day.step < PUZZLES) if (!one_puzzle()) { if (s_taken) elsewhere(); ui_forget(); snd_music(MUS_MENU); return; }
    snd_music(MUS_MENU); leaders(s_player, 2); ui_forget();
}
/* ------------------------------------------------------------------ */
/*  A match with another caller                                        */
/* ------------------------------------------------------------------ */
const char *play_where(void) { return s_info.mode == MODE_MATCH ? s_match.id : ""; }
static const char *other(void) { return s_match.name[!s_side]; }
static int match_tick(void)
{
    char w[32] = "";
    int there = here_is(other(), w, sizeof w) && !strcmp(w, s_match.id), was = s_there;
    s_there = there;
    return match_changed() || there != was;
}
/* what happened since: their moves, their words */
static void catch_up(void)
{
    char said[MATCH_SAY], id[32], b[160];
    const char *p;
    int n, moved = 0;
    snprintf(said, sizeof said, "%s", s_match.say[!s_side]); snprintf(id, sizeof id, "%s", s_match.id);
    if (!match_get(id, &s_match)) { s_match.state = MATCH_DONE; s_match.winner = 2; s_match.why = 0; return; }
    for (p = s_match.moves, n = 0; *p; n++) {
        int len = (int)strcspn(p, " ");
        if (n >= g.history_len) {
            char u[8];
            ChessMove m;
            snprintf(u, sizeof u, "%.*s", len, p);
            if (move_read(&g, u, &m) != 1) break;
            make(&m); moved = 1;
        }
        p += len; while (*p == ' ') p++;
    }
    if (g.history_len > n) { match_game(&s_match, &g); names_again(); last_marks(); }      /* ours didn't count: back to what's true */
    if (s_match.state == MATCH_DONE) return;
    if (moved && my_turn()) note(chess_king_attacked(&g, g.turn) ? ATTR(LRED, BLACK) : ATTR(GRAY, BLACK), chess_king_attacked(&g, g.turn) ? "Check! Your move." : "Your move.");
    if (s_match.say[!s_side][0] && strcmp(said, s_match.say[!s_side])) { snprintf(b, sizeof b, "\"%s\"", s_match.say[!s_side]); note(ATTR(LCYAN, BLACK), b); snd_sfx(SFX_TURN); }
    footer();
}
static void say_something(void)
{
    char b[MATCH_SAY] = "";
    int n = 0, k;
    g_ui_hover = NULL; g_ui_tick = NULL; ui_footer("");
    for (;;) {
        scr_fill(1, 24, 79, 1, ' ', ATTR(WHITE, BLUE)); scr_printf(2, 24, ATTR(YELLOW, BLUE), "Say:"); scr_printf(7, 24, ATTR(WHITE, BLUE), "%s_", b); scr_flush();
        k = ui_key_typed(IDLE_MS);
        if (k == KEY_NONE || k == KEY_ESC) break;
        if (k == KEY_BKSP && n) b[--n] = 0;
        else if (k == KEY_ENTER) { if (n && match_say(s_match.id, s_side, b)) { char t[100]; snprintf(t, sizeof t, "You: %s", b); note(ATTR(GRAY, BLACK), t); } break; }
        else if (k >= 32 && k < 127 && n < MATCH_SAY - 5) { b[n++] = (char)k; b[n] = 0; }
    }
    footer();
}
/* their move: 0 = gone, else a key */
static int watch(void)
{
    while (term_online()) {
        int k;
        g_ui_hover = NULL; g_ui_tick = s_tick; s_cur = -1; draw();
        k = ui_key(IDLE_MS);
        if (k == KEY_NONE) return 0;
        if (k == 'V') { s_flip = !s_flip; open_board(); }
        else if (k != KEY_CLICK) return k;
    }
    return 0;
}
static void match_over(void)
{
    int won = s_match.winner == s_side, draw_ = s_match.winner == 2, w = s_match.why;
    char b[160], t[80];
    uint8_t c = draw_ ? ATTR(YELLOW, BLACK) : won ? ATTR(LGREEN, BLACK) : ATTR(LRED, BLACK);
    if (!w) return;                                         /* it isn't there any more */
    if (draw_) snprintf(b, sizeof b, "A draw%s%s.", w == WHY_AGREED ? ", agreed" : ": ", w == WHY_AGREED ? "" : over_words(w));
    else if (w == WHY_RESIGNED) snprintf(b, sizeof b, won ? "%s resigned. You win!" : "You resigned. %s wins.", other());
    else if (w == WHY_AWAY) snprintf(b, sizeof b, won ? "%s stayed away. You win!" : "You were away too long. %s wins.", other());
    else snprintf(b, sizeof b, won ? "Checkmate! You beat %s!" : "Checkmate. %s wins.", other());
    note(c, b); snd_music(MUS_NONE); snd_sfx(draw_ ? SFX_DRAW : won ? SFX_WIN : SFX_LOSE);
    match_seen(s_match.id, s_side);
    if (!goes_on("~Enter goes on")) return;
    ui_forget(); st_still(PIC_END, 13);
    scr_center(15, b, c);
    snprintf(t, sizeof t, "%d move%s", (g.history_len + 1) / 2, g.history_len > 2 ? "s" : ""); scr_center(17, t, ATTR(GRAY, BLACK));
    if (!s_match.points) snprintf(t, sizeof t, "No points: it ended before move %d.", MATCH_POINTS_PLIES / 2);
    else if (won || draw_) snprintf(t, sizeof t, "+%d points", s_match.points);
    else snprintf(t, sizeof t, "%s gets %d points.", other(), s_match.points);
    scr_center(19, t, ATTR(YELLOW, BLACK));
    ui_footer("~Enter goes back"); hot_area(1, 1, 80, 24, KEY_ENTER); scr_flush();
    ui_key(IDLE_MS);
}
void play_match(const char *id)
{
    int asked = 0;
    if (!match_get(id, &s_match) || (s_side = match_mine(&s_match, s_player)) < 0 || s_match.state == MATCH_OFFERED || !match_game(&s_match, &g)) return;
    memset(&s_info, 0, sizeof s_info); s_info.mode = MODE_MATCH; s_info.me = s_side ? CHESS_BLACK : CHESS_WHITE;
    snprintf(s_info.start, sizeof s_info.start, "%s", s_match.start);
    names_again(); last_marks(); s_cur = -1; s_typed[0] = 0; s_queued = 0; s_flip = s_side; s_there = 0; s_tick = match_tick;
    match_tick();
    if (s_match.say[!s_side][0]) { char b[100]; snprintf(b, sizeof b, "\"%s\"", s_match.say[!s_side]); note(ATTR(LCYAN, BLACK), b); }
    else note(ATTR(GRAY, BLACK), my_turn() ? "Your move." : s_there ? "Their move." : "Their move. It can wait: just leave.");
    open_board(); snd_music(MUS_THINK); snd_sfx(SFX_START);
    while (term_online() && s_match.state == MATCH_ON) {
        ChessMove m;
        int k, r;
        if (s_match.draw == !s_side && !asked) {
            char b[100];
            asked = 1; snprintf(b, sizeof b, "%.40s offers a draw. Take it?", other());
            k = ask(b, "YN");
            if (k == 'Y') match_end(s_match.id, 2, WHY_AGREED); else if (k == 'N') match_draw(s_match.id, -1);
            catch_up(); continue;
        }
        if (s_match.draw != !s_side) asked = 0;
        k = my_turn() ? human(&m) : watch();
        if (!k || k == 'L') break;
        if (k == 1) {
            char u[6];
            move_uci(&m, u);
            if (match_move(s_match.id, s_side, g.history_len, u)) { make(&m); note(ATTR(GRAY, BLACK), s_there ? "" : "Sent. You can leave: it will wait."); }
            else { note(ATTR(LRED, BLACK), "It didn't go through. Try it again."); s_pick = -1; s_typed[0] = 0; }
            catch_up();
        } else if (k == KEY_TICK) catch_up();
        else if (k == 'S') say_something();
        else if (k == 'M' || k == KEY_ESC) {
            r = menu() - 1;
            if (r == END_LEFT) break;
            if (r == END_RESIGNED) match_end(s_match.id, !s_side, WHY_RESIGNED);
            else if (r == END_AGREED && away()) match_end(s_match.id, s_side, WHY_AWAY);
            else if (r == END_AGREED && match_draw(s_match.id, s_side)) note(ATTR(GRAY, BLACK), "You offered a draw.");
            open_board(); catch_up();
        }
    }
    if (term_online() && s_match.state == MATCH_DONE) match_over();
    s_info.mode = MODE_COMPUTER; s_tick = NULL;
    ui_forget(); snd_music(MUS_MENU);
}

static void run(void)
{
    for (;;) {
        int how;
        names_again(); last_marks(); s_cur = -1; s_typed[0] = 0;
        s_flip = s_info.mode == MODE_COMPUTER && s_info.me == CHESS_BLACK;
        note(ATTR(GRAY, BLACK), g.history_len ? "Welcome back." : my_turn() ? "Your move. Click, or arrows and Enter." : "");
        how = table();
        if (s_taken) { elsewhere(); break; }
        if (how == END_LEFT || !term_online()) break;
        if (!finished(how)) break;
        if (s_info.mode == MODE_COMPUTER) s_info.me = s_info.me == CHESS_WHITE ? CHESS_BLACK : CHESS_WHITE;      /* the other side this time */
        s_info.start[0] = 0; chess_init(&g);
    }
    ui_forget(); snd_music(MUS_MENU);
}
void play_new(const GameInfo *info) { s_taken = 0; save_fresh(); s_info = *info; s_info.start[0] = 0; chess_init(&g); run(); }
void play_saved(void) { s_taken = 0; if (save_take(s_player, &g, &s_info)) run(); }
