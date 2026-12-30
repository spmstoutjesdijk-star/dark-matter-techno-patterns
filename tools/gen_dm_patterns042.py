#!/usr/bin/env python3
"""DM-AMPER-P 0.4.2: echte industriële techno-sounds (privé test).
Kern = eigen synthese gestemd op F (CC16-locks: 64=F 72=Ab 82=C 90=Eb 95=F+12):
acid303, FM-metal stab, distorted Fm-chord stab, squelch. Stephans pack
(mp3-files.zip, rechten onbekend) alleen zwaar bewerkt als laag: bandpass/
resonantie, saturatie, bitcrush, korte envelopes, pitch-shift naar F.
Geen letterlijke foley meer. 16 slots, 22050 Hz mono. Gebruik: OUT.c"""
import math, os, struct, sys, wave
import numpy as np

SR = 22050
SRC = os.path.join(os.path.dirname(__file__), "..", "..", "samples-patterns03")
rng = np.random.default_rng(7)
F1, F2, F3 = 43.65, 87.31, 174.61
AB2, C3, EB3 = 103.83, 130.81, 155.56

def load(fn):
    w = wave.open(os.path.join(SRC, fn)); n = w.getnframes()
    return np.array(struct.unpack("<%dh" % n, w.readframes(n)), dtype=float) / 32767.0

def onset(x, thr=0.02):
    i = np.argmax(np.abs(x) > thr)
    return max(0, int(i) - int(0.005 * SR))

def excerpt(fn, sec, mode="onset"):
    x = load(fn); n = int(sec * SR)
    if mode == "onset": y = x[onset(x):onset(x) + n]
    elif mode == "end": y = x[-n:]
    elif mode == "mid": s = len(x) // 3; y = x[s:s + n]
    else:  # best RMS window
        step = SR // 20; best, bi = -1, 0
        for i in range(0, max(1, len(x) - n), step):
            e = float(np.mean(x[i:i + n:7] ** 2))
            if e > best: best, bi = e, i
        y = x[bi:bi + n]
    return np.pad(y, (0, max(0, n - len(y))))[:n]

def biquad(x, kind, fc, q=0.707):
    w = 2 * math.pi * fc / SR; a = math.sin(w) / (2 * q); c = math.cos(w)
    if kind == "lp": b0, b1, b2 = (1 - c) / 2, 1 - c, (1 - c) / 2
    elif kind == "hp": b0, b1, b2 = (1 + c) / 2, -(1 + c), (1 + c) / 2
    else: b0, b1, b2 = a, 0, -a  # bp (constant skirt)
    a0, a1, a2 = 1 + a, -2 * c, 1 - a
    y = np.zeros_like(x); x1 = x2 = y1 = y2 = 0.0
    for i, v in enumerate(x):
        o = (b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0
        x2, x1, y2, y1 = x1, v, y1, o; y[i] = o
    return y

def sat(x, drive=2.0): return np.tanh(drive * x) / math.tanh(drive)
def crush(x, bits=6, hold=3):
    q = 2 ** bits
    y = np.round(x * q) / q
    if hold > 1:
        y = np.repeat(y[::hold], hold)[:len(x)]
    return y
def pitch(x, ratio):  # resample: ratio>1 = hoger
    idx = np.arange(0, len(x), ratio)
    return np.interp(idx, np.arange(len(x)), x)
def env(n, atk=0.003, dec=0.15, hold=0.0):
    t = np.arange(n) / SR
    return np.minimum(1, t / atk) * np.exp(-np.maximum(0, t - hold) / dec)
def norm(x, gain=0.89):
    pk = np.max(np.abs(x)) or 1.0
    return x / pk * gain
def finish(x, gain=0.89, loop=False):
    x = np.array(x, dtype=float)
    if loop:
        f = int(0.08 * SR); a = np.linspace(0, 1, f)
        x[:f] = x[:f] * a + x[-f:] * (1 - a); x = x[:-f]
    else:
        f = int(0.004 * SR); x[:f] *= np.linspace(0, 1, f); x[-f:] *= np.linspace(1, 0, f)
    return np.clip(np.round(norm(x, gain) * 32767), -32767, 32767).astype(int)

def acid(sec=0.42, f0=F2, hot=False):
    n = int(sec * SR); t = np.arange(n) / SR
    ph = f0 * t
    saw = 2 * (ph - np.floor(ph + 0.5))
    sq = np.sign(np.sin(2 * np.pi * ph)) * 0.6
    x = saw + (0.5 if hot else 0.25) * sq
    # resonant LP met env-sweep (state-variable, fc daalt)
    lp = bp = 0.0; y = np.zeros(n)
    for i in range(n):
        fc = 220 + (3200 if hot else 2400) * math.exp(-t[i] / 0.07)
        f = 2 * math.sin(math.pi * min(fc, 9000) / SR); q = 0.28 if hot else 0.35
        lp += f * bp; hp = x[i] - lp - q * bp; bp += f * hp; y[i] = lp
    burp = biquad(excerpt("16_synth_acid_burp_Fm_hot.wav" if hot else "15_synth_acid_burp_Fm.wav", sec), "lp", 900)
    return sat(y * 1.2, 1.4 if hot else 1.1) * env(n, dec=0.18) + 0.30 * burp * env(n, dec=0.13)

def fm_stab(sec=0.44, f0=F3, ratio=1.5, layer="01_foley_steel_pipe_impact.wav"):
    n = int(sec * SR); t = np.arange(n) / SR; y = np.zeros(n)
    for m, a, d in [(1, 1, .22), (2.76, .55, .14), (5.4, .35, .08), (8.93, .2, .045), (13.3, .1, .025)]:
        y += a * np.sin(2 * np.pi * f0 * m * t + 3.0 * np.exp(-t / 0.025) * np.sin(2 * np.pi * f0 * ratio * t)) * np.exp(-t / d)
    pipe = biquad(excerpt(layer, sec), "bp", f0 * 8, q=6)  # alleen metalen ring, geen impact-foley
    return sat(y * 0.75, 1.2) * env(n, dec=0.26) + 0.35 * pipe * env(n, dec=0.15)

def chord(sec=0.58, notes=(F2, AB2, C3, EB3), layer="03_foley_heavy_steel_door.wav"):
    n = int(sec * SR); t = np.arange(n) / SR; y = np.zeros(n)
    for f0 in notes:
        for det in (0.998, 1.002):
            ph = f0 * det * t
            y += 2 * (ph - np.floor(ph + 0.5)) + 0.4 * np.sign(np.sin(2 * np.pi * ph))
    y = biquad(sat(y * 0.28, 1.8), "lp", 2000)
    y = biquad(y, "hp", 70)
    door = biquad(excerpt(layer, sec), "lp", 500)  # industrieel gewicht onder het akkoord
    return y * env(n, atk=0.004, dec=0.30, hold=0.05) + 0.30 * door * env(n, dec=0.22)

def squelch(sec=0.36):
    n = int(sec * SR); t = np.arange(n) / SR
    x = np.sign(np.sin(2 * np.pi * F3 * t))
    lp = bp = 0.0; y = np.zeros(n)
    for i in range(n):
        fc = 500 + 2600 * math.exp(-t[i] / 0.05) + 700 * math.sin(2 * math.pi * 9 * t[i])
        f = 2 * math.sin(math.pi * max(120, min(fc, 8000)) / SR)
        lp += f * bp; hp = x[i] - lp - 0.22 * bp; bp += f * hp; y[i] = bp
    arcs = crush(biquad(excerpt("09_glitch_electric_arcs.wav", sec, "best"), "bp", 2000, q=3), 6, 3)
    return sat(y * 1.15, 1.3) * env(n, dec=0.15) + 0.20 * arcs * env(n, dec=0.10)

def metal_hit(sec=0.24):
    n = int(sec * SR); t = np.arange(n) / SR
    chain = biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 1397, q=8)   # F6-resonantie
    grind = biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 2093, q=8)  # C7
    ping = np.sin(2 * np.pi * 698.46 * t + 2.5 * np.exp(-t / 0.02) * np.sin(2 * np.pi * 1046.5 * t)) * np.exp(-t / 0.07)
    return crush(chain * 1.05 + grind * 0.7, 7, 2) * env(n, dec=0.075) + 0.5 * ping

def dark_drone(sec=0.68):
    n = int(sec * SR); t = np.arange(n) / SR
    y = (np.sin(2 * np.pi * F1 * t) + 0.8 * np.sin(2 * np.pi * F2 * t)
         + 0.45 * np.sin(2 * np.pi * AB2 * t) + 0.3 * np.sin(2 * np.pi * C3 * t + 0.5 * np.sin(2 * np.pi * 0.6 * t)))
    hum = pitch(excerpt("06_machine_transformer_hum.wav", sec + 0.2, "mid"), 50.0 / F1)[:n]  # 50 Hz -> F1
    y = biquad(y + 0.35 * hum, "lp", 420)
    return sat(y, 1.0)

def texture(sec=0.68):
    hall = biquad(excerpt("12_atmosphere_concrete_factory_hall.wav", sec, "mid"), "lp", 1600)
    steam = biquad(excerpt("05_machine_steam_pneumatic.wav", sec, "best"), "hp", 3500)
    n = int(sec * SR); t = np.arange(n) / SR
    return (hall * 0.95 + steam * 0.30) * (0.75 + 0.25 * np.sin(2 * np.pi * 0.8 * t))

def screech(sec=0.85, fn="13_synth_screech_rising.wav"):
    x = excerpt(fn, sec, "end")
    y = biquad(x, "bp", 2200, q=1.2)
    n = len(y); t = np.arange(n) / SR
    return sat(y * 1.0, 1.5) * np.minimum(1, t / 0.25) * env(n, atk=0.25, dec=0.5)

def glitch_metal(sec=0.26):
    n = int(sec * SR); t = np.arange(n) / SR
    g = crush(biquad(excerpt("08_glitch_broken_electronics.wav", sec, "best"), "bp", 1661, q=6), 6, 3)  # Ab6
    ping = np.sin(2 * np.pi * 830.61 * t) * np.exp(-t / 0.05)  # Ab5
    return g * env(n, dec=0.07) + 0.45 * ping

def press_stab(sec=0.42):
    n = int(sec * SR); t = np.arange(n) / SR
    ph = F2 * t
    stab = biquad(sat((2 * (ph - np.floor(ph + 0.5))) * 0.65, 1.7), "lp", 1400) * env(n, dec=0.20)
    press = biquad(excerpt("07_machine_heavy_press.wav", sec), "lp", 380)
    return stab + 0.4 * press * env(n, dec=0.14)

def hall_drone(sec=0.68):
    n = int(sec * SR); t = np.arange(n) / SR
    hall = biquad(pitch(excerpt("12_atmosphere_concrete_factory_hall.wav", sec + 0.2, "mid"), 62.0 / F2)[:n], "lp", 900)
    y = 0.7 * np.sin(2 * np.pi * F2 * t) + 0.4 * np.sin(2 * np.pi * EB3 * t)
    return biquad(y, "lp", 600) + 0.45 * hall

def ghost(sec=0.70):
    x = biquad(excerpt("19_vocal_texture_reverse_ghost.wav", sec, "end"), "bp", 720, q=1.5)
    n = len(x); t = np.arange(n) / SR
    return x * np.minimum(1, t / 0.2) + 0.25 * np.sin(2 * np.pi * F2 * t) * np.minimum(1, t / 0.3)

SAMPLES = [  # slots 0-7 = tracks 1-8, 8-15 via CC19-locks
    ("ACID303", finish(acid(), 0.50)),
    ("FMSTAB",  finish(fm_stab(), 0.50)),
    ("INDCHORD", finish(chord(), 0.50)),
    ("SQUELCH", finish(squelch(), 0.50)),
    ("METALHIT", finish(metal_hit(), 0.50)),
    ("DARKDRN", finish(dark_drone(), 0.50, loop=True)),
    ("TEXTURE", finish(texture(), 0.46, loop=True)),
    ("SCREECH", finish(screech(), 0.50)),
    ("ACIDHOT", finish(acid(hot=True), 0.50)),
    ("FMSTAB2", finish(fm_stab(ratio=2.01, layer="17_synth_FM_dissonant_metal.wav"), 0.50)),
    ("CHORD2",  finish(chord(notes=(F2, C3, EB3, 207.65), layer="07_machine_heavy_press.wav"), 0.50)),
    ("GLTCHMTL", finish(glitch_metal(), 0.50)),
    ("PRESSSTB", finish(press_stab(), 0.50)),
    ("HALLDRN", finish(hall_drone(), 0.50, loop=True)),
    ("HARSH",   finish(screech(0.45, "14_synth_screech_harsh.wav"), 0.50)),
    ("GHOSTTX", finish(ghost(), 0.46)),
]
lines = ["/* Dark Matter Patterns 0.4.2 samples, 22050 Hz 16-bit mono (gen_dm_patterns042.py; prive test) */",
         '#include "samples.h"', ""]
table, total = [], 0
for idx, (name, q) in enumerate(SAMPLES):
    total += len(q)
    lines.append(f"static const int16_t s{idx}[{len(q)}] = {{")
    for k in range(0, len(q), 16):
        lines.append("    " + ", ".join(map(str, q[k:k + 16])) + ",")
    lines.append("};")
    table.append(f'    {{s{idx}, {len(q)}u, "{name}"}},')
    print(idx, name, f"{len(q)/SR:.2f}s")
lines += ["", "const smp_t SMP[SMP_N] = {"] + table + ["};", ""]
open(sys.argv[1], "w").write("\n".join(lines))
print("ok", total, "waarden,", total * 2, "Bytes,", f"{total/SR:.2f}s totaal")
