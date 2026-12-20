import sys, numpy as np
from scipy.io import wavfile
sr, x = wavfile.read(sys.argv[1]); x = x.astype(np.float64) / 32768
M = x.mean(axis=1)
mode = sys.argv[2]
def track(t0, t1, f0, hop_s=0.02, n=4096):
    hop = int(sr*hop_s); w = np.hanning(n); f = np.fft.rfftfreq(n*4, 1/sr); df = f[1]
    rows = []
    for s in range(int(t0*sr), int(t1*sr), hop):
        sp = np.abs(np.fft.rfft(M[s:s+n]*w, n*4))
        b = np.where((f > f0*0.97) & (f < f0*1.03))[0]; i = b[np.argmax(sp[b])]
        a, c, m_ = np.log(sp[i-1]), np.log(sp[i+1]), np.log(sp[i]); p = 0.5*(a-c)/(a-2*m_+c); fi = f[i] + p*df
        hk = [sp[np.where((f > k*fi*0.99) & (f < k*fi*1.01))[0]].max() for k in range(1, 11)]
        bright = 10*np.log10(sum(h*h for h in hk[1:]) / (hk[0]**2))
        rows.append((s/sr + n/2/sr, fi, 20*np.log10(hk[0]), bright))
    return rows
if mode == "note":
    t0, t1, f0 = map(float, sys.argv[3:6])
    rows = track(t0, t1, f0)
    for t, fi, a, b in rows[::2]: print(f"{t:7.3f}s  f0 {fi:7.2f}  h1 {a:5.1f} dB  harmonics/h1 {b:+5.1f} dB")
    fs = np.array([r[1] for r in rows]); cents = 1200*np.log2(fs/np.median(fs))
    sp = np.abs(np.fft.rfft((cents - cents.mean())*np.hanning(len(cents)))); fr = np.fft.rfftfreq(len(cents), 0.02)
    k = np.argmax(sp[1:]) + 1
    print(f"pitch: sd {cents.std():.1f} cents, strongest wobble {fr[k]:.2f} Hz")
else:   # octave-band tilt of a section
    t0, t1 = map(float, sys.argv[3:5]); seg = M[int(t0*sr):int(t1*sr)]
    n = 16384; w = np.hanning(n); acc = 0
    for s in range(0, len(seg)-n, n//2): acc = acc + np.abs(np.fft.rfft(seg[s:s+n]*w))**2
    f = np.fft.rfftfreq(n, 1/sr); out = []
    for c in [63, 125, 250, 500, 1000, 2000, 4000, 8000]:
        b = (f >= c/np.sqrt(2)) & (f < c*np.sqrt(2)); out.append(10*np.log10(acc[b].sum()))
    ref = max(out); print(f"{t0:.0f}-{t1:.0f}s octave bands (dB re loudest): " + "  ".join(f"{c}:{o-ref:+.0f}" for c, o in zip([63,125,250,500,'1k','2k','4k','8k'], out)))
