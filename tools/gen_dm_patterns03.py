#!/usr/bin/env python3
"""DM-AMPER-P 0.3 sample-set uit Stephans mp3-files.zip (prive test, rechten onbekend).
Bron-WAVs (22050 Hz mono, uit MP3) in ../../samples-patterns03.
16 slots: 8 tracks + 8 extra via sample-locks (CC19). Gebruik: gen_dm_patterns03.py OUT.c"""
import math, os, struct, sys, wave

SR = 22050
SRC = os.path.join(os.path.dirname(__file__), "..", "..", "samples-patterns03")

def load(fn):
    w = wave.open(os.path.join(SRC, fn))
    n = w.getnframes()
    return [v / 32767.0 for v in struct.unpack("<%dh" % n, w.readframes(n))]

def onset(x, thr=0.02):
    for i, v in enumerate(x):
        if abs(v) > thr:
            return max(0, i - int(0.005 * SR))
    return 0

def best_window(x, sec):
    """Venster met hoogste RMS (voor continue texturen)."""
    n = int(sec * SR)
    if len(x) <= n:
        return x
    step = SR // 20
    best, bi = -1, 0
    for i in range(0, len(x) - n, step):
        e = sum(v * v for v in x[i:i + n:7])
        if e > best:
            best, bi = e, i
    return x[bi:bi + n]

def excerpt(fn, sec, mode="onset", loop=False, gain=0.89):
    x = load(fn)
    n = int(sec * SR)
    if mode == "onset":
        s = onset(x); y = x[s:s + n]
    elif mode == "end":
        y = x[-n:]
    elif mode == "best":
        y = best_window(x, sec)
    elif mode == "mid":  # stabiel middenstuk voor drones
        s = len(x) // 3; y = x[s:s + n]
    if len(y) < n:
        y = y + [0.0] * (n - len(y))
    if loop:  # crossfade kop/staart zodat loop-mode klikvrij rondgaat
        f = int(0.08 * SR)
        for k in range(f):
            a = k / f
            y[k] = y[k] * a + y[-f + k] * (1 - a)
        y = y[:-f]
    else:
        f = min(len(y), int(0.005 * SR))
        for k in range(f):
            y[k] *= k / f
            y[-f + k] *= (f - k) / f
        # zachte uitfade over laatste 15% tegen abrupte afkap
        t = int(0.15 * len(y))
        for k in range(t):
            y[-t + k] *= 1.0 - 0.7 * (k / t)
    pk = max(abs(v) for v in y) or 1.0
    return [max(-32767, min(32767, int(round(v / pk * gain * 32767)))) for v in y]

# (slotnaam, bron, sec, mode, loop, gain) -- slots 0-7 = tracks 1-8, 8-15 via CC19-locks
SAMPLES = [
    ("ACID",    "15_synth_acid_burp_Fm.wav",               0.45, "onset", False, 0.89),
    ("FMMETAL", "17_synth_FM_dissonant_metal.wav",         0.50, "onset", False, 0.85),
    ("PIPE",    "01_foley_steel_pipe_impact.wav",          0.55, "onset", False, 0.89),
    ("CHAIN",   "02_foley_chain_rattle.wav",               0.50, "onset", False, 0.80),
    ("STEAM",   "05_machine_steam_pneumatic.wav",          0.55, "best",  False, 0.80),
    ("GLITCH",  "08_glitch_broken_electronics.wav",        0.45, "best",  False, 0.80),
    ("DRONE",   "10_atmosphere_dark_drone_20s.wav",        0.68, "mid",   True,  0.70),
    ("SCREECH", "13_synth_screech_rising.wav",             0.90, "end",   False, 0.75),
    ("ACIDHOT", "16_synth_acid_burp_Fm_hot.wav",           0.45, "onset", False, 0.89),
    ("DOOR",    "03_foley_heavy_steel_door.wav",           0.55, "onset", False, 0.89),
    ("GRIND",   "04_foley_angle_grinder.wav",              0.50, "best",  False, 0.75),
    ("PRESS",   "07_machine_heavy_press.wav",              0.55, "best",  False, 0.85),
    ("ARCS",    "09_glitch_electric_arcs.wav",             0.45, "best",  False, 0.80),
    ("HALL",    "12_atmosphere_concrete_factory_hall.wav", 0.68, "mid",   True,  0.70),
    ("HARSH",   "14_synth_screech_harsh.wav",              0.50, "best",  False, 0.75),
    ("GHOST",   "19_vocal_texture_reverse_ghost.wav",      0.80, "end",   False, 0.80),
]
lines = ["/* Dark Matter Patterns 0.3 samples, 22050 Hz 16-bit mono (gen_dm_patterns03.py; prive test, rechten onbekend) */",
         '#include "samples.h"', ""]
table, total = [], 0
for idx, (name, fn, sec, mode, loop, gain) in enumerate(SAMPLES):
    q = excerpt(fn, sec, mode, loop, gain)
    total += len(q)
    lines.append(f"static const int16_t s{idx}[{len(q)}] = {{")
    for k in range(0, len(q), 16):
        lines.append("    " + ", ".join(map(str, q[k:k + 16])) + ",")
    lines.append("};")
    table.append(f'    {{s{idx}, {len(q)}u, "{name}"}},')
    print(idx, name, fn, f"{len(q)/SR:.2f}s")
lines += ["", "const smp_t SMP[SMP_N] = {"] + table + ["};", ""]
open(sys.argv[1], "w").write("\n".join(lines))
print("ok", total, "waarden,", total * 2, "Bytes,", f"{total/SR:.2f}s totaal")
