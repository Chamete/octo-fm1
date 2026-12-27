"""Projects against a flash image as a real one: the clips from before open, are saved under a name, come back; a save cut short
leaves the one before; full memory is said; a recording FM-1 can save; and no sector that is not theirs changes.
projects_check.py [FULL_FLASH CLIP_FOLDER]: with somebody's own (default: made here)."""
import random, struct, subprocess, sys, zlib
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import projects as PJ
from clip_dump import newest, one_tempo, opened, SONG
R = Path(__file__).resolve().parents[2]; O = R / "app/build/projects"; O.mkdir(parents=True, exist_ok=True)
HOST = R / "app/build/host/octo_host"; OLD = [0xFC, 0xC8, 0xCA, 0xCC, 0xCE, 0xD0, 0xD2, 0xD4, 0xA0, 0xA2, 0xA4, 0xA6, 0xA8, 0x98, 0x9A, 0x9C, 0xDA]
MINE = set(PJ.AT) | {0x9E, 0xAA}         # and the settings
# (0xFC and 0xFD: the simulator writes its store out its own way; the device refuses to erase them)
rnd = random.Random(5); fails = 0
def ok(what, good):
    global fails; fails += not good; print("ok  " if good else "FAIL", what)
def run(name, image, script):
    (O / "in.bin").write_bytes(image); t = O / f"{name}.txt"; t.write_text("flash_load out:in.bin\nreboot\nwait 900\n" + script + "\nflash_dump out:end.bin\n")
    r = subprocess.run([HOST, t, O], capture_output=True, text=True, timeout=120); (O / f"{name}.log").write_text(r.stdout + r.stderr)
    bad = [x for x in r.stdout.splitlines() if "FAIL" in x or x.startswith("line")]
    ok(f"{name}: script{' ' + '; '.join(bad) if bad else ''}", r.returncode == 0)
    return (O / "end.bin").read_bytes()
def sec(d, a): return d[a << 12:(a + 1) << 12]
def pj(d): return PJ.projects([sec(d, a) for a in PJ.AT])
def others(name, a, b):
    ch = [hex(s) for s in range(0x93, 0xFF) if s not in MINE and s not in (0xFC, 0xFD) and not 0xE0 <= s < 0xE5 and sec(a, s) != sec(b, s)]
    ok(f"{name}: no other sector changed {ch or ''}", not ch)
def obj(typ, seq, d, copy=0):
    h = struct.pack("<IHHIII", 0x30583058, typ, copy, seq, len(d), zlib.crc32(d)) + b"\xff" * 8
    return (h + struct.pack("<I", zlib.crc32(h))).ljust(256, b"\xff") + d.ljust(3840, b"\xff")
mine = len(sys.argv) > 2
if mine:
    img = bytearray(Path(sys.argv[1]).read_bytes()); f = Path(sys.argv[2])
    for k, a in enumerate(OLD):
        for c in range(2):
            d = (f / (f"clip{k + 1:02}-flash-{'ab'[c]}.bin" if k < 16 else f"song-flash-{'ab'[c]}.bin")).read_bytes()
            img[(a + c) << 12:(a + c + 1) << 12] = d if len(d) == 4096 else b"\xff" * 4096
else:                                    # the first script's clip, in every place, with a figure of its own in each
    blank = run("make", b"\xff" * 0x100000, "tapkey w0\ntapkey w4\nwait 40\ntap SAVE\nwait 60\ntap SAVE\nwait 60"); c0 = pj(blank)[1]["clips"][0]
    img = bytearray(b"\xff" * 0x100000)
    for a in range(0x93, 0xFF):
        if a not in PJ.AT and not 0xE0 <= a < 0xE5 and a not in (0x9E, 0xAA, 0xDC, 0xDD, 0xFC, 0xFD): img[a << 12:(a + 1) << 12] = rnd.randbytes(4096)
    for k in range(10):
        d = bytearray(c0); d[6] = 90 + k
        for c in range(2):
            d[8 + 1] = 40 + c; img[(OLD[k] + c) << 12:(OLD[k] + c + 1) << 12] = obj(k + 1 if k else 0, 5 + c, bytes(d), c)
    s = struct.pack("<IHBB", 0x474E534F, 1, 3, 0) + bytes([0, 2, 1, 1, 9, 4]) + bytes(122); img[0xDA << 12:0xDB << 12] = obj(17, 3, s)
img = bytes(img)
want = [newest(sec(img, a), sec(img, a + 1)) for a in OLD[:16]]; song = newest(sec(img, 0xDA), sec(img, 0xDB), SONG)
NAME = "tap SAVE\nwait 60\nexpect projview 3\ntap SAVE\nwait 60\n"
# the clips from before: open, and nothing written until they are saved
e = run("open", img, "expect project 0\nexpect unsaved 1\nexpect projects 0"); ok("open: nothing written at boot", e[0x93000:0xFC000] == img[0x93000:0xFC000])
e = run("first", img, NAME + "expect project 1\nexpect unsaved 0\nreboot\nwait 900\nexpect project 1\nexpect unsaved 0"); others("first", img, e); p = pj(e)
ok(f"first: {PJ.text(p)}", len(p) == 1)
u = iter(one_tempo([opened(w[1]) for w in want if w])); ok("first: the clips are the ones from before", all(c == next(u) if w else c[16] == 1 for c, w in zip(p[1]["clips"], want)))
ok("first: and the song", not song or p[1]["song"] == song[1]); ok("first: the old copies are there still", all(sec(e, a + c) == sec(img, a + c) for a in OLD[1:] for c in range(2)))
one = e
# and as the computer reads it (link.c)
k = next(k for k, x in enumerate(PJ.AT) if sec(one, x)[:4] == b"OPRJ"); log = O / "sx.bin"; log.unlink(missing_ok=True)
run("link", one, "sysex_log out:sx.bin\nsysex F0 7D 4F 43 05 00 F7\nwait 20\n" + "".join(f"sysex F0 7D 4F 43 04 {k:02X} {g:02X} F7\nwait 20\n" for g in range(16)))
fr = [x for x in log.read_bytes().split(b"\xf0") if x[:3] == b"\x7d\x4f\x43"]; by = lambda x: bytes(x[i] << 4 | x[i + 1] for i in range(0, 512, 2))
ok("link: the state", len(fr) == 17 and by(fr[0][5:])[:3] == bytes([1, 0, 34])); ok("link: a sector", b"".join(by(x[6:]) for x in fr[1:]) == sec(one, PJ.AT[k]))
# saved again: cut short at every place, the one before stays
e = run("again", one, "tap SEQ\ntap SEQ\nwait 20\ntapkey w15\nwait 40\ntap SAVE\nwait 60\nexpect unsaved 0"); others("again", one, e); q = pj(e); ok("again: newer", q[1]["seq"] > p[1]["seq"])
new = [a for a in PJ.AT if sec(e, a) != sec(one, a)]; ok("again: other sectors than the ones it replaces", all(sec(one, a)[:4] != b"OPRJ" for a in new))
for k, (lo, hi) in enumerate([(0, 256), (0, 2048), (256, 512), (1, 64)]):
    d = bytearray(e); a = new[-1] << 12; d[a + lo:a + hi] = b"\xff" * (hi - lo) if k < 2 else bytes(x & 0x55 for x in d[a + lo:a + hi])
    x = run(f"torn{k}", bytes(d), f"expect project 1\nexpect projects 1\nexpect unsaved 0\ntap SAVE\nwait 60\nexpect project 1\nreboot\nwait 900\nexpect project 1"); others(f"torn{k}", bytes(d), x)
    ok(f"torn{k}: the one before, then a new one", pj(bytes(d))[1]["seq"] == p[1]["seq"] and pj(x)[1]["clips"] == p[1]["clips"])
# every project deleted, another begun and saved: the ones from before are in LOAD still, open whole, and can be deleted
HOLD = "press SAVE\nwait 560\nrelease SAVE\nwait 20\n"; DEL = "turn K4 24 10\nwait 300\nturn SELECT 1\nwait 30\ntap SAVE\nwait 60\n"
e = run("gone", one, HOLD + "expect oldset 1\ntap SAVE\nwait 40\n" + DEL + "expect projects 0\nexpect projview 2\nshot gone.png\ntap SEQ\nwait 20\n" + HOLD + "turn K1 2\nwait 30\ntap SAVE\nwait 40\nturn SELECT 1\nwait 30\ntap SAVE\nwait 100\nexpect full2 0\ntapkey w3\nwait 40\n" + NAME + "expect project 1\nreboot\nwait 900\nexpect project 1\nexpect full2 0\n"
    + HOLD + "tap SAVE\nwait 40\nturn SELECT 1\nwait 30\nshot oldset.png\ntap SAVE\nwait 100\nexpect project 0\nexpect unsaved 1\nexpect full2 1\nwait 900\ntap SAVE\nwait 60\ntap SAVE\nwait 60\nexpect projects 2"); others("gone", one, e); x = pj(e)
ok(f"gone: {PJ.text(x)}: the clips and the song from before", x[2]["clips"] == p[1]["clips"] and x[2]["song"] == p[1]["song"])
g = run("oldgone", e, HOLD + "tap SAVE\nwait 40\nturn SELECT 2\nwait 30\nexpect projsel 2\n" + DEL + "expect oldset 0\nexpect projects 2\nreboot\nwait 900\nexpect project 2"); others("oldgone", e, g)
ok("oldgone: the projects are whole", pj(g) == x)
# as many as fit, then FULL is said and every one is whole; the open one can be saved still
AS = "".join(f"press SAVE\nwait 560\nrelease SAVE\nwait 20\nturn K1 1\nwait 20\ntap SAVE\nwait 30\nturn K1 1\nwait 20\ntap SAVE\nwait 60\n" for i in range(40))
e = run("full", one, AS + "shot full.png\ntap SEQ\nwait 40\nexpect projview 0\ntap SAVE\nwait 60\nexpect unsaved 0"); others("full", one, e); q = pj(e); ok(f"full: {len(q)} projects, all whole", len(q) >= 25)
ok("full: each with the clips", all(x["clips"] == p[1]["clips"] for x in q.values()))
# the worst: sixteen clips of noise that a clip may hold
def noise():
    c = bytearray(p[1]["clips"][0]); c[16] = 0
    for i in range(512): c[384 + 4 * i:388 + 4 * i] = bytes([rnd.randrange(128), rnd.randrange(128), 1, rnd.randrange(256) & 0xFD])
    for i in range(448): c[2432 + 3 * i:2435 + 3 * i] = bytes([0x80 | rnd.randrange(8) << 4 | rnd.randrange(3), rnd.randrange(64), rnd.randrange(128)])
    return bytes(c)
def noisy(n):
    d = bytearray(b"\xff" * 0x100000)
    for k in range(n): d[OLD[k] << 12:(OLD[k] + 1) << 12] = obj(k + 1 if k else 0, 1, noise())
    return bytes(d)
w = noisy(8); e = run("noise8", w, NAME + "expect project 1\nreboot\nwait 900\nexpect project 1\ntap SAVE\nwait 60\nexpect unsaved 0"); q = pj(e)
ok(f"noise8: {PJ.text(q)}", q and [c for c in q[1]["clips"][:8]] == [newest(sec(w, a), sec(w, a + 1))[1] for a in OLD[:8]])
w = noisy(16); e = run("noise16", w, NAME + "expect project 1\nwait 900\ntap SAVE\nwait 60\nexpect unsaved 0\nreboot\nwait 900\nexpect project 1"); q = pj(e)
ok(f"noise16: saved twice: {PJ.text(q)}", q and q[1]["seq"] == 2 and q[1]["clips"] == [newest(sec(w, a), sec(w, a + 1))[1] for a in OLD[:16]])
AS2 = AS.split("tap SAVE\nwait 60\n")[0] + "tap SAVE\nwait 60\n"
x = run("noisefull", e, AS2 + "shot full2.png\nexpect project 1\nexpect projects 1\nreboot\nwait 900\nexpect project 1"); ok("noisefull: a second one that long: FULL, and the first whole", pj(x)[1]["clips"] == q[1]["clips"])
print("projects_check:", fails, "failed"); sys.exit(fails != 0)
