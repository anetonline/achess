#!/usr/bin/env python3
"""ANetCHESS soundtrack: original pieces, written as notation here and
turned into Standard MIDI Files (format 1) embedded in src/music_data.c.
SyncTERM 2.0 plays them through its MIDI synth, looping each track.

    python3 tools/make_music.py          (rewrites src/music_data.c)
    python3 tools/make_music.py --mid D  (also writes the .mid files to D, to listen)

Notation: "D5/2" = note D octave 5 for 2 eighths; "r/2" a rest; chords are
lists. Octave 4 starts at middle C (MIDI 60).  Every bar is checked to add up
to eight eighths."""
import sys, os


PPQ = 96
EIGHTH = PPQ // 2
NOTES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def pitch(n):
    base = NOTES[n[0]]
    i = 1
    while n[i] in '#b':
        base += 1 if n[i] == '#' else -1
        i += 1
    return 12 * (int(n[i:]) + 1) + base


def parse(seq):
    """'D5/2 E5/1 r/1 [D4,F#4,A4]/8' -> [(pitches, eighths)]"""
    out = []
    for tok in seq.split():
        what, dur = tok.split('/')
        if what == 'r':
            out.append(([], float(dur)))
        elif what.startswith('['):
            out.append(([pitch(p) for p in what[1:-1].split(',')], float(dur)))
        else:
            out.append(([pitch(what)], float(dur)))
    return out


def vlq(v):
    b = [v & 0x7F]
    v >>= 7
    while v:
        b.insert(0, (v & 0x7F) | 0x80)
        v >>= 7
    return bytes(b)


def track(events):
    """events: (tick, priority, bytes) -> MTrk chunk"""
    events.sort(key=lambda e: (e[0], e[1]))
    data, now = b'', 0
    for t, _, ev in events:
        data += vlq(t - now) + ev
        now = t
    data += vlq(0) + b'\xff\x2f\x00'
    return b'MTrk' + len(data).to_bytes(4, 'big') + data


def voice(seq, ch, program, vel, gate=0.9, repeat=1):
    ev = [(0, 0, bytes([0xC0 | ch, program]))]
    t = 0
    for _ in range(repeat):
        for ps, d in parse(seq):
            length = int(d * EIGHTH)
            for p in ps:
                ev.append((t, 2, bytes([0x90 | ch, p, vel])))
                ev.append((t + max(1, int(length * gate)), 1, bytes([0x80 | ch, p, 0])))
            t += length
    return ev, t


def drums(pattern, bars, vel=90):
    """pattern: {note: 'x...x...'} one char per sixteenth, 16 per bar"""
    ev, s = [], PPQ // 4
    for bar in range(bars):
        for note, pat in pattern.items():
            for i, c in enumerate(pat):
                if c in 'xX':
                    t = (bar * 16 + i) * s
                    v = vel if c == 'x' else min(127, vel + 25)
                    ev.append((t, 2, bytes([0x99, note, v])))
                    ev.append((t + s // 2, 1, bytes([0x89, note, 0])))
    return ev


def song(bpm, parts, length):
    tempo = int(60_000_000 / bpm)
    head = [(0, 0, b'\xff\x51\x03' + tempo.to_bytes(3, 'big')), (0, 0, b'\xff\x58\x04\x04\x02\x18\x08')]
    chunks = [track(head)] + [track(p) for p in parts]
    # a silent marker at the very end so every loop is exactly `length` long
    chunks.append(track([(length, 0, b'\xff\x06\x03end')]))
    return b'MThd' + (6).to_bytes(4, 'big') + (1).to_bytes(2, 'big') + len(chunks).to_bytes(2, 'big') + PPQ.to_bytes(2, 'big') + b''.join(chunks)


def arps(chords, pattern):
    """each chord (list of note names) spread as eighths by index pattern"""
    out = []
    for ch in chords:
        for i in pattern:
            out.append(ch[i] + '/1')
    return ' '.join(out)



def bars(seq, n):
    """check a line adds up to n bars of 8 eighths"""
    total = sum(d for _, d in parse(seq))
    if abs(total - n * 8) > 1e-6: sys.exit('a part is %g eighths long, not %d' % (total, n * 8))
    return seq


def chord_line(chords, pattern):
    """a chord per bar, played in the rhythm `pattern` ('x/1 x/1 r/1 ...')"""
    out = []
    for c in chords:
        out.append(' '.join(('[%s]/%s' % (c, d)) if w == 'x' else 'r/%s' % d for w, d in (t.split('/') for t in pattern.split())))
    return ' '.join(out)


def bassline(roots, pattern):
    """per bar: each step is 'r' (root), 'o' (octave up), 'f' (fifth) or '-' (rest), an eighth each"""
    up = lambda n, k: n[:-1] + str(int(n[-1]) + k)
    fifth = {'C': 'G', 'D': 'A', 'E': 'B', 'F': 'C', 'G': 'D', 'A': 'E', 'B': 'F#'}
    out = []
    for r in roots:
        name = r[:-1]; octv = int(r[-1])
        f = fifth[name[0]] + ('b' if name.endswith('b') and name[0] != 'B' else '')
        f = {'Bb': 'F', 'Ab': 'Eb', 'Db': 'Ab', 'Eb': 'Bb'}.get(name, f)
        if name == 'B': f = 'F#'
        if name.endswith('#'): f = {'C#': 'G#', 'F#': 'C#', 'G#': 'D#'}[name]
        fo = octv + (1 if 'CDEFGAB'.index(f[0]) < 'CDEFGAB'.index(name[0]) else 0)
        for s in pattern:
            out.append({'r': r + '/1', 'o': up(r, 1) + '/1', 'f': '%s%d/1' % (f, fo), '-': 'r/1'}[s])
    return ' '.join(out)


def pads(chords): return bars(' '.join('[%s]/8' % c for c in chords), len(chords))
def roots(chords, down=1):
    out = []
    for c in chords: n = c.split(',')[0]; out.append(n[:-1] + str(int(n[-1]) - down))
    return out
def timp(notes, pattern): return ' '.join((n + '/1') if s == 'x' else 'r/1' for n in notes for s in pattern)


GTR, BASS, SYN = 30, 38, 81             # distorted guitar, synth bass, saw lead
ROCK = {36: 'x...x...x.x.x...', 38: '....x.......x...', 42: 'x.x.x.x.x.x.x.x.', 49: 'x...............'}
def fifths(rt): return [','.join((n, F5[n[:-1]] % (int(n[-1]) + (n[0] in 'FGAB'))) + (n[:-1] + str(int(n[-1]) + 1),)) for n in rt]
F5 = {'C': 'G%d', 'D': 'A%d', 'E': 'B%d', 'F': 'C%d', 'G': 'D%d', 'A': 'E%d', 'B': 'F#%d', 'Bb': 'F%d', 'Eb': 'Bb%d', 'Ab': 'Eb%d', 'C#': 'G#%d', 'F#': 'C#%d', 'G#': 'D#%d'}
def low1(rt): return [n[:-1] + str(int(n[-1]) - 1) for n in rt]


# ---------------------------------------------------------------- menu
# "Kings Walk" -- D minor, 92 bpm, 16 bars: a court dance, harpsichord and strings.
def menu():
    r = ['D3', 'A2', 'Bb2', 'F2', 'G2', 'D3', 'A2', 'A2', 'D3', 'C3', 'F2', 'Bb2', 'G2', 'A2', 'D3', 'A2']
    ch = {'D3': 'D4,F4,A4,D5', 'A2': 'C#4,E4,A4,C#5', 'Bb2': 'D4,F4,Bb4,D5', 'F2': 'C4,F4,A4,C5', 'G2': 'D4,G4,Bb4,D5', 'C3': 'C4,E4,G4,C5'}
    mel = bars('D5/2 A4/1 D5/1 F5/2 E5/1 D5/1 ' 'C#5/2 E5/2 A4/4 ' 'D5/2 F5/1 G5/1 F5/2 D5/2 ' 'C5/3 A4/1 F4/4 ' 'Bb4/2 D5/1 G5/1 F5/1 E5/1 D5/2 ' 'F5/2 A5/2 D5/4 ' 'E5/1 F5/1 E5/1 D5/1 C#5/2 B4/2 ' 'A4/6 r/2 '
               'A5/2 F5/1 A5/1 D6/2 C6/1 Bb5/1 ' 'G5/2 E5/1 G5/1 C6/4 ' 'A5/2 F5/1 A5/1 C6/2 A5/2 ' 'Bb5/3 A5/1 G5/2 F5/2 ' 'G5/1 A5/1 Bb5/1 G5/1 E5/2 D5/2 ' 'C#5/2 E5/2 G5/2 E5/2 ' 'F5/2 E5/1 F5/1 D5/4 ' 'C#5/2 E5/2 A4/2 r/2', 16)
    return song(92, [voice(mel, 0, 6, 74, .85)[0], voice(bars(arps([ch[x].split(',') for x in r], [0, 2, 1, 2, 3, 2, 1, 2]), 16), 1, 6, 42, .6)[0], voice(bars(' '.join('%s/3 %s/1 %s/4' % (x, x, x) for x in r), 16), 2, 43, 64, .8)[0],
                     voice(pads([ch[x] for x in r]), 3, 48, 44, 1.)[0], drums({47: 'x.......x...x...', 54: '........x.......'}, 16, 40)], 16 * 8 * EIGHTH), 16, 92


# ---------------------------------------------------------------- think
# "Long Think" -- F major, 66 bpm, 16 bars: a quiet piano that stays out of the way.
def think():
    r = ['F2', 'D2', 'Bb2', 'C3', 'A2', 'D2', 'G2', 'C3', 'F2', 'A2', 'Bb2', 'F2', 'G2', 'C3', 'F2', 'C3']
    ch = {'F2': 'A3,C4,E4,A4', 'D2': 'A3,D4,F4,A4', 'Bb2': 'Bb3,D4,F4,A4', 'C3': 'G3,Bb3,E4,G4', 'A2': 'G3,C4,E4,G4', 'G2': 'Bb3,D4,F4,Bb4'}
    mel = bars('C5/6 A4/2 ' 'F5/4 E5/2 D5/2 ' 'D5/6 r/2 ' 'E5/3 D5/1 C5/4 ' 'r/2 G5/2 E5/2 C5/2 ' 'D5/4 F5/4 ' 'E5/2 D5/2 Bb4/4 ' 'C5/6 r/2 '
               'A5/4 G5/2 F5/2 ' 'E5/6 C5/2 ' 'D5/2 F5/2 A5/4 ' 'G5/2 F5/2 C5/4 ' 'r/2 Bb4/2 D5/2 F5/2 ' 'E5/4 G5/4 ' 'F5/6 r/2 ' 'r/8', 16)
    return song(66, [voice(mel, 0, 0, 50, .95)[0], voice(bars(arps([ch[x].split(',') for x in r], [0, 1, 2, 3, 2, 1, 2, 1]), 16), 1, 0, 32, 1.)[0], voice(bars(' '.join('%s/8' % x for x in r), 16), 2, 32, 48, .95)[0], voice(pads([ch[x] for x in r]), 3, 89, 26, 1.)[0]], 16 * 8 * EIGHTH), 16, 66


# ---------------------------------------------------------------- puzzle
# "One Good Move" -- E minor, 104 bpm, 16 bars: plucked strings and a ticking clock.
def puzzle():
    r = ['E2', 'E2', 'C3', 'B2', 'E2', 'A2', 'B2', 'B2', 'G2', 'D3', 'C3', 'A2', 'E2', 'B2', 'E2', 'B2']
    ch = {'E2': 'E4,G4,B4,E5', 'C3': 'E4,G4,C5,E5', 'B2': 'D#4,F#4,A4,B4', 'A2': 'E4,A4,C5,E5', 'G2': 'D4,G4,B4,D5', 'D3': 'D4,F#4,A4,D5'}
    mel = bars('E5/1 r/1 B4/1 r/1 G4/2 B4/2 ' 'r/2 E5/1 F#5/1 G5/4 ' 'E5/1 r/1 G5/1 r/1 C6/2 B5/2 ' 'A5/1 F#5/1 D#5/2 B4/4 ' 'E5/1 r/1 B4/1 r/1 G4/2 E5/2 ' 'r/2 C5/1 E5/1 A5/4 ' 'F#5/2 A5/1 F#5/1 D#5/2 F#5/2 ' 'B4/6 r/2 '
               'B5/1 r/1 G5/1 r/1 D5/2 G5/2 ' 'A5/1 F#5/1 D5/2 A5/4 ' 'G5/1 r/1 E5/1 r/1 C5/2 E5/2 ' 'A5/1 E5/1 C5/2 A4/4 ' 'G5/1 F#5/1 E5/1 B4/1 G4/2 B4/2 ' 'D#5/1 F#5/1 A5/2 F#5/4 ' 'E5/2 B4/1 G4/1 E4/4 ' 'r/8', 16)
    return song(104, [voice(mel, 0, 45, 72, .6)[0], voice(bars(arps([ch[x].split(',') for x in r], [0, 2, 1, 2, 0, 3, 1, 2]), 16), 1, 45, 42, .4)[0], voice(bars(bassline(r, 'r---f---'), 16), 2, 32, 66, .8)[0], voice(pads([ch[x] for x in r]), 3, 48, 26, 1.)[0],
                      drums({76: 'x...x...x...x...', 77: '..x...x...x...x.'}, 16, 38)], 16 * 8 * EIGHTH), 16, 104


def main():
    import hashlib
    songs = []
    for f in (menu, think, puzzle):        # in the order of MUS_* in src/snd.h
        d, n, bpm = f()
        # the name carries a hash of the notes: SyncTERM keeps the file in its
        # cache for the BBS, and a changed tune must not be mistaken for the old one
        songs.append(('MUSIC_' + f.__name__.upper(), 'anetchess-%s-%s.mid' % (f.__name__, hashlib.sha256(d).hexdigest()[:8]), d, n * 4 * 60000 // bpm))
    here = os.path.dirname(os.path.abspath(__file__))
    out = ['/* Generated by tools/make_music.py -- do not edit.  Original compositions',
           ' * for ANetCHESS (Standard MIDI Files, format 1). */', '#include "music.h"', '']
    for sym, name, data, ms in songs:
        out.append('static const unsigned char %s[%d] = {' % (sym, len(data)))
        for i in range(0, len(data), 16):
            out.append('    ' + ','.join('0x%02x' % b for b in data[i:i + 16]) + ',')
        out.append('};')
    out.append('')
    out.append('static const MusicTrack TRACKS[] = {')
    for sym, name, data, ms in songs:
        out.append('    { "%s", %s, sizeof %s, %d },' % (name, sym, sym, ms))
    out.append('};')
    out.append('')
    out.append('const MusicTrack *music_track(int track)')
    out.append('{')
    out.append('    if (track < 1 || track > (int)(sizeof TRACKS / sizeof TRACKS[0])) return 0;')
    out.append('    return &TRACKS[track - 1];')
    out.append('}')
    with open(os.path.join(here, '..', 'src', 'music_data.c'), 'w') as f:
        f.write('\n'.join(out) + '\n')
    if '--mid' in sys.argv:
        d = sys.argv[sys.argv.index('--mid') + 1]
        os.makedirs(d, exist_ok=True)
        for sym, name, data, ms in songs:
            open(os.path.join(d, name), 'wb').write(data)
    for sym, name, data, ms in songs:
        print(name, len(data), 'bytes', ms, 'ms')


if __name__ == '__main__':
    main()
