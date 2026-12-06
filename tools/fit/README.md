# Fitting tools

Scripts that measure a reference recording and search the engine's own waveforms for a match. The
method and one worked example are in docs/fitting.md. Run them on a WAV file, for example one decoded
with `ffmpeg -i ref.mp3 -ac 2 -ar 44100 ref.wav`. They need numpy and scipy.

| Script | Measures |
|---|---|
| `overview.py REF.wav` | level, centroid, stereo width and strongest pitches per second, for the first 90 s |
| `side.py REF.wav T0 T1 LO HI` | strongest pitches in the side channel (L−R) and the mid, every 125 ms: finds wide, chorused parts |
| `note.py REF.wav T0 T1 F0 [H] [side]` | one held note: harmonic levels re h1, then its pitch and h2/h3 over time |
| `evolve.py REF.wav note T0 T1 F0` | a note's brightness (harmonics re h1) over time, and its pitch wobble |
| `evolve.py REF.wav bands T0 T1` | a passage's octave-band tilt |
| `env.py REF.wav LO HI T0:T1 ...` | band-limited level in 20 ms steps |

To search the engine:

    clang++ -std=gnu++11 -O2 -Itest/host -I. -o spectra tools/fit/spectra.cpp cz.cpp
    ./spectra > spectra.txt
    python3 tools/fit/fit.py spectra.txt      # targets are set at the top of each section in fit.py

To hear a voice and measure it with the same scripts:

    make -C test build/render_wav
    test/build/render_wav [--set l2amt=85 ...] out.wav VOICE VELOCITY KNOBS NOTE:START:LENGTH ...
