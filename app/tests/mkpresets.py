"""Writes presets.txt: every preset of every engine alone, at the same level (run.sh calls it; levels.py reads the sounds)."""
import re
from pathlib import Path
H = Path(__file__).resolve().parent
s = (H.parent / "engine.c").read_text()
out = ["# made by mkpresets.py", "wait 900"]
names = re.findall(r'^    \{"(\w+)", \{(?:K|\{)', s, re.M)
for e, n in enumerate(names):
    ps = re.findall(r'\{"([^"]+)",\s+\{[\d, ]+\}\}', re.search(rf"P_{n}\[\].*?\n\}};", s, re.S)[0])
    note = {"BASS": "24", "CHORD": "30"}.get(n, "3C")
    if e: out += ["turn ALGO 1", "wait 30"]
    out += [f"expect engine {e}"]
    for i, p in enumerate(ps):
        if i: out += ["turn PRESET 1", "wait 30"]
        out += [f"expect preset {i}", f"wav {e}{i}-{n}-{p.replace(' ', '_')}.wav", f"midi 90 {note} 64", "wait 500",
                f"midi 80 {note} 00", "wait 900", "wavstop"]
(H / "presets.txt").write_text("\n".join(out) + "\n")

# extremes.txt: every engine with its parameters hard over, on low and high notes: always sound, never a runaway
out = ["# made by mkpresets.py", "wait 900"]
for e, n in enumerate(names):
    if e: out += ["turn ALGO 1", "wait 30"]
    out += [f"expect engine {e}", f"wav {e}.wav"]
    for pat in (0b11111111, 0b00000010, 0b10101010, 0b01010111, 0b11001111):
        dec = 1 if n in names[:5] else 3
        out += ["tap EDIT", "wait 20", "tap SEQ", "wait 20"]
        for page in (0, 1):
            out += ["tap EDIT", "wait 20"]
            for i in range(4):
                hi = pat >> (page * 4 + i) & 1 or page * 4 + i == dec
                out += [f"spin K{i + 1} {300 if hi else -300}", "wait 10"]
        for note in ("18", "3C", "6C"):
            out += [f"midi 90 {note} 7F", "wait 120", f"midi 80 {note} 00", "wait 20"]
    out += ["wavstop", "expect peak_db_min -30", "expect peak_db_max 0"]
(H / "extremes.txt").write_text("\n".join(out) + "\n")
