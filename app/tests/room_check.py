"""An FM-1 whose projects' sectors hold another firmware's data: nothing of it goes without asking, KEEP IT leaves it as it was,
ERASE IT makes room and saves. After run.sh"""
import random, subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent)); import projects as PJ
B = Path(__file__).resolve().parents[1] / "build"; R = B / "room"; R.mkdir(parents=True, exist_ok=True); H = B / "host/octo_host"; bad = 0
def run(name, text):
    (R / f"{name}.txt").write_text(text); r = subprocess.run([str(H), str(R / f"{name}.txt"), str(R)], capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr
def say(ok, what):
    global bad
    bad += not ok; print("ok  " if ok else "FAIL", what)
def differ(a, b): return {s for s in range(len(a) >> 12) if a[s << 12:(s + 1) << 12] != b[s << 12:(s + 1) << 12]}
run("blank", "wait 900\nflash_dump out:blank.bin\n"); random.seed(1)
full = bytearray((R / "blank.bin").read_bytes())
for s in range(0x97, 0xE0):
    if s not in (0xDC, 0xDD, 0x9E, 0xAA): full[s << 12:(s + 1) << 12] = random.randbytes(4096)
(R / "full.bin").write_bytes(full); a = bytes(full)
GO = "flash_load out:full.bin\nreboot\nwait 900\ntap w0\ntap SAVE\nwait 300\n".replace("tap w0", "tapkey w0\nwait 60") + "expect projview 3\ntap SAVE\nwait 200\nexpect projview 6\nshot ask.png\n"
rc, out = run("keep", GO + "tap SAVE\nwait 200\nexpect projview 0\nexpect unsaved 1\nshot keep.png\nflash_dump out:keep.bin\n")
say(rc == 0, "KEEP IT: " + out[-300:].strip().splitlines()[-1]); say(not differ(a, (R / "keep.bin").read_bytes()), "KEEP IT: every byte as it was")
rc, out = run("erase", GO + "turn K1 1\nwait 40\ntap SAVE\nwait 900\nexpect projview 0\nexpect unsaved 0\nexpect project 1\nshot erase.png\nflash_dump out:erase.bin\n"
              + "tapkey w3\nwait 60\ntap SAVE\nwait 200\nexpect projview 0\nexpect unsaved 0\nreboot\nwait 900\nexpect project 1\nexpect trig1.1 1\nexpect trig1.4 1\n")
say(rc == 0, "ERASE IT, saved, saved again and read after a restart" + ("" if rc == 0 else out[-700:]))
d = differ(a, (R / "erase.bin").read_bytes()); say(d and d <= set(PJ.AT) | {0x9E, 0xAA}, f"ERASE IT: only OCTO's own sectors ({len(d)} changed)")
# another fm1-base firmware's (PEAK keeps 0xCC..0xDB like this): the same header as OCTO's old clips, something else inside
import struct, zlib
def other(k):
    b = b"BNK1" + random.randbytes(3000); h = struct.pack("<IHHIII", 0x30583058, k % 10, k & 1, 9 + k, len(b), zlib.crc32(b)) + b"\xff" * 8
    return (h + struct.pack("<I", zlib.crc32(h))).ljust(256, b"\xff") + b.ljust(3840, b"\xff")
base = (R / "blank.bin").read_bytes(); some = bytearray(base); every = bytearray(base)
for k, s in enumerate(range(0xCC, 0xDC)): some[s << 12:(s + 1) << 12] = other(k)
for k, s in enumerate(PJ.AT): every[s << 12:(s + 1) << 12] = other(k)
(R / "some.bin").write_bytes(some); (R / "every.bin").write_bytes(every)
SAVES = "".join(f"tapkey w{i % 8}\nwait 60\ntap SAVE\nwait 200\nexpect unsaved 0\n" for i in range(1, 30))
rc, out = run("some", "flash_load out:some.bin\nreboot\nwait 900\ntapkey w0\nwait 60\ntap SAVE\nwait 300\ntap SAVE\nwait 400\nexpect projview 0\nexpect project 1\n" + SAVES + "flash_dump out:some2.bin\n")
d = differ(bytes(some), (R / "some2.bin").read_bytes()) & set(range(0xCC, 0xDC))
say(rc == 0 and not d, f"another fm1-base firmware's objects: thirty saves, none of them touched {sorted(map(hex, d)) or ''}" + ("" if rc == 0 else out[-500:]))
rc, out = run("every", GO.replace("full.bin", "every.bin") + "tap SAVE\nwait 200\nexpect projview 0\nexpect unsaved 1\nflash_dump out:every2.bin\n")
say(rc == 0 and not differ(bytes(every), (R / "every2.bin").read_bytes()), "in every sector: it asks, and KEEP IT leaves them" + ("" if rc == 0 else out[-500:]))
sys.exit(bad != 0)
