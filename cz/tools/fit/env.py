import sys, numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt
sr, x = wavfile.read(sys.argv[1]); x = x.astype(np.float64) / 32768
M = x.mean(axis=1)
lo, hi = float(sys.argv[2]), float(sys.argv[3])
sos = butter(4, [lo, hi], btype="band", fs=sr, output="sos"); y = sosfilt(sos, M)
for a in sys.argv[4:]:
    t0, t1 = map(float, a.split(":"))
    seg = y[int(t0*sr):int(t1*sr)]; hop = int(sr*0.02)
    env = [20*np.log10(np.sqrt(np.mean(seg[i:i+hop]**2))+1e-9) for i in range(0, len(seg)-hop, hop)]
    pk = max(env); print(f"{t0:.2f}-{t1:.2f}s band {lo:.0f}-{hi:.0f} Hz, 20 ms steps, dB re peak:")
    print("   " + " ".join(f"{v-pk:+.0f}" for v in env))
