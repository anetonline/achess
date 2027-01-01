# ANetCHESS 3.0

**Chess for BBS systems** - by StingRay, A-Net Online BBS

![ANetCHESS](docs/images/title.png)


| | |
|---|---|
| ![The board in HD](docs/images/board.png) | ![256 colors](docs/images/board-256.png) |
| The board in HD (SyncTERM 1.10+, RGTerm) | The same game in 256 colors |
| ![The Daily Challenge](docs/images/daily.png) | ![Leaders](docs/images/leaders.png) |
| The Daily Challenge | Your BBS beside all the others |

- **Six computer players**, from Rookie to Master, with hints and take-backs in
  practice games.
- **Matches between callers:** live between two nodes, or a move at a time over
  days. Same match, either way.
- **Daily Challenge:** three quick checkmates, the same on every BBS.
- **InterBBS leaderboards** through the A-Net Score Hub: career, best day, and
  today's challenge.
- **All the rules**, draws included, checked against another chess program over
  2.9 million positions.
- **HD board, music and sounds** in SyncTERM and RGTerm (HD from
  SyncTERM 1.10, music from 2.0); 24-bit, 256 and 16 colors
  everywhere else.
- Mouse, arrows, or typed moves (`e2e4`, `Nf3`, `O-O`). Legal moves are shown.
- **Every move is saved.** A dropped call loses nothing.
- One program, nothing else to install. Windows 32- and 64-bit, Linux x86-64,
  Raspberry Pi (ARM64), FreeBSD and macOS. DOOR32.SYS and every other drop file
  [OpenDoors](https://github.com/RealDeuce/OpenDoors) understands.

## Installing

Get the file for your system from the
[releases](https://github.com/anetonline/achess/releases), unpack it into a
folder of its own, and point your BBS at it:

    anetchess -D path/to/door32.sys
    anetchess -L                             try it in your own terminal
    anetchess -hub enroll "Your BBS Name"    join the InterBBS leaderboards (optional)

| Document | For |
|---|---|
| [docs/INSTALLATION.md](docs/INSTALLATION.md) | Sysops: Synchronet, Mystic, ENiGMA and others; upgrading |
| [docs/INTERBBS_SETUP.md](docs/INTERBBS_SETUP.md) | Sysops: sharing scores, and what everything is worth |
| [docs/PLAYING.md](docs/PLAYING.md) | Players |
| [docs/BUILDING.md](docs/BUILDING.md) | Building from source |

**Upgrading from 2.x:** replace the program. Points, saved games and matches in
progress carry over.

**The JavaScript version** for Synchronet that used to live here is retired. Its
last state is under the tag `js-final`.

## What's new in 3.0.3

- HD now works in SyncTERM 1.10a and in RGTerm too, not only in SyncTERM 2.0.
- Fixes for a player who is on two nodes at once: the newest call carries on, and the
  older one says so and stops. Nobody gets locked out.
- On a slow line a caller no longer misses out on HD, sound and music because the
  terminal's answer came late.

## What's new in 3.0.2

- **Faster:** each screen update goes out at once, instead of waiting for the caller's
  computer to confirm the one before.
- **Windows:** faster for callers. The game no longer draws everything a second time
  in the window on the BBS computer, so that window stays blank during a call.
- If the BBS gave the caller's speed as 0 in DOOR32.SYS, the game ran on the BBS
  computer's own screen and the caller saw nothing. It now goes to the caller.

## What's new in 3.0.1

- **Synchronet sysops can install it with one command**: the package now has an
  `install-xtrn.ini`. See [the install guide](docs/INSTALLATION.md). Thanks to Rob Swindell for
  suggesting it.

## What's new in 3.0

- New HD, 24-bit and 256-color boards, music, sounds and mouse.
- A new computer player with six levels (there were three).
- Matches are live when both players are on, with chat, draw offers, and a way
  out when the other player never comes back.
- The Daily Challenge, and its InterBBS board.
- Games are saved after every move, not only when you ask.
- You choose what a pawn becomes; it was always a queen.
- Draws by repetition, fifty moves and too few men are recognized everywhere.

Fixed:

- Two nodes could erase each other's match moves.
- A checkmate in a match only counted once the loser looked at it.
- A match could be started against a name that didn't exist.
- One score refused by the hub held up all the scores behind it.

Never commit `hub/sync.json`, player data or `data/`.

## License

ANetCHESS is released under the MIT license, copyright (c) 2026 Jerry Reed
(StingRay): see [LICENSE](LICENSE). OpenDoors is under the GNU LGPL 2.1, and
parts of the rules came from chess.js (BSD): see [THIRD-PARTY.txt](THIRD-PARTY.txt).
All art, music and sounds were made for this game.
