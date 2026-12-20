#!/usr/bin/env python3
"""Compare two `make raw` dumps scenario by scenario: worst absolute error (in 16-bit
steps) and signal-to-error ratio. For judging deliberate numeric changes to the render
before re-recording goldens.txt.  Usage: python3 -I diff_raw.py OLD_DIR NEW_DIR"""
import math, os, struct, sys

def samples(path):
    data = open(path, "rb").read()
    return struct.unpack("<%di" % (len(data) // 4), data)

def main(old_dir, new_dir):
    worst = (0, None, None)
    for name in sorted(os.listdir(old_dir)):
        a, b = samples(os.path.join(old_dir, name)), samples(os.path.join(new_dir, name))
        err = max(abs(x - y) for x, y in zip(a, b)) >> 16
        sig = sum((x >> 16) ** 2 for x in a) or 1
        noise = sum(((x - y) >> 16) ** 2 for x, y in zip(a, b))
        snr = 99.0 if noise == 0 else 10 * math.log10(sig / noise)
        if err > worst[0]:
            worst = (err, name, snr)
        if snr < 40:
            print("%s  max err %5d  SNR %5.1f dB" % (name, err, snr))
    print("worst: %s max err %d (16-bit steps), SNR %s dB" % (worst[1], worst[0], worst[2]))

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
