# InterBBS leaderboards

ANetCHESS can share scores with other BBSes through the **A-Net Score Hub**,
https://scores.a-net.online, the same hub the other A-Net games use. The
Leaders page then shows every BBS beside your own on three boards:

- **Career** - every point a player has won.
- **Best day** - the most points won in one day (UTC).
- **Daily Challenge** - today's three puzzles, the same on every BBS.

The door works fully without it.

## Points

| Result | Points |
|---|---|
| Beat the computer: Rookie / Easy / Medium / Hard / Expert / Master | 5 / 10 / 25 / 50 / 100 / 200 |
| Draw against the computer | half |
| Win a match against another caller | 40 |
| Draw a match | 15 each |
| Checkmate in a match before move 10 | 10 |
| Resignation or agreed draw before move 10 | 0 |
| Practice games, two players at one keyboard | 0 |

The Daily Challenge has its own board and doesn't add to these.

## Turn it on

From the door's folder, once:

    ./anetchess -hub enroll "Your BBS Name"        (Windows: anetchess.exe -hub enroll "Your BBS Name")

Use the same 1-20 character BBS name you use everywhere else. This registers
your BBS with the hub and saves a private credential in `hub/sync.json`
(Linux: readable only by you). Never publish or share that file.

- **Already enrolled with ANetCHESS 2.3?** Nothing to do.
- **Already enrolled for another A-Net game?** The hub won't enroll the same BBS
  name twice. Copy that game's `hub/sync.json` into ANetCHESS's `hub/` folder
  and change `"game"` to `"anetchess"`; the same identity works for every game.
- **Turn it off:** delete `hub/sync.json`. Nothing is sent without it.

## How scores travel

A finished game adds a line to `data/interbbs-outbox.tsv`, and
`anetchess -hub sync` runs in the background: it sends anything new, signed with
your credential, and downloads fresh boards. The same happens when a caller
enters or leaves the door or opens the Leaders page. A checkpoint
(`data/interbbs-sync.cursor`) only moves on once the hub has answered, so after
a dropped connection the next sync sends the rest, and nothing is counted twice.
A score the hub will never take is left out instead of holding up the others.
You can also run `anetchess -hub sync` from cron or the Windows Task Scheduler.

A Daily Challenge score counts for the day it reaches the hub. If the hub can't
be reached until after midnight UTC, that one is dropped.

**Requirements.** Linux and Raspberry Pi: `curl` (for HTTPS, using the system's
certificate store). FreeBSD: `pkg install curl`, and if you run the sync from
cron, make sure the crontab's `PATH` includes `/usr/local/bin`. macOS and
Windows: nothing extra (Windows 7 needs TLS 1.2 enabled and current root
certificates).

**Diagnostics:** `anetchess -hub sync` prints what happened; `anetchess -hub test`
only refreshes the boards (sends nothing). The result of the last background
sync is in `data/interbbs-sync.log`.

## Upgrading from 2.2 or earlier

Version 2.3 replaced the netmail InterBBS with the score hub. Remove any
`anetchess -ibbs` jobs from your mailer or cron. The files `ibbs.cfg`,
`ibbs_games.dat`, `ibbs_scores.dat` and `ibbs_mail.dat` can be deleted.
