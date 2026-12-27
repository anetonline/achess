#!/usr/bin/env python3
"""Calls the door over a socket, the way a BBS does, and plays it.

    tests/play.py anetchess       plain ANSI: the computer, a hang-up and going on,
                                  the daily, every page; two callers in a match;
                                  HD in every cell size, a screen mode without HD

HD is tested by answering the way SyncTERM 2.0 does.  Anything before the
program is run as a prefix: tests/play.py arch -x86_64 ./anetchess"""
import atexit, glob, os, re, select, shutil, socket, subprocess, sys, tempfile, time

APC, ST = b"\x1b_SyncTERM:", b"\x1b\\"


class Call:
    def __init__(self, cmd, hd=None, name="Tester", env=None):
        self.dir = tempfile.mkdtemp(prefix="chess-play-")
        self.cwd = self.dir
        if hd:                                        # and from a long path: OpenDoors has room for 59 characters
            self.cwd = os.path.join(self.dir, "a-folder-with-a-long-name-" * 3)
            os.mkdir(self.cwd)
        self.name = name
        self.hd, self.raw, self.new, self.held, self.files = hd, b"", b"", b"", set()
        lis = socket.create_server(("127.0.0.1", 0))
        self.s = socket.create_connection(lis.getsockname())
        door, _ = lis.accept()
        lis.close()
        with open(os.path.join(self.cwd, "door32.sys"), "w") as f:
            f.write("2\n%d\n38400\nTEST\n1\n%s\n%s\n100\n120\n1\n1\n" % (door.fileno(), name, name))
        self.p = subprocess.Popen(cmd + ["-D", "door32.sys"], cwd=self.cwd, pass_fds=(door.fileno(),),
                                  env=dict(os.environ, **(env or {})))
        door.close()

    def answer(self, d):
        """what SyncTERM 2.0 (or, without hd, a plain ANSI terminal) replies"""
        self.held += d
        out = b""
        while True:
            m = re.search(rb"\x1b\[([<>=?]?)([0-9;]*)([a-zA-Z])|\x1b_(.*?)\x1b\\", self.held, re.S)
            a = self.held.find(b"\x1b_")
            if a >= 0 and (not m or a < m.start()):
                self.held = self.held[a:]             # an APC still arriving
                break
            if not m:
                self.held = self.held[-40:]
                break
            pre, arg, end, apc = m.groups()
            self.held = self.held[m.end():]
            if end == b"n" and arg == b"6":
                out += b"\x1b[1;1R"
            elif end == b"n" and arg == b"5":
                out += b"\x1b[0n"
            elif not self.hd:
                continue
            elif end == b"c" and pre == b"":
                out += b"\x1b[=67;84;101;114;109;2;0c"
            elif end == b"c" and pre == b"<":
                out += b"\x1b[<0;1;2;3;4;6;7c"
            elif end == b"t" and arg == b"16":
                out += b"\x1b[6;%d;%dt" % (self.hd[1], self.hd[0])
            elif apc and apc.startswith(b"SyncTERM:"):
                part = apc.split(b";")
                if apc == b"SyncTERM:VER":
                    out += APC + b"VER;SyncTERM 2.0" + ST
                elif apc == b"SyncTERM:Q;JXL":
                    out += b"\x1b[=1;1-n"
                elif apc == b"SyncTERM:Q;midi":
                    out += b"\x1b[=7;102;1n"
                elif apc == b"SyncTERM:Q;libsndfile":
                    out += b"\x1b[=7;100;1n"
                elif part[0] == b"SyncTERM:C" and part[1] == b"L":
                    have = [n for n in self.files if n == part[2]]
                    out += APC + b"C;L\n" + b"".join(n + b"\tx\n" for n in have) + ST
                elif part[0] == b"SyncTERM:C" and part[1] == b"S":
                    self.files.add(part[2])
        if out:
            self.s.sendall(out)

    def until(self, want, secs, what):
        """read until want (a regex on the text, or a function) is there"""
        end = time.time() + secs
        while time.time() < end:
            if select.select([self.s], [], [], 0.1)[0]:
                try:
                    d = self.s.recv(65536)
                except OSError:
                    d = b""
                if not d:
                    self.fail("%s: the door hung up" % what)
                self.raw += d
                self.new += d
                self.answer(d)
            if want() if callable(want) else re.search(want, self.text()):
                print("  ok:", what, flush=True)
                return
        self.fail("%s: not within %d seconds" % (what, secs))

    def text(self):
        t = re.sub(rb"\x1b_.*?\x1b\\", b"", self.new, flags=re.S)
        return re.sub(r"\s+", " ", re.sub(rb"\x1b\[[0-9;?=<>]*[A-Za-z]", b" ", re.sub(rb"\x1b\[[0-9;]*m", b"", t)).decode("cp437"))

    def key(self, k):
        self.new = b""
        self.s.sendall(k)

    def fail(self, why):
        print("FAILED:", why, "| program:", self.p.poll(), "\n last text:", self.text()[-1500:], flush=True)
        self.p.kill()
        sys.exit(1)

    def hang_up(self):
        self.s.close()
        try:
            rc = self.p.wait(20)
        except subprocess.TimeoutExpired:
            self.fail("still running 20 seconds after the caller hung up")
        if rc < 0:
            self.fail("killed by signal %d after the caller hung up" % -rc)
        print("  ok: ends after a hang-up, exit code", rc, flush=True)
        shutil.rmtree(self.dir, ignore_errors=True)

    def enter(self):
        self.until("Alias|alias|Play the computer", 30, "the name question or the main menu")
        if "Play the computer" not in self.text():
            self.key(b"\r")
            self.until("Play the computer", 30, "the main menu")


cmd = sys.argv[1:]
if not cmd:
    sys.exit(__doc__)
home = tempfile.mkdtemp(prefix="chess-home-")          # the door keeps its data beside the program
atexit.register(shutil.rmtree, home, ignore_errors=True)
cmd[-1] = shutil.copy2(cmd[-1], home)
data = os.path.join(home, "data")
print(subprocess.run(cmd + ["--version"], check=True, capture_output=True, text=True).stdout.strip(), flush=True)

os.mkdir(os.path.join(home, "saves"))

print("plain ANSI")
c = Call(cmd)
c.enter()
for key, want in ((b"L", "THIS BBS.*Nobody yet"), (b"O", "Display"), (b"M", "No matches yet")):
    c.key(key)
    c.until(want, 10, want)
    c.key(b"q")
    c.until("Play the computer", 10, "back")
c.key(b"P")
c.until("How strong", 10, "a new game")
c.key(b"1W\r")
c.until("Computer .Rookie", 15, "the board")
time.sleep(1)
c.key(b"e2e5")
c.until("legal", 10, "an illegal move is refused")
c.key(b"e2e4")
c.until("e4.* 1? ?[a-hNO]", 30, "a move, and the computer's")
time.sleep(4)
if b"\x1b_" in c.raw:
    c.fail("sent SyncTERM codes to a plain terminal")
c.hang_up()
c = Call(cmd)
c.enter()
c.key(b"C")
c.until("e4", 15, "the game goes on after a hang-up")
time.sleep(1)
c.key(b"L")
c.until("Play the computer", 10, "back")
c.key(b"D")
c.until("Find the mate", 15, "the Daily Challenge")
c.key(b"L")
c.until("Play the computer", 10, "back")
c.key(b"q")
c.until("Thanks for playing", 10, "goodbye")
time.sleep(2)
if c.p.poll() is None:
    c.fail("still running after Quit")

print("two callers in a match")
a, b = Call(cmd, name="Alice"), Call(cmd, name="Bob")
a.enter()
b.enter()
a.key(b"M")
a.until("No matches yet", 10, "Alice's matches")
a.key(b"N")
a.until("Bob", 10, "Alice finds Bob")
a.key(b"b")
time.sleep(1)
a.key(b"\r")
a.until("Which side", 10, "Alice chooses a side")
a.key(b"W")
a.until("Bob is here now", 10, "the challenge is out")
b.until("challenges you", 20, "Bob is told")
b.key(b"M\r")
b.until("Alice challenges you", 10, "Bob looks at it")
b.key(b"A")
b.until("Their move", 15, "Bob is at the board")
a.until("Their move|Your move", 20, "Alice sees it is on")
a.key(b"\r")
a.until("Your move", 15, "Alice is at the board")
for who, other, move, san in ((a, b, b"f2f3", "f3"), (b, a, b"e7e5", "e5"), (a, b, b"g2g4", "g4")):
    time.sleep(1)
    other.new = b""
    who.key(move)
    other.until(san + ".*Your move|Your move.*" + san, 20, "%s's %s reaches %s" % (who.name, san, other.name))
time.sleep(1)
a.new = b""
b.key(b"d8h4")
b.until("You beat.*Alice", 15, "checkmate")
a.until("Bob.*wins", 20, "and Alice sees it")
a.hang_up()
b.hang_up()
if "Bob\t10 " not in open(os.path.join(home, "hub_points.dat")).read():
    sys.exit("FAILED: Bob's points were not recorded")
print("  ok: the points are in")

for cell in ((8, 16), (9, 16), (8, 14), (8, 8)):
    print("HD, %dx%d characters" % cell)
    c = Call(cmd, hd=cell, name="Hd%d%d" % cell)
    c.enter()
    c.until(lambda: re.search(rb"QueueMIDI;", c.raw), 30, "with music")
    c.key(b"P")
    c.until("How strong", 10, "a new game")
    c.key(b"1W\r")
    c.until(lambda: b"SyncTERM:P;" in c.new and "Computer (Rookie" in c.text(), 60, "the board in pictures")
    if b"LoadPBM" not in c.raw:
        c.fail("no mask sent: SyncTERM ignores a JXL's alpha")
    c.hang_up()
print("a screen mode without HD")
c = Call(cmd, hd=(16, 16), name="Big")
c.enter()
c.key(b"P\r")
c.until("Computer .Easy", 20, "the board")
if b"SyncTERM:P;" in c.raw:
    c.fail("sent HD pictures anyway")
c.hang_up()
print("all passed")
