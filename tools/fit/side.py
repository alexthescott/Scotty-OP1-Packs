import sys, numpy as np
from scipy.io import wavfile
sr, x = wavfile.read(sys.argv[1]); x = x.astype(np.float64) / 32768
Mid = x.mean(axis=1); Side = (x[:, 0] - x[:, 1]) / 2
t0, t1, lo, hi = map(float, sys.argv[2:6])
NAMES = ["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"]
def note(f):
    m = 69 + 12*np.log2(f/440); r = int(round(m)); return f"{NAMES[r%12]}{r//12-1}{(m-r)*100:+.0f}"
N = 8192; hop = int(sr*0.125); w = np.hanning(N); f = np.fft.rfftfreq(N*2, 1/sr)
b = np.where((f > lo) & (f < hi))[0]
for s in range(int(t0*sr), int(t1*sr), hop):
    def top(sig, k=3):
        sp = np.abs(np.fft.rfft(sig[s:s+N]*w, N*2)); idx = b[(sp[b] > np.roll(sp, 1)[b]) & (sp[b] > np.roll(sp, -1)[b])]
        idx = idx[np.argsort(sp[idx])[::-1]][:k]; return sp, idx
    sps, ids = top(Side); spm, idm = top(Mid, 2)
    sdb = 20*np.log10(np.sqrt(np.mean(Side[s:s+N]**2))+1e-9); mdb = 20*np.log10(np.sqrt(np.mean(Mid[s:s+N]**2))+1e-9)
    print(f"{s/sr:6.2f}s side {sdb:6.1f}dB: " + " ".join(f"{f[i]:6.1f} {note(f[i]):>7s}" for i in ids) + "   | mid: " + " ".join(f"{note(f[i]):>7s}" for i in idm))
