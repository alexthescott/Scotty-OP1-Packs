import numpy as np
NAMES = ["saw", "square", "pulse", "dsine", "sawpulse", "resI", "resII", "resIII"]
rows = [l.split() for l in open(__import__('sys').argv[1])]
keys = [(int(r[0]), int(r[1]), int(r[2])) for r in rows]
mag = np.array([[float(v) for v in r[3:]] for r in rows]) + 1e-6      # 2-cycle bins 1..40
harm = mag[:, 1::2]                                                     # note harmonics 1..20
sub = mag[:, 0::2]                                                      # octave-below bins
def label(k): w1, w2, d = k; return f"{NAMES[w1]}{'+' + NAMES[w2] if w2 >= 0 else ''} DCW {round(d / 64 * 99)}"

# ---- lead: harmonic profile re h1, h2..h12, weighted toward the low, well-measured harmonics
T = np.array([-5.7, -9.0, -20.1, -20.6, -26.7, -26.2, -29.2, -29.8, -33.6, -36.9, -42.3])
W = np.array([3, 3, 2, 2, 1, 1, 1, 1, 1, 1, 1.0])
def prof(p): return 10 * np.log10(p[:, 1:12] / p[:, :1])                # p: power, harmonics 1..12+
P = harm ** 2
subpen = 10 * np.log10((sub[:, :12] ** 2).sum(1) / (P[:, :12].sum(1)) + 1e-12)   # how much octave-below energy
err = np.sqrt((W * (prof(P) - T) ** 2).sum(1) / W.sum())
print("LEAD, one line (rms dB error, octave-below energy):")
for i in np.argsort(err)[:8]: print(f"  {err[i]:5.2f} dB  {label(keys[i]):28s} sub {subpen[i]:6.1f} dB  profile " + " ".join(f"{v:+.0f}" for v in prof(P[i:i+1])[0][:6]))
# two lines summed in power: A (any) + B (single wave) at gain g
singles = [i for i, k in enumerate(keys) if k[1] < 0]
best = []
for g in [-12, -9, -6, -3, 0]:
    G = 10 ** (g / 10)
    for j in singles:
        Q = P + G * P[j]
        e = np.sqrt((W * (prof(Q) - T) ** 2).sum(1) / W.sum())
        i = int(np.argmin(e)); best.append((e[i], i, j, g))
best.sort()
print("LEAD, two lines:")
for e, i, j, g in best[:6]: print(f"  {e:5.2f} dB  line1 {label(keys[i]):26s} + line2 {label(keys[j]):18s} at {g:+d} dB")

# ---- intro: octave-band tilt of the intro's chord tones, bands 250..4k re the loudest
notes = np.array([105, 118, 141, 176, 188, 211, 236, 266, 281, 316, 355, 424, 534.0])
centres = np.array([250, 500, 1000, 2000, 4000.0]); TI = np.array([0, 0, -17, -33, -45.0])
def bands(Pw):
    out = np.zeros((Pw.shape[0], len(centres)))
    for f0 in notes:
        for k in range(Pw.shape[1]):
            fk = f0 * (k + 1); c = np.where((fk >= centres / np.sqrt(2)) & (fk < centres * np.sqrt(2)))[0]
            if len(c): out[:, c[0]] += Pw[:, k]
    db = 10 * np.log10(out + 1e-12); return db - db.max(1, keepdims=True)
B = bands(P)
ei = np.sqrt(((B - TI) ** 2).mean(1))
print("INTRO, one line (rms dB error over 250 Hz-4 kHz bands):")
for i in np.argsort(ei)[:8]: print(f"  {ei[i]:5.2f} dB  {label(keys[i]):28s} bands " + " ".join(f"{v:+.0f}" for v in B[i]))
print("BEST SINGLE WAVE OF EACH KIND (lead err / its DCW, intro err / its DCW):")
for w in range(8):
    idx = [i for i, k in enumerate(keys) if k[0] == w and k[1] < 0]
    il = min(idx, key=lambda i: err[i]); ii = min(idx, key=lambda i: ei[i])
    print(f"  {NAMES[w]:9s} lead {err[il]:5.2f} @ DCW {round(keys[il][2]/64*99):2d}   intro {ei[ii]:5.2f} @ DCW {round(keys[ii][2]/64*99):2d}")
