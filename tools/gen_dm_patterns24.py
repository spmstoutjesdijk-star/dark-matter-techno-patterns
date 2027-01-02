#!/usr/bin/env python3
"""DM-AMPER-P 2.4 TEST (2027-01-02): Stephan testte Patterns 2.3 op
hardware: "de FMstab vind ik niet zo'n mooi geluid", daarna
"FMSTAB te schel/metalig". ALLEEN FMSTAB herwerkt t.o.v. 2.3:
donkere ronde korte techno-stab in F mineur (F/Ab/C, vol midden,
LP-sweep omlaag, lichte saturatie, industrieel randje uit lage
press-body), GEEN scherp staal/ketting/pijp-hoog, geen ring/fold-
metaal. Alle andere samples exact als 2.3. Halverwege: niet
braaf/schoon, wel mooi; piek gelijk aan 2.3, RMS iets lager, geen kick.
Eigen synthese + Stephans samples, GEEN DanZai-materiaal, geen audio
uit referentievideo's. Basis-generator was 1.2, daarvoor 1.1:
DM-AMPER-P 1.1 TEST: Ah Dek-klankkleuren naast goedgekeurde 1.0.
Eigen synthese + Stephans samples, GEEN audio uit video. Benadering
van Ghost Obelisks/THE TOWER-wereld: donkere industriële kolommen,
spaarzame lagen, holle FM-staalstabs, trage filterbeweging, diepe
drone/texture, droge ratelpercussie. Speelwijze/stappen/route exact
1.0; alleen samples veranderen. Basis-generator was 0.9.1:
DM-AMPER-P 0.9.1: alleen INDCHORD vervangen door STEELPAD (privé test).
Stephan: 0.9 bijna goed, maar INDCHORD geen mooi geluid. Nieuw op
slot 2 / spoor 3: donkere holle industriële pad/stab, één gestemde
F-toon (geen vol distorted akkoord), FM/staalresonantie uit zijn
pack als laag, trage attack/beweging, donker lowpass, lichte
saturatie, geen distortion-wash. Rest samples exact als 0.9
(percussie, BASSLN, acid). CHORD2-slot bestaat niet meer (slot 10
is TOMF-percussie sinds 0.7), dus geen variant-slot.
0.9: meer percussie + aparte rolling bassline.
Stephan: percussie in 0.8 te weinig; bassline erbij, anders dan de
303 acid bass. Slot 9 (was FMSTAB2) wordt BASSLN: diepe ronde
sub-bass (sine F1 + F2-harmonische, lichte saturatie, LP, geen
resonantie/squelch), gespeeld op spoor 8 via pattern-CC19=9,
off-beat/rolling in F mineur. Rest samples exact als 0.7/0.8.
0.6 samenhangend maar te leeg/braaf (Stephan). Motief/samenhang van
0.6 behouden, voller en rauwer: saturatie/resonantie een stap omhoog,
sample-peaks 0.42->0.48, schone gain (geen flinke oversturing).
Stephan: meer percussie, geen kicks, ratelende trommeltjes. Nieuw:
TOMF (synth-tom in F, pitch-drop, staallaag) en RATTLE (chain/steam/
grinder als shaker-ratel) in slots 10/12 (was chord2/press-stab),
gespeeld via CC19-locks op het metalhit-spoor, met retrigs.
Alle gestemde lagen strikt F mineur (F/Ab/C/Eb).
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
    sq = np.sign(np.sin(2 * np.pi * ph)) * 0.75
    sub = np.sin(2 * np.pi * (f0 / 2) * t) * 0.70
    x = fold((saw * 0.72 + (0.62 if hot else 0.52) * sq) * 0.85, 3.0 if hot else 2.3) + sub
    # agressieve resonantie-squelch: hoge piek, snelle env, donkere basis
    lp = bp = 0.0; y = np.zeros(n)
    for i in range(n):
        fc = 110 + (4600 if hot else 3300) * math.exp(-t[i] / 0.065)
        f = 2 * math.sin(math.pi * min(fc, 9500) / SR); q = 0.09 if hot else 0.13
        lp += f * bp; hp = x[i] - lp - q * bp; bp += f * hp; y[i] = lp + 0.38 * bp
    burp = biquad(excerpt("16_synth_acid_burp_Fm_hot.wav" if hot else "15_synth_acid_burp_Fm.wav", sec), "lp", 620)
    return sat(y * 1.15, 2.8 if hot else 2.15) * env(n, dec=0.19) + 0.30 * burp * env(n, dec=0.13)

def fm_stab(sec=0.56, f0=F2):
    """2.4: donkere ronde techno-stab, bewust NIET schel/metalig.
    F-mineur akkoord F2/Ab2/C3 + F3 (saw+square, licht detuned),
    LP-sweep 1700->480 Hz, lichte saturatie voor industrieel randje,
    sub F1/F2 voor vol midden/laag, lage press-body uit Stephans
    pack onder 300 Hz. Geen inharmonische staalpartialen, geen
    ring/fold, geen ketting/pijp-hoog."""
    n = int(sec * SR); t = np.arange(n) / SR; y = np.zeros(n)
    for f, a in [(F2, 0.82), (AB2, 0.85), (C3, 0.78), (F3, 0.50)]:
        for det in (0.9985, 1.0015):
            ph = f * det * t
            y += a * 0.5 * (0.78 * (2 * (ph - np.floor(ph + 0.5)))
                            + 0.42 * np.sign(np.sin(2 * np.pi * ph)))
    # donkere LP-sweep (state-variable, laag resonantie)
    lp = bp = 0.0; out = np.zeros(n)
    for i in range(n):
        fc = 700 + 1800 * math.exp(-t[i] / 0.085)
        f_ = 2 * math.sin(math.pi * fc / SR)
        lp += f_ * bp; hp = y[i] - lp - 0.55 * bp; bp += f_ * hp
        out[i] = lp + 0.18 * bp
    sub = 0.30 * np.sin(2 * np.pi * F1 * t) + 0.30 * np.sin(2 * np.pi * F2 * t)
    body = biquad(excerpt("07_machine_heavy_press.wav", sec), "lp", 300)
    x = sat(out * 1.05, 2.15) + sub * np.exp(-t / 0.16) + 0.35 * body * env(n, dec=0.10)
    return biquad(x, "lp", 3200) * env(n, atk=0.002, dec=0.38)

def steel_pad(sec=0.72):
    """Donkere holle industriële pad/stab: één gestemde F-toon.
    Sine/triangle F2 met holle kwint/octaaf-harmonischen (C3/F3),
    lichte detune-beating voor trage beweging, inharmonische
    FM-staalpartialen die zacht wegsterven, staalresonantie uit
    Stephans pack (pipe/door) als bandpass-laag op F-harmonischen.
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
    y = biquad(sat(y * 0.55, 1.90), "lp", 920)          # donker, lichte saturatie
    y = biquad(y, "hp", 52)
    # staal uit Stephans pack als gestemde resonantielaag (geen foley)
    steel = (0.55 * biquad(excerpt("01_foley_steel_pipe_impact.wav", sec), "bp", 349.23, q=6)
             + 0.40 * biquad(excerpt("03_foley_heavy_steel_door.wav", sec), "bp", 698.46, q=6)
             + 0.28 * biquad(excerpt("17_synth_FM_dissonant_metal.wav", sec, "best"), "bp", 1046.5, q=7)
             + 0.18 * biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 1397, q=6))
    move = 0.80 + 0.20 * np.sin(2 * np.pi * 0.75 * t)    # trage beweging
    return (y * move + steel * np.exp(-t / 0.34)) * env(n, atk=0.11, dec=0.52, hold=0.06)

def squelch(sec=0.36):
    n = int(sec * SR); t = np.arange(n) / SR
    ph = F3 * t
    x = fold(np.sign(np.sin(2 * np.pi * ph)) * 0.8 + 0.5 * (2 * (ph - np.floor(ph + 0.5))), 2.0)
    lp = bp = 0.0; y = np.zeros(n)
    for i in range(n):
        fc = 300 + 2700 * math.exp(-t[i] / 0.06) + 650 * math.sin(2 * np.pi * 7 * t[i])
        f = 2 * math.sin(math.pi * max(100, min(fc, 9000)) / SR)
        lp += f * bp; hp = x[i] - lp - 0.12 * bp; bp += f * hp; y[i] = bp + 0.4 * lp
    arcs = crush(biquad(excerpt("09_glitch_electric_arcs.wav", sec, "best"), "bp", 1500, q=2.5), 5, 4)
    gl = crush(biquad(excerpt("08_glitch_broken_electronics.wav", sec, "best"), "bp", 1397, q=4), 5, 5)
    return sat(y * 1.1, 2.9) * env(n, dec=0.17) + (0.46 * arcs + 0.30 * gl) * env(n, dec=0.11)

def metal_hit(sec=0.28):
    n = int(sec * SR); t = np.arange(n) / SR
    chain = biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 1046.5, q=4)
    grind = biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 1568, q=4)
    pipe = biquad(excerpt("01_foley_steel_pipe_impact.wav", sec), "bp", 1397, q=5)
    ping = np.sin(2 * np.pi * 698.46 * t + 5.0 * np.exp(-t / 0.015) * np.sin(2 * np.pi * 1046.5 * t)) * np.exp(-t / 0.06)
    ping = ring(ping, 698.46 * 2.76, t, 0.4)
    return crush(chain * 1.7 + grind * 1.3 + pipe * 1.3, 3, 3) * env(n, atk=0.001, dec=0.085) + 0.60 * ping

def dark_drone(sec=0.68):
    n = int(sec * SR); t = np.arange(n) / SR
    y = (np.sin(2 * np.pi * F1 * 0.998 * t) + np.sin(2 * np.pi * F1 * 1.002 * t)
         + 0.85 * np.sin(2 * np.pi * F2 * t) + 0.5 * np.sin(2 * np.pi * AB2 * t)
         + 0.3 * np.sin(2 * np.pi * C3 * t + 0.8 * np.sin(2 * np.pi * 0.6 * t)))
    hum = pitch(excerpt("06_machine_transformer_hum.wav", sec + 0.2, "mid"), 50.0 / F1)[:n]
    sub = biquad(excerpt("11_atmosphere_sub_drone_20s.wav", sec, "mid"), "lp", 180)
    y = biquad(y + 0.8 * hum + 0.65 * sub, "lp", 250)   # donkerder/dreigender
    return sat(y, 2.6) * (0.82 + 0.18 * np.sin(2 * np.pi * 0.45 * t))

def texture(sec=0.68):
    hall = biquad(excerpt("12_atmosphere_concrete_factory_hall.wav", sec, "mid"), "lp", 650)
    steam = biquad(excerpt("05_machine_steam_pneumatic.wav", sec, "best"), "hp", 3400)
    grind = biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 800, q=1.0)
    hum = biquad(pitch(excerpt("06_machine_transformer_hum.wav", sec + 0.2, "mid"), 50.0 / F1)[:len(hall)], "lp", 280)
    n = int(sec * SR); t = np.arange(n) / SR
    return sat(hall * 1.2 + steam * 0.46 + grind * 0.46 + hum * 0.50, 2.5) * (0.70 + 0.30 * np.sin(2 * np.pi * 0.5 * t))

def screech(sec=0.85, fn="13_synth_screech_rising.wav"):
    x = excerpt(fn, sec, "end")
    y = biquad(x, "bp", 1150, q=0.9)
    n = len(y); t = np.arange(n) / SR
    return sat(ring(fold(y * 0.9, 2.0), 261.63, t, 0.42), 2.8) * np.minimum(1, t / 0.25) * env(n, atk=0.25, dec=0.5)

def glitch_metal(sec=0.26):
    n = int(sec * SR); t = np.arange(n) / SR
    g = crush(biquad(excerpt("08_glitch_broken_electronics.wav", sec, "best"), "bp", 1397, q=4), 3, 5)
    arcs = crush(biquad(excerpt("09_glitch_electric_arcs.wav", sec, "best"), "bp", 1661, q=4), 3, 4)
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
    hall = biquad(pitch(excerpt("12_atmosphere_concrete_factory_hall.wav", sec + 0.2, "mid"), 62.0 / F2)[:n], "lp", 520)
    hum = pitch(excerpt("06_machine_transformer_hum.wav", sec + 0.2, "mid"), 50.0 / F1)[:n]
    y = 0.75 * np.sin(2 * np.pi * F2 * t) + 0.45 * np.sin(2 * np.pi * C3 * t) + 0.3 * np.sin(2 * np.pi * AB2 * t)
    return sat(biquad(y, "lp", 480) + 0.80 * hall + 0.48 * biquad(hum, "lp", 220), 2.3)

def ghost(sec=0.70):
    x = biquad(excerpt("19_vocal_texture_reverse_ghost.wav", sec, "end"), "bp", 520, q=1.2)
    n = len(x); t = np.arange(n) / SR
    return sat(x, 1.90) * np.minimum(1, t / 0.2) + (0.38 * np.sin(2 * np.pi * F2 * t)
           + 0.15 * np.sin(2 * np.pi * AB2 * t)) * np.minimum(1, t / 0.3)


def tom(sec=0.30):
    """Ratelend trommeltje: synth-tom gestemd op F3, pitch-drop naar F2,
    noise-klik + staalresonantie. Geen kick: kort, hoog, melodisch in F."""
    n = int(sec * SR); t = np.arange(n) / SR
    f = F2 + (F3 * 0.89 - F2) * np.exp(-t / 0.06)
    ph = np.cumsum(f) / SR
    y = np.sin(2 * np.pi * ph) + 0.45 * np.sin(2 * np.pi * ph * 2.76) * np.exp(-t / 0.05)
    y = ring(y, F3 * 3.41, t, 0.25)
    klik = biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 2093, q=3)
    steel = biquad(excerpt("01_foley_steel_pipe_impact.wav", sec), "bp", 1397, q=5)
    return sat(y, 2.7) * env(n, atk=0.001, dec=0.14) + (0.58 * klik + 0.50 * steel) * env(n, atk=0.001, dec=0.05)

def rattle(sec=0.22):
    """Chain-rattle/shaker: chain + steam + grinder, hoog gefilterd,
    kort en droog zodat retrigs als ratel klinken. Geen kick, geen hat-groove."""
    n = int(sec * SR); t = np.arange(n) / SR
    chain = biquad(excerpt("02_foley_chain_rattle.wav", sec), "bp", 1568, q=2.5)
    steam = biquad(excerpt("05_machine_steam_pneumatic.wav", sec, "best"), "hp", 4200)
    grind = biquad(excerpt("04_foley_angle_grinder.wav", sec, "best"), "bp", 2093, q=4)
    return crush(chain * 1.85 + steam * 0.70 + grind * 1.05, 4, 2) * env(n, atk=0.001, dec=0.075)


def bassline(sec=0.44):
    """Aparte bassline, bewust anders dan de 303: diep, rond, donker.
    Sine-sub F1 + zachte F2-harmonische, lichte saturatie, laag
    gefilterd, geen resonantie en geen squelch. Tune-locks zetten
    hem op F/Ab/C/Eb; rolling off-beat onder de Beats-kick."""
    n = int(sec * SR); t = np.arange(n) / SR
    y = (np.sin(2 * np.pi * F1 * t) + 0.62 * np.sin(2 * np.pi * F2 * t)
         + 0.24 * np.sin(2 * np.pi * F2 * 3 * t) * np.exp(-t / 0.07)
         + 0.10 * np.sin(2 * np.pi * C3 * t) * np.exp(-t / 0.10))
    y = biquad(sat(y, 2.3), "lp", 360)
    return y * env(n, atk=0.004, dec=0.20, hold=0.03)

# 1.1 pieken per sample bijgesteld op RMS-balans t.o.v. 1.0 (acid/rattle terug, screech omhoog).
SAMPLES = [  # slots 0-7 = tracks 1-8, 8-15 via CC19-locks
    ("ACID303", finish(acid(), 0.43)),
    ("FMSTAB",  finish(fm_stab(), 0.44)),
    ("STEELPAD", finish(steel_pad(), 0.48)),
    ("SQUELCH", finish(squelch(), 0.45)),
    ("METALHIT", finish(metal_hit(), 0.48)),
    ("DARKDRN", finish(dark_drone(), 0.48, loop=True)),
    ("TEXTURE", finish(texture(), 0.44, loop=True)),
    ("SCREECH", finish(screech(), 0.52)),
    ("ACIDHOT", finish(acid(hot=True), 0.42)),
    ("BASSLN",  finish(bassline(), 0.52)),
    ("TOMF",    finish(tom(), 0.44)),
    ("GLTCHMTL", finish(glitch_metal(), 0.48)),
    ("RATTLE",  finish(rattle(), 0.38)),
    ("HALLDRN", finish(hall_drone(), 0.48, loop=True)),
    ("HARSH",   finish(screech(0.45, "14_synth_screech_harsh.wav"), 0.52)),
    ("GHOSTTX", finish(ghost(), 0.41)),
]
lines = ["/* Dark Matter Patterns 2.4 samples, 22050 Hz 16-bit mono (gen_dm_patterns24.py; prive test) */",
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
