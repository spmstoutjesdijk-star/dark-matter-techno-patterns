#!/usr/bin/env python3
"""Dark Matter Industrial: ingebouwde sample-set voor DM-AMPER-P (privé test).
Eigen synthese (acid/steel/drone/blip/perc, vrij te gebruiken) + de makers
metallic/bassstab/bassline uit ../../samples-dark-matter. 22050 Hz mono 16-bit.
Gebruik: gen_dm_industrial.py OUT.c"""
import math, random, struct, sys, wave, os

SR = 22050
random.seed(7)
SRC = os.path.join(os.path.dirname(__file__), "..", "..", "samples-dark-matter")

def load_wav(fn, maxsec):
    w = wave.open(os.path.join(SRC, fn))
    n, ch = w.getnframes(), w.getnchannels()
    x = list(struct.unpack("<%dh" % (n * ch), w.readframes(n)))
    if ch == 2:
        x = [(x[i] + x[i + 1]) // 2 for i in range(0, len(x), 2)]
    y = [(x[i] + x[i + 1]) // 2 for i in range(0, len(x) - 1, 2)]
    return [v / 32767.0 for v in y[: int(maxsec * SR)]]

def acid(sec=0.35, f0=87.31):  # F2 zaagtand door resonant LP met env-sweep
    n = int(sec * SR); out = []; lp = bp = 0.0; ph = 0.0
    for i in range(n):
        t = i / SR; ph += f0 / SR
        saw = 2.0 * (ph - math.floor(ph + 0.5))
        fc = 300 + 2600 * math.exp(-t / 0.09)
        f = 2 * math.sin(math.pi * fc / SR); q = 0.35
        lp += f * bp; hp = saw - lp - q * bp; bp += f * hp
        out.append(lp * 1.6 * math.exp(-t / 0.16))
    return out

def steel(sec=0.45):  # staalplaat: inharmonische FM-partialen, lange ring
    n = int(sec * SR); out = []
    parts = [(1.0, 1.0, 0.30), (2.76, 0.6, 0.22), (5.40, 0.4, 0.15), (8.93, 0.25, 0.09), (13.3, 0.12, 0.05)]
    for i in range(n):
        t = i / SR; v = 0.0
        for m, a, d in parts:
            v += a * math.sin(2 * math.pi * 174.61 * m * t + 2.5 * math.exp(-t / 0.03) * math.sin(2 * math.pi * 174.61 * 1.5 * t)) * math.exp(-t / d)
        out.append(v * 0.55)
    return out

def drone(sec=0.60):  # F mineur drone: F2+C3+Ab3, donker, trage beweging
    n = int(sec * SR); out = []; lp = 0.0
    for i in range(n):
        t = i / SR
        v = (math.sin(2 * math.pi * 87.31 * t) + 0.7 * math.sin(2 * math.pi * 130.81 * t)
             + 0.5 * math.sin(2 * math.pi * 207.65 * t) + 0.3 * math.sin(2 * math.pi * 174.61 * t + 0.6 * math.sin(2 * math.pi * 0.7 * t)))
        lp += 0.08 * (v - lp)
        env = min(1.0, t / 0.08) * (1.0 if t < sec - 0.15 else (sec - t) / 0.15)
        out.append(lp * 0.9 * env)
    return out

def blip(sec=0.20):  # FM blip F4 met pitch-drop
    n = int(sec * SR); out = []; ph = 0.0
    for i in range(n):
        t = i / SR; f = 349.23 * (1 + 0.8 * math.exp(-t / 0.02)); ph += f / SR
        out.append(math.sin(2 * math.pi * ph + 3.0 * math.exp(-t / 0.04) * math.sin(2 * math.pi * ph * 3.01)) * math.exp(-t / 0.06))
    return out

def perc(sec=0.15):  # industriële perc: bandpass-ruis + ring
    n = int(sec * SR); out = []; lp = bp = 0.0
    for i in range(n):
        t = i / SR; x = random.uniform(-1, 1)
        f = 2 * math.sin(math.pi * 2800 / SR)
        lp += f * bp; hp = x - lp - 0.25 * bp; bp += f * hp
        out.append((bp * 1.4 + 0.5 * math.sin(2 * math.pi * 1244 * t) * math.exp(-t / 0.03)) * math.exp(-t / 0.045))
    return out

SAMPLES = [
    ("ACID", acid()),
    ("METAL", load_wav("05_metallic.wav", 0.40)),
    ("STAB", load_wav("06_bassstab.wav", 0.35)),
    ("STEEL", steel()),
    ("DRONE", drone()),
    ("FMBLIP", blip()),
    ("BASSLN", load_wav("08_bassline.wav", 0.50)),
    ("PERC", perc()),
]
lines = ["/* Dark Matter Industrial samples, 22050 Hz 16-bit mono (gen_dm_industrial.py; prive test) */",
         '#include "samples.h"', ""]
table, total = [], 0
for idx, (name, d) in enumerate(SAMPLES):
    pk = max(abs(v) for v in d) or 1
    q = [max(-32767, min(32767, int(round(v / pk * 0.89 * 32767)))) for v in d]
    fade = min(len(q), int(0.005 * SR))
    for k in range(fade):
        q[-fade + k] = int(q[-fade + k] * (fade - k) / fade)
    total += len(q)
    lines.append(f"static const int16_t s{idx}[{len(q)}] = {{")
    for k in range(0, len(q), 16):
        lines.append("    " + ", ".join(map(str, q[k:k + 16])) + ",")
    lines.append("};")
    table.append(f'    {{s{idx}, {len(q)}u, "{name}"}},')
lines += ["", "const smp_t SMP[SMP_N] = {"] + table + ["};", ""]
open(sys.argv[1], "w").write("\n".join(lines))
print("ok", total, "waarden,", total * 2, "Bytes")
