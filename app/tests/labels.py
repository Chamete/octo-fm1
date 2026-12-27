"""No label or value of a sound may be wider than its column on the screen."""
import re, sys
from pathlib import Path
from PIL import ImageFont
H = Path(__file__).resolve().parents[1]
f = ImageFont.truetype(str(H.parent / "base/assets/fonts/BarlowSemiCondensed-SemiBold.ttf"), 18)
big = ImageFont.truetype(str(H.parent / "base/assets/fonts/BarlowSemiCondensed-Bold.ttf"), 36)
s = (H / "engine.c").read_text(); fx = (H / "fx.c").read_text(); bad = 0
lab = set(re.findall(r'K\("(\w+)"\)', s)) | {"MODE", "GATE", "UP+DN", "DOWN", "RATE", "SHAPE", "DEPTH", "DEST", "ATK", "PITCH", "VOL", "PAN", "4 BAR", "1/16T", "RAND", "RAMP", "PART", "CLIP", "TIMES", "CLEAR", "BPM", "SWING", "STEPS", "ALL", "RATIO", "CHORD", "NOTE", "OCT", "STYLE", "TIME", "SLIDE", "ACC", "A+S", "DOWN", "MID", "FILTER", "TIME", "LP 63", "HP 63", "SRC", "AMT", "REL", "THRES", "1.5:1", "12:1", "INF", "1000", "-60"} | set(re.findall(r'FXK\("(\w+)"\)', fx))
vals = [v for l in re.findall(r"_NAME\[N\w+\] = \{([^}]*)\}", s + fx) for v in re.findall(r'"([^"]+)"', l)]
assert len(lab) > 20 and len(vals) == 54, (len(lab), len(vals))
for w in sorted(lab) + vals:
    if f.getlength(w) > 53: print("FAIL too wide:", w, f.getlength(w)); bad = 1
st = (H / "settings.c").read_text(); names = dict(re.findall(r"(\w+_NAME)\[\d\] = \{([^}]*)\}", st)); rows = re.findall(r'\[SET_\w+\] = \{"(\w+)", (\w+)', st); ws = []
for a, b in rows:
    v = re.findall(r'"([^"]+)"', names.get(b, '"127"')); ws.append((f.getlength(a), max(map(f.getlength, v)))); n_set = len(rows)
for i in range(n_set - 1):                         # neighbours, 56 px apart, over 2 px between them
    if rows[i + 1][0] not in ('CLICK', 'IN') and max((ws[i][k] + ws[i + 1][k]) / 2 for k in (0, 1)) >= 54: print("FAIL too close:", rows[i][0], rows[i + 1][0], ws[i], ws[i + 1]); bad = 1
assert n_set == 11
pu = (H / "punch_ui.c").read_text(); pn = re.findall(r'"([^"]+)"', re.search(r"PUNCH_NAME\[NPUNCH\] = \{([^}]*)\}", pu)[1]); assert len(pn) == 11
for w in pn:
    if f.getlength(w) > 72: print("FAIL too wide:", w, f.getlength(w)); bad = 1
print("labels:", len(lab) + len(vals), "checked"); sys.exit(bad)
