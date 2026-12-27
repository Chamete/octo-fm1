"""The sounds of extremes.txt and demo.txt: no clipping, no offset, no hole. After run.sh."""
import sys, wave
from pathlib import Path
import numpy as np
B = Path(__file__).resolve().parents[1] / "build"; bad = 0
def load(p):
    w = wave.open(str(p)); n = w.getsampwidth(); d = np.frombuffer(w.readframes(w.getnframes()), "u1").reshape(-1, n)
    x = np.zeros(len(d))
    for i in range(n): x += d[:, i].astype(float) * 256.0**i
    return (np.where(x >= 256.0**n / 2, x - 256.0**n, x) / (256.0**n / 2)).reshape(-1, w.getnchannels())
def say(ok, *a):
    global bad
    bad |= not ok; print("ok  " if ok else "FAIL", *a)
for p in sorted((B / "extremes").glob("*.wav")) + [B / "demo/demo.wav"]:
    x = load(p); pk, dc, rms = np.abs(x).max(), x.mean(), x.std()
    say(pk < .999 and abs(dc) < .02 and rms > .003, p.name, f"peak {pk:.3f} offset {dc:+.4f} rms {rms:.3f}")
# audio.txt: step 2 begins 125 ms after step 1. b: BASS, a: ACID
A = {}
for p in sorted((B / "audio").glob("*.wav")):
    x = load(p).mean(1); A[p.stem] = x[int(np.argmax(np.abs(x) > .002)):]
S = 5512; ms = lambda v: int(v * 44.1); rms = lambda x: float(np.sqrt((x ** 2).mean()))
def pitch(x, lo=50, hi=180):                      # by autocorrelation
    x = x - x.mean(); c = np.correlate(x, x, "full")[len(x) - 1:]; a, b = 44100 // hi, 44100 // lo
    return 44100 / (a + int(np.argmax(c[a:b])))
lvl = lambda k, a, b: rms(A[k][S + ms(a):S + ms(b)])
bright = lambda x: float((np.diff(x) ** 2).sum() / (x ** 2).sum())
for e in "ba":
    q = lvl(e + "accent", 5, 65) / lvl(e + "plain", 5, 65); say(1.2 < q < 2.6, f"{e} ACCENT: {q:.2f} times the level")
    q = bright(A[e + "accent"][S:S + ms(60)]) / bright(A[e + "plain"][S:S + ms(60)]); say(q > 1.1, f"{e} ACCENT: {q:.2f} times as bright")
    q = lvl(e + "tie", 300, 340) / (lvl(e + "one", 300, 340) + 1e-6); say(q > 1.6, f"{e} three ties: {q:.1f} times the level of a single note after 425 ms")
    P = {k: [pitch(A[e + k][S + ms(t):S + ms(t + 40)], 50, 180) for t in (0, 30, 60)] for k in ("jump", "slide")}
    say(P["slide"][1] < P["jump"][1] * .97, f"{e} SLIDE, Hz at 0 30 60 ms:", *(f"{k} " + " ".join(f"{v:.0f}" for v in P[k]) for k in P))
q = lvl("kickacc", 5, 80) / lvl("kick", 5, 80); say(1.3 < q < 2, f"ACCENT on a kick: {q:.2f} times the level")
on = lambda k, a, b: rms(A[k][ms(a):ms(b)]) / rms(A[k][ms(5):ms(60)])
say(on("aone", 95, 120) < .03, f"ACID: a note is over before the next step: {on('aone', 95, 120):.3f}")
say(on("aslide", 95, 120) > .2, f"ACID: a sliding one is not: {on('aslide', 95, 120):.2f}")
say(on("atie", 440, 460) > .1 and on("atie", 485, 499) < .03, f"ACID: three ties end in the fourth step: {on('atie', 440, 460):.2f} {on('atie', 485, 499):.3f}")
for k in [k for k in A if "kick" not in k and "one" not in k]:   # a click: a corner in the wave, against its height
    r = np.abs(np.diff(A[k][S - ms(6):S + ms(6)], 2)).max() / np.abs(A[k]).max(); own = np.abs(np.diff(A[k][:S - ms(6)], 2)).max() / np.abs(A[k]).max()
    say(r < max(.03, own * 1.6), f"no click where step 2 begins, {k}: {r:.3f} (its own waves {own:.3f})")
# fx.txt: the effects
F = {p.stem: load(p) for p in (B / "fx").glob("*.wav")}
def onset(x): return int(np.argmax(np.abs(x).max(1) > .01))
env = lambda x, t, w=60: rms(x[max(0, ms(t)):ms(t + w)])
dry = F["dry"][onset(F["dry"]):]; say(env(dry, 480, 500) < 1e-5, "DELAY 0: no echo")
for k, t in ("echo120", 500), ("echo90", 666.7):
    x = F[k][onset(F[k]):]; q = x[ms(t - 100):ms(t + 100)]; at = t - 100 + int(np.argmax(np.abs(q).max(1) > np.abs(q).max() * .2)) / 44.1
    say(abs(at - t) < 4 and env(x, t) > .1 * env(x, 0), f"{k}: a 1/4 echo at {at:.1f} ms (wanted {t}), {env(x, t) / env(x, 0):.2f} of the note"); say(env(x, 2 * t + 5, 60) < .02 * env(x, 0), f"{k}: FEEDB 0: one echo only")
x = F["feedback"]; a, b = env(x, 3000, 1000), env(x, 6900, 1000); say(a > .003 and b < a * .8, f"muted: the echoes go on ({a:.4f}) and fade ({b:.4f})")
r6 = lambda x: next((t for t in range(60, 3900, 20) if env(x, t, 100) < 1e-3 * np.abs(x).max()), 4000)
s_, l_ = (F[k][onset(F[k]):] for k in ("verbshort", "verblong")); say(r6(s_) < 1000 and r6(l_) > 2000, f"SIZE 0 and 127: gone after {r6(s_)} and {r6(l_)} ms")
say(np.abs(s_[-4410:]).max() < 1e-6, f"a short reverb ends in silence: {np.abs(s_[-4410:]).max():.1e}")
w = l_[ms(100):ms(900)]; c = np.corrcoef(w[:, 0], w[:, 1])[0, 1]; say(abs(c) < .5, f"the reverb is wide: {c:.2f}"); say(.05 < env(l_, 60, 100) / env(l_, 0, 60) < 1.2, f"reverb level: {env(l_, 60, 100) / env(l_, 0, 60):.2f} of the note")
def share(x, lo, hi):
    f = np.abs(np.fft.rfft(x.mean(1) * np.hanning(len(x)))) ** 2; h = np.fft.rfftfreq(len(x), 1 / 44100); return f[(h >= lo) & (h < hi)].sum() / f.sum()
say(share(F["low"], 600, 2e4) < .2 * share(F["plain"], 600, 2e4) , f"FILTER LP 45: highs {share(F['plain'], 600, 2e4):.4f} to {share(F['low'], 600, 2e4):.5f}")
def band(x, lo, hi): m = np.abs(np.fft.rfft(x.mean(1))) ** 2; f = np.fft.rfftfreq(len(x), 1 / 44100); return m[(f >= lo) & (f < hi)].sum()
for k, hz in ("low", 437), ("high", 1310):
    n = min(len(F[k]), len(F["plain"])); q = 10 * np.log10(band(F[k][:n], hz / 1.1, hz * 1.1) / band(F["plain"][:n], hz / 1.1, hz * 1.1)); say(8 < q < 13, f"FILTER {k}: its resonance lifts {hz} Hz by {q:.1f} dB")
say(share(F["high"], 0, 200) < .5 * share(F["plain"], 0, 200), f"FILTER HP 45: lows {share(F['plain'], 0, 200):.3f} to {share(F['high'], 0, 200):.3f}")
say(share(F["drive"], 600, 2e4) > 2 * share(F["plain"], 600, 2e4) and .7 < rms(F["drive"]) / rms(F["plain"]) < 2.2, f"DRIVE: highs {share(F['plain'], 600, 2e4):.3f} to {share(F['drive'], 600, 2e4):.3f}, level {rms(F['drive']) / rms(F['plain']):.2f} times")
def corner(x): return np.abs(np.diff(x.mean(1), 2)).max()
say(corner(F["cross"]) < 1.3 * corner(F["plain"]), f"FILTER across the middle: no click ({corner(F['cross']):.4f}, plain {corner(F['plain']):.4f})")
say(corner(F["sweep"]) < 1.3 * corner(F["feedback"]), f"TIME turned: no click ({corner(F['sweep']):.4f}, without {corner(F['feedback']):.4f})")
x = F["most"]; say(np.abs(x).max() < .999 and abs(x.mean()) < .02 and x.std() > .02, f"all at most: peak {np.abs(x).max():.3f} offset {x.mean():+.4f} rms {x.std():.3f}")
# lock.txt: ACID on steps 1 5 9 13 and again 1 (500 ms apart). Own values: 5 FREQ, 9 to the delay (1/8), 13 FILTER and DRIVE
P, Q = ({n: x[ms(500 * n):ms(500 * n + 500)] for n in range(4)} | {4: x[ms(2000):ms(2400)]} for x in (F2[onset(F2):] for F2 in (load(B / "lock/lockplain.wav"), load(B / "lock/locked.wav"))))
d = lambda n: min(rms(P[n][50:ms(200)] - Q[n][50 + k:ms(200) + k]) for k in range(-40, 41)) / rms(P[n][50:ms(200)])      # (the files start some samples apart)
say(d(0) < .02 and d(2) < .02, f"own values: the notes without a sound of their own are as before ({d(0):.3f} {d(2):.3f})")
say(bright(Q[1].mean(1)) > 1.5 * bright(P[1].mean(1)), f"step 5, its own FREQ: {bright(Q[1].mean(1)) / bright(P[1].mean(1)):.1f} times as bright")
say(env(Q[2], 250, 100) > 20 * env(P[2], 250, 100) + 1e-4 and env(Q[1], 250, 100) < .1 * env(Q[2], 250, 100), f"step 9 alone in the delay: its echo {env(Q[2], 250, 100):.4f}, step 5's {env(Q[1], 250, 100):.4f}")
say(d(3) > .2, f"step 13, its own FILTER and DRIVE: changed by {d(3):.2f}"); say(env(Q[4], 0, 150) > 0 and d(4) < .02, f"the next bar's step 1 is the track's again ({d(4):.3f})")
# long.txt: ACID on steps 1-4, 125 ms each; at SWING 75 they start at 0, 187.5, 250 and 437.5 ms
W = {n: (lambda x: x[onset(x):])(load(B / f"long/{n}.wav")) for n in ("straight", "swung", "slide")}
def starts(x):                           # 1.5 ms means, where the level jumps after a gap
    y = np.abs(x[:ms(560)]).max(1); w = ms(1.5); e = y[:len(y) // w * w].reshape(-1, w).max(1); on = e > .1 * e.max()
    return [0.] + [i * 1.5 for i in range(6, len(e)) if on[i] and not on[i - 6:i].any()]
for n, want in ("straight", (0, 125, 250, 375)), ("swung", (0, 187.5, 250, 437.5)):
    g = starts(W[n]); say(len(g) == 4 and all(abs(a - b) < 6 for a, b in zip(g, want)), f"{n}: the notes start at {[round(v) for v in g]} ms")
say(env(W["slide"], 130, 50) > .3 * env(W["slide"], 20, 50) and env(W["swung"], 130, 50) < .1 * env(W["swung"], 20, 50), f"with swing a slide sounds until the next note ({env(W['slide'], 130, 50):.3f}; without one {env(W['swung'], 130, 50):.4f})")
# mod.txt: a BASS SUB note held 1.5 s with the LFO, square at 1/4 (250 ms each way), then ENV
M = {n: load(B / f"mod/mod-{n}.wav") for n in ("plain", "zero", "pitch", "vol", "pan", "swell", "fall", "sync")}
def freq(x):                             # by its zero crossings
    x = x.mean(1); z = np.flatnonzero((x[:-1] < 0) & (x[1:] >= 0)); return 44100 * (len(z) - 1) / (z[-1] - z[0]) if len(z) > 2 else 0.
def win(x, w=60): x = x[onset(x):]; return [x[ms(i):ms(i + w)] for i in range(100, 1400, 20)]
z0, z1 = (x[int(np.flatnonzero(np.abs(x).max(1) > 0)[0]):][:ms(1400)] for x in (M["plain"], M["zero"]))       # (the files start some samples apart)
say(rms(z0) > .02 and np.array_equal(z0, z1), "DEPTH 0: the same, sample by sample")
lv = [rms(w) for w in win(M["vol"])]; say(max(lv) > 20 * min(lv), f"LFO on VOL at most: {max(lv):.3f} and {min(lv):.4f}")
f = sorted(freq(w) for w in win(M["pitch"], 200)); say(3.3 < f[-3] / max(f[2], 1) < 5, f"LFO on PITCH, 45: {f[2]:.0f} and {f[-3]:.0f} Hz (24 semitones apart: 4)")
lr = [rms(w[:, 0]) / max(rms(w[:, 1]), 1e-6) for w in win(M["pan"])]; say(max(lr) > 20 and min(lr) < .05, f"LFO on PAN: left / right {max(lr):.0f} and {min(lr):.3f}")
x = M["swell"][onset(M["swell"]):]; say(env(x, 500, 60) > 3 * env(x, 40, 60), f"ENV on VOL: a swell, {env(x, 40, 60):.3f} then {env(x, 500, 60):.3f}")
x = M["fall"][onset(M["fall"]):]; say(freq(x[ms(0):ms(40)]) > 1.5 * freq(x[ms(700):ms(1000)]), f"ENV on PITCH: from {freq(x[ms(0):ms(40)]):.0f} to {freq(x[ms(700):ms(1000)]):.0f} Hz")
x = M["sync"][onset(M["sync"]):]; g = [rms(x[ms(125 * i + 20):ms(125 * i + 100)]) for i in range(32)]; on = [v for i, v in enumerate(g) if i % 4 < 2]; off = [v for i, v in enumerate(g) if i % 4 > 1]
say(min(on) > 4 * max(off), f"in time for two bars: steps heard {min(on):.3f} at least, the others {max(off):.3f} at most")
# key.txt: bass and hat where the LFO has taken the kick away (VOL: steps 6 7 14 15; FILTER, its high-pass half: 2 3 10 11), LFO on against off, with COMP 127 and with 0
K = {n: (lambda x: x[onset(x):])(load(B / f"key/{n}.wav")) for n in ("c0-off", "c0-vol", "c0-filter", "c127-off", "c127-vol", "c127-filter")}
for d, at in ("vol", (5, 6, 13, 14)), ("filter", (1, 2, 9, 10)):
    q = [np.log2((rms(K[f"c127-{d}"][w]) / rms(K["c127-off"][w])) / (rms(K[f"c0-{d}"][w]) / rms(K["c0-off"][w]))) * 6.02 for w in (slice(ms(125 * s + 5), ms(125 * s + (60 if s % 4 == 2 else 110))) for s in at)]
    say(max(map(abs, q)) < 1, f"COMP 127, LFO on {d} of the kick: the others move {[round(float(v), 1) for v in q]} dB")
# arp.txt: C E G held, UP at 1/16; the BASS SUB's fundamental is an octave under the note
A = {n: (lambda x: x[onset(x):])(load(B / f"arp/arp-{n}.wav")) for n in ("stopped", "straight", "swung")}
f = [freq(A["stopped"][ms(125 * i + 5):ms(125 * i + 36)]) for i in range(8)]; w = [130.8 * 2 ** (n / 12) for n in (0, 4, 7, 0, 4, 7, 0, 4)]
say(all(abs(a / b - 1) < .1 for a, b in zip(f, w)), f"ARP plays {[round(v) for v in f]} Hz, wanted {[round(v) for v in w]}")
for n, want in ("straight", (0, 125, 250, 375, 500)), ("swung", (0, 187.5, 250, 437.5, 500)):
    g = starts(A[n]); say(len(g) >= 4 and all(abs(a - b) < 7 for a, b in zip(g, want)), f"ARP {n}: the notes start at {[round(v) for v in g]} ms")
# side.txt: the sidechain. The pad alone, its notes at 0, the kick's steps at 500 and 1500 ms after PLAY
D = {p.stem: load(p) for p in (B / "side").glob("*.wav")}
if D:
    n = min(len(D[k]) for k in ("nosource", "half", "full", "short", "muted", "thr", "ratio", "atk", "fast", "long"))
    def cut(k):                                    # the pad's level against the one without, dB, every 5 ms
        a, b, L = D[k][:n], D["nosource"][:n], ms(5)
        return np.array([20 * np.log10((rms(a[i:i + L]) + 1e-9) / (rms(b[i:i + L]) + 1e-9)) for i in range(0, n - L, L)])
    C = {k: cut(k) for k in ("half", "full", "short", "muted", "thr", "ratio", "atk", "fast", "long")}
    for k, low, least, most in ("half", -15, 90, 160), ("full", -33, 170, 240), ("short", -33, 100, 160), ("long", -34, 450, 650), ("ratio", -15, 90, 160), ("thr", -100, 240, 330):
        q = C[k]; under = int((q[95:290] < -12).sum()) * 5
        say(abs(q[95:290].min() - low) < 3 or (k == "thr" and q[95:290].min() < -45), f"SIDECHAIN {k}: down to {q[95:290].min():.0f} dB (wanted {low})")
        say(least <= under <= most, f"  {under} ms under -12 dB"); say(abs(q[50:98]).max() < .1, "  untouched before it")
    d = [i * 5 for i in range(60, len(C["full"])) if C["full"][i] < -3 <= C["full"][i - 1]]; say(len(d) == 2 and abs(d[1] - d[0] - 1000) <= 5, f"SIDECHAIN: pushed at {d} ms")
    a = [float(C[k][101:104].mean()) for k in ("fast", "full", "atk")]; say(a[0] <= a[1] < a[2] - 8, f"SIDECHAIN, ATTACK 1, 2, 39 ms: {[round(v) for v in a]} dB just after the hit")
    say(abs(C["muted"][50:380]).max() < .1, "SIDECHAIN, its source muted: nothing moves")
    say(np.array_equal(D["other"][ms(250):ms(1950)], D["otheroff"][ms(250):ms(1950)]), "SIDECHAIN: a track with AMOUNT 0 is the same, sample by sample")
    h = D["hit"].mean(1); e = [rms(h[i:i + ms(4)]) for i in range(0, len(h) - ms(4), ms(4))]; say(min(e[45:80]) < .05 * max(e[:40]), f"SIDECHAIN, the key struck: {min(e[45:80]) / max(e[:40]):.3f} of the level")
a, b = (load(B / f"sidelong/long-{k}.wav") for k in ("off", "on")); q = [20 * np.log10((rms(b[ms(t):ms(t + 15)]) + 1e-9) / (rms(a[ms(t):ms(t + 15)]) + 1e-9)) for t in (600, 960, 1100, 1460)]
say(q[0] < -20 and q[2] < -20 and min(q[1], q[3]) > -3, f"SIDECHAIN, a kick that rings from beat to beat: {[round(float(v)) for v in q]} dB, down and back")
e = load(B / "sidelong/even.wav"); q = [rms(e[ms(t):ms(t + 30)]) for t in (50, 130, 550)]; say(q[1] < .1 * q[0] and q[2] > .5 * q[0], f"SIDECHAIN, SOURCE 2 on 6: {q[1] / q[0]:.2f} of the level, then {q[2] / q[0]:.2f}")
e = load(B / "sidelong/arp.wav").mean(1); q = [rms(e[i:i + ms(10)]) for i in range(ms(150), ms(550), ms(10))]; say(max(q) > 3 * (min(q) + 1e-9), "SIDECHAIN, SOURCE's arpeggiator: it pushes too")
S = [load(B / f"same{i}/all.wav") for i in range(3)]
say(rms(S[0]) > .01 and all(np.array_equal(S[0], x) for x in S[1:]), "SIDECHAIN, SOURCE 0, 1, 2 and nobody giving way (LFO, COMP): the same, sample by sample")
# slidemiss.txt: low, a slide that sounds half of the times, high. Bars of 2 s; what the third plays in its first 25 ms
a, r = load(B / "slidemiss/a.wav"), load(B / "sliderest/a.wav"); o, u = onset(a), onset(r); a, r = a.mean(1), r.mean(1); same, slid = [], []
for k in range(1, 11):
    f = [np.abs(np.fft.rfft(x[at + ms(2000 * k + 375):][:ms(25)] * np.hanning(ms(25)), 1 << 15)) for x, at in ((a, o), (r, u))]; d = float(np.linalg.norm(f[0] / np.linalg.norm(f[0]) - f[1] / np.linalg.norm(f[1])))
    (slid if rms(a[o + ms(2000 * k + 260):][:ms(60)]) > .1 * rms(a[o + ms(2000 * k + 10):][:ms(60)]) else same).append(round(d, 2))
say(len(same) > 1 and len(slid) > 1 and max(same) < .2 and min(slid) > 2 * max(same), f"CHANCE: after a step that did not sound the next note starts on its own pitch: {same}; after one that did, it slides: {slid}")
a, b = load(B / "click/rec-off.wav"), load(B / "click/rec-on.wav"); g = starts(b[onset(b):]) if rms(b) > 0 else []; o = onset(b)
q = [freq(b[o + ms(t):o + ms(t + 12)]) for t in (0, 500, 1000, 1500, 2000)]
say(rms(a) == 0 and all(abs(x / y - 1) < .12 for x, y in zip(q, (1500, 1000, 1000, 1000, 1500))), f"CLICK, REC: silent when not recording; then every 500 ms at {[round(float(x)) for x in q]} Hz")
# fxrec.txt: an effect played over steps 5-8 (REPEAT: 9-12) with REC on, and the same steps by themselves a bar later
R = {k: load(B / f"fxrec/{k}.wav") for k in ("dry", "low", "repeat", "all")}; R = {k: x[onset(x):] for k, x in R.items()}
part = lambda k, t: R[k][ms(t):ms(t + 120)]; off = lambda k, t: rms(part(k, t) - part("dry", t)) / rms(part("dry", t))
for k, on_ in ("low", range(4, 8)), ("repeat", range(9, 12)):
    q = [[off(k, 125 * (b + s)) for s in range(16)] for b in (0, 16)]
    for b in (0, 1): say(min(q[b][s] for s in on_) > 3 * max(v for s, v in enumerate(q[b]) if not on_[0] <= s < on_[-1] + 4), f"{k} {('played', 'kept')[b]}: there and only there:", *(f"{v:.2f}" for v in q[b]))
x = R["all"]; say(np.abs(x).max() < .999, f"eight kept at once: peak {np.abs(x).max():.3f}")
# fxtrack.txt: over a track that is empty, not a bit of the other changes; over the one that sounds, it does
T = {p.stem: load(p) for p in (B / "fxtrack").glob("*.wav")}; T = {k: x[onset(x):] for k, x in T.items()}; dr = T["dry"]
for b, n in enumerate("REPEAT REVERSE SCRATCH STOP PITCH LOW HIGH CRUSH ECHO VERB GATE".split()):
    q = [np.abs(T[f"t{t}-{b}"][:88200] - dr[:88200]).max() for t in (1, 2)]; say(q[0] > .01 and q[1] == 0, f"{n} over the track that sounds {q[0]:.3f}, over an empty one {q[1]:.3f}")
x = T["stress"]; say(np.abs(x).max() < .999 and np.abs(x[-4410:]).max() < .01, f"every effect over every track in turn: peak {np.abs(x).max():.3f}, and then silence")
# sync.txt: a kick a beat under a clock whose ticks come up to 1 ms late, each at random
for k, g in ("start90", 60000 / 90), ("swing", 600):
    x = np.abs(load(B / f"sync/{k}.wav")).max(1); t = []; i = 0
    while i < len(x):
        if x[i] > .02: t.append(i / 44.1 - len(t) * g); i += int(44.1 * g * .6)
        else: i += 1
    say(len(t) == {"start90": 12, "swing": 9}[k] and max(t) - min(t) < .6, f"SYNC, {k}: {len(t)} beats, each within {max(t) - min(t):.2f} ms of the clock's")
# punch.txt: bar 1 as it is, bar 2 under an effect, bar 3 let go: where it would have been
P = {p.stem: load(p) for p in (B / "punch").glob("*.wav")}; dr = P["dry"][onset(P["dry"]):]
def shape_of(x): return np.array([rms(x[i:i + 441]) for i in range(0, len(x) - 441, 441)])
def period(x, a, b): e = np.convolve(np.abs(x.mean(1)), np.ones(441) / 441, "same")[::44]; e = e - e.mean(); c = np.correlate(e, e, "full")[len(e) - 1:]; return a + int(np.argmax(c[a:b]))
names = [k for k in P if k[-3:] in ("-lo", "-hi", "mid", "eat") and not k.startswith("long")]; assert len(names) == 24, len(names)
for k in sorted(names):
    x = P[k][onset(P[k]):]; q = np.corrcoef(shape_of(x[ms(4200):ms(5900)]), shape_of(dr[ms(4200):ms(5900)]))[0, 1]; pk = np.abs(x).max()
    say(q > .97 and pk < .999, f"{k}: afterwards the music is where it would have been ({q:.3f}), peak {pk:.2f}")
for k, t in ("repeat-mid", 125), ("repeat-beat", 500), ("repeat-lo", 31):
    x = P[k][onset(P[k]):]; at = period(x[ms(2200):ms(3900)], int(t * .6), int(t * 1.5)); say(abs(at - t) <= 2, f"{k}: it comes round every {at} ms (wanted {t})")
for p in sorted(k for k in P if k.startswith("long") and "crush" not in k):
    q = np.abs(np.diff(P[p], 2, axis=0)).max(1); own = q[ms(300):ms(690)].max(); io = max(q[ms(690):ms(760)].max(), q[ms(1390):ms(1500)].max()); say(io < own, f"{p}: no click as it comes and goes: {io:.4f} (the note's own {own:.4f})")
say(np.abs(P["all"]).max() < .999, f"all at once: peak {np.abs(P['all']).max():.3f}")
sys.exit(bad)
