"""Installs OCTO on the connected FM-1, only if what it plays is safely saved: the clips and the song in RAM must be those of
the project that is open (or, from before there were projects, their newest good copies in the flash). Copies them and every
project to ~/FM-1-backup first and compares them again afterwards.
install.py [--check] [PACKAGE.fwsc] (--check: only the comparison and the copy, nothing is installed)"""
import subprocess, sys, time
from pathlib import Path
R = Path(__file__).resolve().parents[1]; sys.path.insert(0, str(R / "app/tests"))
import projects as PJ
from clip_dump import SONG, dump, newest, one_tempo, opened, same, song_same, song_text
PKG = next((Path(x).resolve() for x in sys.argv[1:] if x.endswith(".fwsc")), R / "app/build/octo.fwsc")
def take(tag):
    d = Path.home() / "FM-1-backup" / f"clip-{time.strftime('%Y%m%d-%H%M%S')}-{tag}"
    r, song, pj = dump(d)
    print("copied to", d.name, f"({len(r)} clips read)"); return r, song, pj
def differ(before, song, pj):            # what a restart would not bring back
    if pj and pj[0]:
        p = PJ.projects(pj[2]).get(pj[0])
        if not p: return ["the open project"]
        return [f"clip {n}" for n, (x, c) in enumerate(zip(before, p["clips"]), 1) if x[0] not in (c, opened(c))] + (["song"] if song[0] != p["song"] else [])
    old = [newest(a, b) for _, a, b in before]
    if pj:                               # (this OCTO gave them all one tempo as it opened them)
        t = iter(one_tempo([opened(x[1]) for x in old if x])) if any(old) else iter(()); old = [x and (x[0], next(t)) for x in old]
    bad = [f"clip {n}" for n, (x, best) in enumerate(zip(before, old), 1) if not same(x[0], best)]
    return bad + (["song"] if song and not song_same(song[0], newest(*song[1:], SONG)) else [])
before, song, pj = take("before")
bad = differ(before, song, pj)
if bad:
    sys.exit(f"STOPPED: not saved: {', '.join(bad)}. Press SAVE on the FM-1 and run this again. Nothing was installed.")
print("in use and saved: clip", ", ".join(str(n) for n, x in enumerate(before, 1) if x[0][16] != 1))
if song: print("song:", song_text(song[0]))
if pj: print("projects:", PJ.text(PJ.projects(pj[2]), pj[0]))
if "--check" in sys.argv: sys.exit(0)
r = subprocess.run([sys.executable, R / "base/tools/fm1_install.py", PKG, "--yes"], capture_output=True, text=True)
print(r.stdout.replace("\r", "\n").strip().splitlines()[-1] if r.stdout else r.stderr[-300:])
if r.returncode: sys.exit(r.returncode)
time.sleep(6); after, song2, pj2 = take("after")
diff = [n for n, (x, y) in enumerate(zip(one_tempo([opened(x[0]) for x in before]), after), 1) if y[0] != x and not (x[16] == y[0][16] == 1)]
new = [n for n, y in enumerate(after[len(before):], len(before) + 1) if y[0][16] != 1]
if song and (not song2 or song2[0] != song[0]): sys.exit("THE SONG CHANGED: compare the two folders")
if diff or new: sys.exit(f"THE CLIPS CHANGED: {diff + new}: compare the two folders")
if pj and (not pj2 or pj2[2] != pj[2] or pj2[0] != pj[0]): sys.exit("THE PROJECTS CHANGED: compare the two folders")
print("the clips and the song are the same after installing" + (", and the projects" if pj else ""))
