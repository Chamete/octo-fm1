"""Reads every clip of a connected FM-1 (OCTO), as it is in RAM and in its two saved copies from before there were projects,
and the sectors of the projects, writes them to a folder and says what they hold. Nothing is written to the FM-1. clip_dump.py FOLDER"""
import struct, sys, threading, time, zlib
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import projects as PJ
SIZE = 3776
ENG = "KICK SNARE CLAP HAT PERC BASS SUPER CHORD FM WAVE ACID".split()
def saved(d, size=SIZE):                 # a store sector's (seq, object) if it is whole
    if len(d) < 4096: return None
    m, typ, slot, seq, n, crc = struct.unpack_from("<IHHIII", d)
    if m != 0x30583058 or n != size or zlib.crc32(d[:28]) != struct.unpack_from("<I", d, 28)[0]: return None
    return (seq, d[256:256 + n]) if zlib.crc32(d[256:256 + n]) == crc else None
def newest(a, b, size=SIZE): return max((x for x in (saved(a, size), saved(b, size)) if x), key=lambda x: x[0], default=None)
def opened(c):                           # a saved clip as this OCTO opens it: format 2 gets the effects, all off (clip_v2)
    if c[4:6] != b"\2\0": return c
    c = bytearray(c); c[4] = 3; c[8:16] = bytes([4, 60, 60, 80, 0, 0, 0, 0])
    for t in range(8): c[64 + 40 * t + 24:64 + 40 * t + 28] = bytes(4)
    return bytes(c)
def one_tempo(r):                        # all with the first used one's, as this OCTO opens clips from before there were projects
    b = next((c for c in r if c[16] != 1), r[-1])[6:8]; return [c[:6] + b + c[8:] for c in r]
def same(ram, best):                     # is what is in RAM what a restart would bring back?
    if best is None: return ram[16] == 1                       # a free place, never saved
    return ram in (best[1], opened(best[1])) or (ram[16] == 1 and best[1][16] == 1)
SONG = 136
def song_same(ram, best): return ram[:SONG] == best[1] if best else ram[6] == 0    # never saved: no parts
def song_text(ram): return " ".join(f"{ram[8 + 2 * i] + 1}x{ram[9 + 2 * i]}" for i in range(ram[6])) or "no parts"
def show(c):
    print("   bpm", struct.unpack_from("<H", c, 6)[0], "space", list(c[8:12]), "mix", list(c[12:15]))
    for t in range(8):
        k = c[64 + 40 * t:]; st = [c[384 + 256 * t + 4 * s:][:4] for s in range(16)]
        print(f"   {t + 1} {ENG[k[0]] if k[0] < 11 else '?':5} {k[1]} level {k[2]:3}{' MUTED' if k[3] else ''} fx {list(k[24:28])} "
              + "".join("o" if s[3] & 1 else "-" if s[3] & 16 else "." for s in st))
class Fm1:
    def __init__(self):
        import mido
        sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "base/tools"))
        import fm1ports
        self.mido = mido; self.i, self.o, _ = fm1ports.connect(None, mido=mido)
    def close(self):                     # CoreMIDI has hung here once (2026-12-27): everything is read by then, so it is not waited for
        t = threading.Thread(target=lambda: (self.i.close(), self.o.close()), daemon=True); t.start(); t.join(5)
    def page(self, head, tries=4):
        head = [0x7D, 0x4F, 0x43] + head
        for _ in range(tries):
            self.o.send(self.mido.Message("sysex", data=head)); t = time.time()
            while time.time() - t < .5:
                m = self.i.poll()
                if m is None: time.sleep(.001)
                elif m.type == "sysex" and list(m.data[:len(head)]) == head and len(m.data) == len(head) + 512:
                    g = m.data[len(head):]; return bytes(g[k] << 4 | g[k + 1] for k in range(0, 512, 2))
        return None
    def read(self, head, blank_ok=False):    # 16 pages; a sector with no record in it: only its first
        d = b""
        for pg in range(16):
            p = self.page(head + [pg])
            if p is None: sys.exit(f"STOPPED: the FM-1 did not answer ({head} page {pg})")
            d += p
            if blank_ok and pg == 0 and p[:4] not in (b"X0X0", b"OPRJ"): return p
        return d
    def clips(self):                         # [(ram, copy A, copy B)] by clip; one from an OCTO that has only one
        if self.page([2, 0, 0, 0], 2) is None:
            return [(self.read([1, 3])[:SIZE], self.read([1, 0]), self.read([1, 1]))]
        return [(self.read([2, c, 0])[:SIZE], self.read([2, c, 1], True), self.read([2, c, 2], True)) for c in range(16)]
    def song(self):                          # (ram, copy A, copy B), or None from an OCTO without songs
        if self.page([3, 0, 0], 2) is None: return None
        return self.read([3, 0])[:SONG], self.read([3, 1], True), self.read([3, 2], True)
    def projects(self):                      # (the open one's number, is there anything to save, the 34 sectors), or None
        s = self.page([5, 0], 2)
        if s is None: return None
        return s[0], s[1], [self.read([4, k], True) for k in range(s[2])]
def dump(folder):
    folder = Path(folder); folder.mkdir(parents=True, exist_ok=True); f = Fm1(); r = f.clips(); song = f.song(); pj = f.projects(); f.close()
    for n, x in enumerate(r, 1):
        for name, d in zip(("ram", "flash-a", "flash-b"), x): (folder / f"clip{n:02}-{name}.bin").write_bytes(d)
    for name, d in zip(("ram", "flash-a", "flash-b"), song or ()): (folder / f"song-{name}.bin").write_bytes(d)
    for k, d in enumerate(pj[2] if pj else ()): (folder / f"sector-{PJ.AT[k]:02X}.bin").write_bytes(d)
    return r, song, pj
if __name__ == "__main__":
    clips, song, pj = dump(sys.argv[1])
    if pj: print("projects:", PJ.text(PJ.projects(pj[2]), pj[0]), "| something to save" if pj[1] else "")
    if pj and pj[0]:                         # the old copies say nothing any more
        for n, (ram, *_) in enumerate(clips, 1): ram[16] or (print(f"clip {n}"), show(ram))
        sys.exit()
    if song: print("song:", song_text(song[0]), "|", "saved" if song_same(song[0], newest(*song[1:], SONG)) else "NOT SAVED")
    for n, (ram, a, b) in enumerate(clips, 1):
        best = newest(a, b)
        if ram[16] == 1 and best is None: print(f"clip {n}: free"); continue
        print(f"clip {n}: {'free' if ram[16] else 'in use'}, save {best[0] if best else 'none'}, {'saved' if same(ram, best) else 'NOT SAVED'}")
        if not ram[16]: show(ram)
