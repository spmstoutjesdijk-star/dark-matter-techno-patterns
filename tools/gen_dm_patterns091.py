#!/usr/bin/env python3
"""DM-AMPER-P 0.9.1: alleen INDCHORD vervangen door STEELPAD (privé test).
de maker: 0.9 bijna goed, maar INDCHORD geen mooi geluid. Nieuw op
slot 2 / spoor 3: donkere holle industriële pad/stab, één gestemde
F-toon (geen vol distorted akkoord), FM/staalresonantie uit zijn
pack als laag, trage attack/beweging, donker lowpass, lichte
saturatie, geen distortion-wash. Rest samples exact als 0.9
(percussie, BASSLN, acid). CHORD2-slot bestaat niet meer (slot 10
is TOMF-percussie sinds 0.7), dus geen variant-slot.
0.9: meer percussie + aparte rolling bassline.
de maker: percussie in 0.8 te weinig; bassline erbij, anders dan de
303 acid bass. Slot 9 (was FMSTAB2) wordt BASSLN: diepe ronde
sub-bass (sine F1 + F2-harmonische, lichte saturatie, LP, geen
resonantie/squelch), gespeeld op spoor 8 via pattern-CC19=9,
off-beat/rolling in F mineur. Rest samples exact als 0.7/0.8.
0.6 samenhangend maar te leeg/braaf (de maker). Motief/samenhang van
0.6 behouden, voller en rauwer: saturatie/resonantie een stap omhoog,
sample-peaks 0.42->0.48, schone gain (geen flinke oversturing).
de maker: meer percussie, geen kicks, ratelende trommeltjes. Nieuw:
TOMF (synth-tom in F, pitch-drop, staallaag) en RATTLE (chain/steam/
grinder als shaker-ratel) in slots 10/12 (was chord2/press-stab),
gespeeld via CC19-locks op het metalhit-spoor, met retrigs.
Alle gestemde lagen strikt F mineur (F/Ab/C/Eb).
Kern = eigen synthese gestemd op F (CC16-locks: 64=F 72=Ab 82=C 90=Eb 95=F+12):
acid303, FM-metal stab, distorted Fm-chord stab, squelch. de makers pack
(eigen samples van de maker) alleen zwaar bewerkt als laag: bandpass/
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

def fold(x, amt=2.2):
    """Wavefolding: extra harmonischen/metaal, geen volume-oversturing."""
    return np.sin(amt * x)

def ring(x, fc, t, mix=0.45):
    """Ring-mod-achtige inharmonische zijbanden erbij mengen."""
    return (1.0 - mix) * x + mix * x * np.sin(2 * np.pi * fc * t)


def acid(sec=0.42, f0=F2, hot=False):
    n = int(sec * SR); t = np.arange(n) / SR
    ph = f0 * t
    saw = 2 * (ph - np.floor(ph + 0.5))
    sq = np.sign(np.sin(2 * np.pi * ph)) * 0.6
    sub = np.sin(2 * np.pi * (f0 / 2) * t) * 0.55
    x = fold((saw + (0.55 if hot else 0.35) * sq) * 0.85, 3.3 if hot else 2.6) + sub
    # agressieve resonantie-squelch: hoge piek, snelle env, donkere basis
    lp = bp = 0.0; y = np.zeros(n)
    for i in range(n):
        fc = 140 + (5600 if hot else 4200) * math.exp(-t[i] / 0.045)
        f = 2 * math.sin(math.pi * min(fc, 9500) / SR); q = 0.09 if hot else 0.13
        lp += f * bp; hp = x[i] - lp - q * bp; bp += f * hp; y[i] = lp + 0.38 * bp
    burp = biquad(excerpt("16_synth_acid_burp_Fm_hot.wav" if hot else "15_synth_acid_burp_Fm.wav", sec), "lp", 800)
    return sat(y * 1.15, 2.5 if hot else 2.0) * env(n, dec=0.16) + 0.45 * burp * env(n, dec=0.11)

def fm_stab(sec=0.44, f0=F3, ratio=1.5, layer="01_foley_steel_pipe_impact.wav"):
    n = int(sec * SR); t = np.arange(n) / SR; y = np.zeros(n)
    # veel inharmonische FM-partials, harde korte aanslag
    for m, a, d in [(1, 1, .20), (2.76, .72, .13), (4.07, .52, .09), (5.4, .46, .07),
                    (7.91, .34, .045), (11.3, .23, .030), (16.7, .15, .018)]:
        y += a * np.sin(2 * np.pi * f0 * m * t
                        + 6.0 * np.exp(-t / 0.018) * np.sin(2 * np.pi * f0 * ratio * t)) * np.exp(-t / d)
    y = ring(y, f0 * 3.41, t, 0.42)
    # staal uit de makers pack als gestemde resonantielaag, hoorbaar metaal
    steel = (0.85 * biquad(excerpt(layer, sec), "bp", f0 * 8, q=4)
             + 0.50 * biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 1397, q=5)
             + 0.38 * biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 2093, q=6))
    return sat(y * 0.7, 2.1) * env(n, atk=0.001, dec=0.24) + 0.62 * steel * env(n, atk=0.001, dec=0.13)

def steel_pad(sec=0.58):
    """Donkere holle industriële pad/stab: één gestemde F-toon.
    Sine/triangle F2 met holle kwint/octaaf-harmonischen (C3/F3),
    lichte detune-beating voor trage beweging, inharmonische
    FM-staalpartialen die zacht wegsterven, staalresonantie uit
    de makers pack (pipe/door) als bandpass-laag op F-harmonischen.
    Trage attack, donker lowpass, lichte saturatie; geen akkoord,
    geen distortion-wash. Tune-lock op stap 8 zet hem op Ab."""
    n = int(sec * SR); t = np.arange(n) / SR
    y = (np.sin(2 * np.pi * F2 * 0.9985 * t) + np.sin(2 * np.pi * F2 * 1.0015 * t)
         + 0.55 * np.sin(2 * np.pi * C3 * t + 0.6 * np.sin(2 * np.pi * 0.9 * t))
         + 0.42 * np.sin(2 * np.pi * F3 * t)
         + 0.16 * np.sin(2 * np.pi * F3 * 2 * t) * np.exp(-t / 0.22))
    # FM-staal: inharmonische partialen, zacht en langzaam stervend
    for m, a, d in [(2.76, .20, .30), (4.07, .13, .20), (5.40, .09, .14), (7.91, .05, .08)]:
        y += a * np.sin(2 * np.pi * F2 * m * t
                        + 2.5 * np.exp(-t / 0.09) * np.sin(2 * np.pi * F2 * 1.5 * t)) * np.exp(-t / d)
    y = biquad(sat(y * 0.55, 1.25), "lp", 820)          # donker, lichte saturatie
    y = biquad(y, "hp", 52)
    # staal uit de makers pack als gestemde resonantielaag (geen foley)
    steel = (0.42 * biquad(excerpt("01_foley_steel_pipe_impact.wav", sec), "bp", 349.23, q=6)
             + 0.30 * biquad(excerpt("03_foley_heavy_steel_door.wav", sec), "bp", 698.46, q=6)
             + 0.20 * biquad(excerpt("17_synth_FM_dissonant_metal.wav", sec, "best"), "bp", 1046.5, q=7))
    move = 0.82 + 0.18 * np.sin(2 * np.pi * 1.1 * t)    # trage beweging
    return (y * move + steel * np.exp(-t / 0.26)) * env(n, atk=0.075, dec=0.42, hold=0.05)

def squelch(sec=0.36):
    n = int(sec * SR); t = np.arange(n) / SR
    ph = F3 * t
    x = fold(np.sign(np.sin(2 * np.pi * ph)) * 0.8 + 0.5 * (2 * (ph - np.floor(ph + 0.5))), 2.0)
    lp = bp = 0.0; y = np.zeros(n)
    for i in range(n):
        fc = 380 + 3600 * math.exp(-t[i] / 0.04) + 900 * math.sin(2 * np.pi * 11 * t[i])
        f = 2 * math.sin(math.pi * max(100, min(fc, 9000)) / SR)
        lp += f * bp; hp = x[i] - lp - 0.12 * bp; bp += f * hp; y[i] = bp + 0.4 * lp
    arcs = crush(biquad(excerpt("09_glitch_electric_arcs.wav", sec, "best"), "bp", 1900, q=2.5), 4, 5)
    gl = crush(biquad(excerpt("08_glitch_broken_electronics.wav", sec, "best"), "bp", 1661, q=4), 4, 6)
    return sat(y * 1.1, 2.2) * env(n, dec=0.14) + (0.38 * arcs + 0.22 * gl) * env(n, dec=0.09)

def metal_hit(sec=0.28):
    n = int(sec * SR); t = np.arange(n) / SR
    chain = biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 1397, q=4)    # F6
    grind = biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 2093, q=4)  # C7
    pipe = biquad(excerpt("01_foley_steel_pipe_impact.wav", sec), "bp", 2794, q=5)      # F7
    ping = np.sin(2 * np.pi * 698.46 * t + 5.0 * np.exp(-t / 0.015) * np.sin(2 * np.pi * 1046.5 * t)) * np.exp(-t / 0.06)
    ping = ring(ping, 698.46 * 2.76, t, 0.4)
    return crush(chain * 1.5 + grind * 1.1 + pipe * 0.9, 4, 4) * env(n, atk=0.001, dec=0.07) + 0.55 * ping

def dark_drone(sec=0.68):
    n = int(sec * SR); t = np.arange(n) / SR
    y = (np.sin(2 * np.pi * F1 * 0.998 * t) + np.sin(2 * np.pi * F1 * 1.002 * t)
         + 0.85 * np.sin(2 * np.pi * F2 * t) + 0.5 * np.sin(2 * np.pi * AB2 * t)
         + 0.3 * np.sin(2 * np.pi * C3 * t + 0.8 * np.sin(2 * np.pi * 0.6 * t)))
    hum = pitch(excerpt("06_machine_transformer_hum.wav", sec + 0.2, "mid"), 50.0 / F1)[:n]
    sub = biquad(excerpt("11_atmosphere_sub_drone_20s.wav", sec, "mid"), "lp", 180)
    y = biquad(y + 0.7 * hum + 0.55 * sub, "lp", 330)   # donkerder/dreigender
    return sat(y, 1.9) * (0.85 + 0.15 * np.sin(2 * np.pi * 0.7 * t))

def texture(sec=0.68):
    hall = biquad(excerpt("12_atmosphere_concrete_factory_hall.wav", sec, "mid"), "lp", 950)
    steam = biquad(excerpt("05_machine_steam_pneumatic.wav", sec, "best"), "hp", 3000)
    grind = biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 800, q=1.0)
    hum = biquad(pitch(excerpt("06_machine_transformer_hum.wav", sec + 0.2, "mid"), 50.0 / F1)[:len(hall)], "lp", 280)
    n = int(sec * SR); t = np.arange(n) / SR
    return sat(hall * 1.1 + steam * 0.45 + grind * 0.28 + hum * 0.35, 1.6) * (0.72 + 0.28 * np.sin(2 * np.pi * 0.8 * t))

def screech(sec=0.85, fn="13_synth_screech_rising.wav"):
    x = excerpt(fn, sec, "end")
    y = biquad(x, "bp", 1700, q=0.9)
    n = len(y); t = np.arange(n) / SR
    return sat(ring(fold(y * 0.9, 1.8), 317, t, 0.3), 2.1) * np.minimum(1, t / 0.25) * env(n, atk=0.25, dec=0.5)

def glitch_metal(sec=0.26):
    n = int(sec * SR); t = np.arange(n) / SR
    g = crush(biquad(excerpt("08_glitch_broken_electronics.wav", sec, "best"), "bp", 1661, q=4), 4, 6)
    arcs = crush(biquad(excerpt("09_glitch_electric_arcs.wav", sec, "best"), "bp", 2093, q=4), 4, 5)
    ping = np.sin(2 * np.pi * 830.61 * t + 4.0 * np.exp(-t / 0.012) * np.sin(2 * np.pi * 1244.5 * t)) * np.exp(-t / 0.045)
    return (g + 0.6 * arcs) * env(n, atk=0.001, dec=0.065) + 0.5 * ring(ping, 830.61 * 2.76, t, 0.4)

def press_stab(sec=0.42):
    n = int(sec * SR); t = np.arange(n) / SR
    ph = F2 * t
    stab = biquad(sat(fold((2 * (ph - np.floor(ph + 0.5))) * 0.8, 2.2), 2.5), "lp", 1050) * env(n, dec=0.19)
    press = biquad(excerpt("07_machine_heavy_press.wav", sec), "lp", 340)
    door = biquad(excerpt("03_foley_heavy_steel_door.wav", sec), "bp", 349, q=3)
    return stab + (0.65 * press + 0.3 * door) * env(n, dec=0.13)

def hall_drone(sec=0.68):
    n = int(sec * SR); t = np.arange(n) / SR
    hall = biquad(pitch(excerpt("12_atmosphere_concrete_factory_hall.wav", sec + 0.2, "mid"), 62.0 / F2)[:n], "lp", 700)
    hum = pitch(excerpt("06_machine_transformer_hum.wav", sec + 0.2, "mid"), 50.0 / F1)[:n]
    y = 0.75 * np.sin(2 * np.pi * F2 * t) + 0.45 * np.sin(2 * np.pi * C3 * t) + 0.3 * np.sin(2 * np.pi * AB2 * t)
    return sat(biquad(y, "lp", 480) + 0.55 * hall + 0.4 * biquad(hum, "lp", 260), 1.5)

def ghost(sec=0.70):
    x = biquad(excerpt("19_vocal_texture_reverse_ghost.wav", sec, "end"), "bp", 600, q=1.2)
    n = len(x); t = np.arange(n) / SR
    return sat(x, 1.4) * np.minimum(1, t / 0.2) + (0.3 * np.sin(2 * np.pi * F2 * t)
           + 0.15 * np.sin(2 * np.pi * AB2 * t)) * np.minimum(1, t / 0.3)


def tom(sec=0.30):
    """Ratelend trommeltje: synth-tom gestemd op F3, pitch-drop naar F2,
    noise-klik + staalresonantie. Geen kick: kort, hoog, melodisch in F."""
    n = int(sec * SR); t = np.arange(n) / SR
    f = F2 + (F3 - F2) * np.exp(-t / 0.045)
    ph = np.cumsum(f) / SR
    y = np.sin(2 * np.pi * ph) + 0.45 * np.sin(2 * np.pi * ph * 2.76) * np.exp(-t / 0.05)
    y = ring(y, F3 * 3.41, t, 0.25)
    klik = biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 2093, q=3)
    steel = biquad(excerpt("01_foley_steel_pipe_impact.wav", sec), "bp", 1397, q=5)
    return sat(y, 1.9) * env(n, atk=0.001, dec=0.11) + (0.35 * klik + 0.30 * steel) * env(n, atk=0.001, dec=0.05)

def rattle(sec=0.22):
    """Chain-rattle/shaker: chain + steam + grinder, hoog gefilterd,
    kort en droog zodat retrigs als ratel klinken. Geen kick, geen hat-groove."""
    n = int(sec * SR); t = np.arange(n) / SR
    chain = biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 2093, q=2.5)
    steam = biquad(excerpt("05_machine_steam_pneumatic.wav", sec, "best"), "hp", 3400)
    grind = biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 2794, q=4)
    return crush(chain * 1.4 + steam * 0.7 + grind * 0.8, 6, 2) * env(n, atk=0.001, dec=0.055)


def bassline(sec=0.36):
    """Aparte bassline, bewust anders dan de 303: diep, rond, donker.
    Sine-sub F1 + zachte F2-harmonische, lichte saturatie, laag
    gefilterd, geen resonantie en geen squelch. Tune-locks zetten
    hem op F/Ab/C/Eb; rolling off-beat onder de Beats-kick."""
    n = int(sec * SR); t = np.arange(n) / SR
    y = (np.sin(2 * np.pi * F1 * t) + 0.62 * np.sin(2 * np.pi * F2 * t)
         + 0.18 * np.sin(2 * np.pi * F2 * 3 * t) * np.exp(-t / 0.05))
    y = biquad(sat(y, 1.6), "lp", 300)
    return y * env(n, atk=0.004, dec=0.16, hold=0.02)

# Sample-peaks 0.48 (0.6: 0.42): harder, maar rauw uit klankkleur, niet uit oversturing.
SAMPLES = [  # slots 0-7 = tracks 1-8, 8-15 via CC19-locks
    ("ACID303", finish(acid(), 0.48)),
    ("FMSTAB",  finish(fm_stab(), 0.48)),
    ("STEELPAD", finish(steel_pad(), 0.48)),
    ("SQUELCH", finish(squelch(), 0.48)),
    ("METALHIT", finish(metal_hit(), 0.48)),
    ("DARKDRN", finish(dark_drone(), 0.48, loop=True)),
    ("TEXTURE", finish(texture(), 0.44, loop=True)),
    ("SCREECH", finish(screech(), 0.48)),
    ("ACIDHOT", finish(acid(hot=True), 0.48)),
    ("BASSLN",  finish(bassline(), 0.52)),
    ("TOMF",    finish(tom(), 0.48)),
    ("GLTCHMTL", finish(glitch_metal(), 0.48)),
    ("RATTLE",  finish(rattle(), 0.48)),
    ("HALLDRN", finish(hall_drone(), 0.48, loop=True)),
    ("HARSH",   finish(screech(0.45, "14_synth_screech_harsh.wav"), 0.48)),
    ("GHOSTTX", finish(ghost(), 0.44)),
]
lines = ["/* Dark Matter Patterns 0.9.1 samples, 22050 Hz 16-bit mono (gen_dm_patterns091.py; prive test) */",
         '#include "samples.h"', ""]
table, total = [], 0
for idx, (name, q) in enumerate(SAMPLES):
    total += len(q)
    lines.append(f"static const int16_t s{idx}[{len(q)}] = {{")
    for k in range(0, len(q), 16):
        lines.append("    " + ", ".join(map(str, q[k:k + 16])) + ",")
    lines.append("};")
    table.append(f'    {{s{idx}, {len(q)}u, "{name}"}},')
    spec = np.abs(np.fft.rfft(np.array(q, dtype=float) * np.hanning(len(q))))
    print(idx, name, f"{len(q)/SR:.2f}s", f"FFT-piek {np.argmax(spec) * SR / len(q):.1f} Hz",
          f"peak {np.max(np.abs(q))/32767:.3f}")
lines += ["", "const smp_t SMP[SMP_N] = {"] + table + ["};", ""]
open(sys.argv[1], "w").write("\n".join(lines))
print("ok", total, "waarden,", total * 2, "Bytes,", f"{total/SR:.2f}s totaal")
