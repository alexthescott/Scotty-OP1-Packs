import sys, numpy as np
from scipy.io import wavfile
sr, x = wavfile.read(sys.argv[1]); x = x.astype(np.float64) / 32768
L, R = x[:, 0], x[:, 1]; M = (L + R) / 2
NOTE = lambda f: (lambda m: ["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"][m % 12] + str(m // 12 - 1))(int(round(69 + 12*np.log2(f/440)))) if f > 0 else "-"
win = sr
for s in range(0, min(len(M), 90*sr), win):
    m = M[s:s+win]; l = L[s:s+win]; r = R[s:s+win]
    rms = 20*np.log10(np.sqrt(np.mean(m**2)) + 1e-9)
    spec = np.abs(np.fft.rfft(m * np.hanning(len(m)))); f = np.fft.rfftfreq(len(m), 1/sr)
    cent = (spec*f).sum() / (spec.sum() + 1e-9)
    side = np.sqrt(np.mean(((l-r)/2)**2)); mid = np.sqrt(np.mean(m**2)) + 1e-12
    band = (f > 60) & (f < 2000)
    idx = np.argsort(spec[band])[::-1]; fb = f[band]; peaks = []
    for i in idx:
        if all(abs(fb[i]-p) > 8 for p in peaks): peaks.append(fb[i])
        if len(peaks) == 4: break
    print(f"{s//sr:3d}s  {rms:6.1f} dB  centroid {cent:6.0f} Hz  side/mid {side/mid:4.2f}  peaks " + " ".join(f"{p:6.1f}({NOTE(p)})" for p in peaks))
