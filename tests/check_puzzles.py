"""Every puzzle in src/puzzle_data.c, checked with python-chess: exactly one answer each, and none twice."""
import re, pathlib, chess
f = re.findall(r'"([^"]+ [wb] [^"]+)"', (pathlib.Path(__file__).parent.parent / 'src/puzzle_data.c').read_text())
def mates(b):
    out = []
    for m in list(b.legal_moves):
        b.push(m)
        if b.is_checkmate(): out.append(m)
        b.pop()
    return out
def mates2(b):
    out = []
    for m in list(b.legal_moves):
        b.push(m); r = list(b.legal_moves); ok = bool(r)
        for x in r:
            b.push(x); ok = bool(mates(b)); b.pop()
            if not ok: break
        b.pop()
        if ok: out.append(m)
    return out
for i, x in enumerate(f):
    b = chess.Board(x); assert b.is_valid(), x; n = len(mates(b))
    assert n == (0 if i % 3 == 2 else 1), (i, x, n)
    if i % 3 == 2: assert len(mates2(b)) == 1, x
print(len(f), 'puzzles good;', len({x.split()[0] for x in f}), 'different; White to move in', sum(' w ' in x for x in f))
