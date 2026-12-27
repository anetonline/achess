"""Every rule against python-chess (pip install chess):  ./crosscheck GAMES SEED | python3 crosscheck.py"""
import sys, collections, chess
OVER = ['', 'checkmate', 'stalemate', 'bare', 'repeated', 'fifty', 'long']
n = bad = 0; ends = collections.Counter(); seen = collections.Counter()
for line in sys.stdin:
    if line.startswith('G'): b = chess.Board(); continue
    _, fen, over, check, moves, played = line.rstrip('\n').split('|'); n += 1; err = []
    if fen.split()[:3] != b.fen().split()[:3] or fen.split()[4:] != b.fen().split()[4:]: err.append('position ' + b.fen())
    mine = dict(m.split('=', 1) for m in moves.split()); theirs = {m.uci(): b.san(m) for m in b.legal_moves}
    if mine != theirs: err.append('moves %s' % (set(mine.items()) ^ set(theirs.items())))
    if int(check) != b.is_check(): err.append('check')
    want = 'checkmate' if b.is_checkmate() else 'stalemate' if b.is_stalemate() else 'bare' if b.is_insufficient_material() else 'repeated' if b.is_repetition(3) else 'fifty' if b.halfmove_clock >= 100 else ''
    if OVER[int(over)] != want: err.append('over: mine %r theirs %r' % (OVER[int(over)], want))
    if err: bad += 1; print(fen, err) if bad < 10 else None
    if want: ends[want] += 1
    if played != '-':
        m = chess.Move.from_uci(played); seen['en passant'] += b.is_en_passant(m); seen['castle'] += b.is_castling(m); seen['promotion'] += bool(m.promotion); seen['check'] += b.gives_check(m); b.push(m)
print(n, 'positions,', bad, 'differences;', dict(ends), dict(seen)); sys.exit(bad > 0)
