# Installing ANetCHESS

## 1. Copy the files

Unpack the archive for your system into a folder of its own, for example
`/sbbs/xtrn/anetchess/` (Linux, FreeBSD, macOS) or `C:\sbbs\xtrn\anetchess\` (Windows).

| Archive | Use on |
|---|---|
| `anetchess_v3.0.3_linux-x64-static.tar.gz` | 64-bit Linux (any distribution - no libraries needed) |
| `anetchess_v3.0.3_linux-arm64-pi.tar.gz` | Raspberry Pi 3 or newer running 64-bit Raspberry Pi OS, other ARM64 Linux |
| `anetchess_v3.0.3_win64.zip` | 64-bit Windows |
| `anetchess_v3.0.3_win32.zip` | 32-bit Windows, or if the 64-bit one won't start |
| `anetchess_v3.0.3_freebsd-x64.tar.gz` | 64-bit FreeBSD 14 or newer (no libraries needed) |
| `anetchess_v3.0.3_macos.tar.gz` | macOS 11 or newer, Apple silicon or Intel |

On Linux, make sure the program is executable: `chmod +x anetchess`.

The macOS program isn't signed with an Apple developer certificate. If macOS
refuses to open it after a download, run this once in its folder:
`xattr -d com.apple.quarantine anetchess`.

The door is best started **in its own folder** (the "start-up directory").
It creates `data/` and `saves/` folders there; the BBS user the door
runs as needs write access to it.

## 2. Add it to your BBS

ANetCHESS reads a **DOOR32.SYS** drop file and talks to the caller's socket
through it. Pass the drop file with `-D`.

### Synchronet

**The quick way:** put the files in `xtrn/anetchess`, go to Synchronet's `exec`
directory and run (`./jsexec` on Linux and other Unix systems)

    jsexec install-xtrn.js ../xtrn/anetchess

or, as sysop while online, `;exec ?install-xtrn ../xtrn/anetchess`. It reads the
door's `install-xtrn.ini`, asks which section you want it in, and adds it with
the settings below. If ANetCHESS is already on your menu you don't need this:
just replace the program.

**By hand**, in SCFG > External Programs > Online Programs:

| Setting | Value |
|---|---|
| Name | `ANetCHESS` |
| Internal Code | `ACHESS` |
| Start-up Directory | `../xtrn/anetchess` |
| Command Line | `anetchess%. -D %f` |
| Multiple Concurrent Users | Yes |
| Native Executable/Script | Yes |
| BBS Drop File Type | DOOR32.SYS |
| Place Drop File In | Node Directory |

Synchronet turns `%.` into `.exe` on Windows and into nothing elsewhere.

Either way Synchronet runs a native door works: with the caller's socket
named in DOOR32.SYS, or with the door's standard input/output connected to
the caller (DOOR32.SYS then says comm type 0, handle -1, and ANetCHESS uses
stdio). Leave "Pause After Execution" off.

### Mystic

Menu command `D3` (DOOR32 door), data:
`/mystic/doors/anetchess/anetchess -D %Pdoor32.sys` (Windows: `anetchess.exe -D %Pdoor32.sys`)
with the door's folder as the working directory. On Linux some Mystic versions
only work with DOOR.SYS: use a `DD` command and `-D %Pdoor.sys` if DOOR32.SYS
gives a black screen.

### ENiGMA 1/2

```
anetchess: {
    module: abracadabra
    config: {
        name: ANetCHESS
        dropFileType: DOOR32
        cmd: /path/to/anetchess/anetchess
        args: [ "-D", "{dropFilePath}" ]
        cwd: /path/to/anetchess
        io: stdio
    }
}
```

It has to be `io: stdio`: with `io: socket`, callers see a blank screen.

### Other BBS software

Anything that writes DOOR32.SYS (or another drop file OpenDoors reads:
DOOR.SYS, DORINFO1.DEF, CHAIN.TXT, SFDOORS.DAT, ...) will work. Point `-D`
at the drop file. Some systems write DOOR32.SYS with comm type 2 and
handle -1 to mean "use standard input/output"; ANetCHESS recognizes that and
uses stdio instead of a socket.

## 3. Try it locally

    ./anetchess -L          (Windows: anetchess.exe -L)

starts a local session in your own terminal (an 80x24 or larger window).

## Several nodes

Nothing to set up. Every node shares the same folder, and callers on two nodes
can play each other live. Set "Multiple Concurrent Users" (or whatever your BBS
calls it) to Yes.

## Files

| File | What |
|---|---|
| `hub_points.dat` | points, wins, draws and losses of every player |
| `saves/` | each caller's game against the computer |
| `data/matches.dat` | matches between callers |
| `data/daily.dat` | the Daily Challenge |
| `data/names.dat` | alias or real name; delete a caller's line and they're asked again |
| `data/players/` | each caller's display, sound and mouse settings |
| `hub/sync.json` | your private InterBBS credential, if you use score sharing |

Back up the folder and you have everything.

## Upgrading from 2.x

Replace the program and the docs and keep everything else. Points, names, saved
games and matches in progress carry over by themselves; so does score sharing.
`local_games.dat` is read once and then renamed `local_games.dat.done`.

## Coming from the Synchronet JavaScript version

This program replaces it. Install it as a new door; scores and games of the
JavaScript version aren't carried over. The old files stay available in the
repository under the tag `js-final`.

## InterBBS leaderboards (optional)

    ./anetchess -hub enroll "Your BBS Name"     (Windows: anetchess.exe -hub enroll "Your BBS Name")

See [INTERBBS_SETUP.md](INTERBBS_SETUP.md).

## Requirements and notes

- Callers need an ANSI terminal of at least 80x24 with the CP437 character set.
- **HD** needs SyncTERM 1.10 or newer, or RGTerm, in an 80-column screen mode with
  8- or 9-pixel wide characters. Music needs SyncTERM 2.0 or RGTerm. Options says so when only the mode is wrong.
- Only what changes is sent, so a game is comfortable on a slow line.
- The caller's time limit is enforced by OpenDoors, and a caller who does
  nothing for ten minutes is sent back to the BBS. Every move is already saved.
