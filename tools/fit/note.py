# Harmonic profile, envelope and pitch trace of one held note in a mix.
import sys, numpy as np
from scipy.io import wavfile
sr, x = wavfile.read(sys.argv[1]); x = x.astype(np.float64) / 32768
Mid_ = x.mean(axis=1); S_ = (x[:, 0] - x[:, 1]) / 2
M = S_ if len(sys.argv) > 6 and sys.argv[6] == "side" else Mid_
t0, t1, f0 = float(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
H = int(sys.argv[5]) if len(sys.argv) > 5 else 10
N = 8192; w = np.hanning(N); f = np.fft.rfftfreq(N, 1/sr)
def harm(seg, f0):
    sp = np.abs(np.fft.rfft(seg * w)); out = []
    for k in range(1, H + 1):
        fk = k * f0; band = (f > fk * 0.985) & (f < fk * 1.015)
        if fk > sr / 2 - 200 or not band.any(): out.append(None); continue
        i = np.where(band)[0][np.argmax(sp[band])]
        floor = np.median(sp[(f > fk * 0.9) & (f < fk * 1.1)])
        out.append((20 * np.log10(sp[i] + 1e-12), 20 * np.log10(sp[i] / (floor + 1e-12)), f[i]))
    return out
seg = M[int(t0 * sr):int(t0 * sr) + N]
print(f"window {t0:.2f}s, f0 guess {f0:.1f} Hz: harmonic level (dB re h1) / prominence over local floor (dB)")
hs = harm(seg, f0); ref = hs[0][0]
print("  " + "  ".join(f"h{k+1}:{h[0]-ref:+5.1f}/{h[1]:4.1f}" if h else f"h{k+1}: -" for k, h in enumerate(hs)))
# envelope + precise f0 + stereo, 25 ms hop
hop = int(sr * 0.025); n2 = 4096; w2 = np.hanning(n2); f2 = np.fft.rfftfreq(n2 * 4, 1/sr)
print("  time    f0(Hz)  h1 dB  h2-h1 h3-h1  side/mid(at f0)")
for s in range(int(t0 * sr), int(t1 * sr), hop * 2):
    sg = M[s:s + n2]; sp = np.abs(np.fft.rfft(sg * w2, n2 * 4))
    b = (f2 > f0 * 0.97) & (f2 < f0 * 1.03); i = np.where(b)[0][np.argmax(sp[b])]
    a, c, m_ = np.log(sp[i-1]+1e-12), np.log(sp[i+1]+1e-12), np.log(sp[i]+1e-12); p = 0.5*(a-c)/(a-2*m_+c)
    fi = f2[i] + p * (f2[1]-f2[0])
    lv = lambda k: 20*np.log10(sp[np.where((f2 > k*fi*0.99)&(f2 < k*fi*1.01))[0]].max()+1e-12)
    ss = np.abs(np.fft.rfft(S_[s:s+n2]*w2, n2*4))[i]
    print(f"  {s/sr:6.3f}  {fi:7.2f}  {lv(1):6.1f}  {lv(2)-lv(1):+5.1f} {lv(3)-lv(1):+5.1f}   {ss/(sp[i]+1e-12):.2f}")
