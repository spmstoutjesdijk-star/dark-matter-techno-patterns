#!/usr/bin/env python3
"""Dark Matter: de makers samples als ingebouwde set (eigen samples van de maker, publicatie toegestaan).
Leest de verwerkte WAVs uit ../../samples-dark-matter, resamplet 44.1k -> 22050 mono 16-bit,
trimt staarten zodat de image past, schrijft app/dsp/samples.c in hetzelfde formaat als gen_samples.py.
Gebruik: gen_dm_samples.py OUT.c"""
import sys, wave, struct, os

SRC = os.path.join(os.path.dirname(__file__), "..", "..", "samples-dark-matter")
# bestand, naam op scherm, max seconden (staart-trim met fade)
SAMPLES = [
    ("01_kick.wav", "KICK", 0.30),
    ("02_rumble.wav", "RUMBLE", 0.40),
    ("03_closed_hat.wav", "CL HAT", 0.10),
    ("04_open_hat.wav", "OP HAT", 0.22),
    ("05_metallic.wav", "METAL", 0.40),
    ("06_bassstab.wav", "STAB", 0.35),
    ("08_bassline.wav", "BASSLN", 0.67),
    ("09_clap_generated.wav", "CLAP", 0.19),
]
SR = 22050

def load(path, maxsec):
    w = wave.open(path)
    n, ch, sw, rate = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
    raw = w.readframes(n)
    assert sw == 2 and rate == 44100, (path, sw, rate)
    x = list(struct.unpack("<%dh" % (n * ch), raw))
    if ch == 2:
        x = [(x[i] + x[i + 1]) // 2 for i in range(0, len(x), 2)]
    # 44100 -> 22050: paar-gemiddelde (eenvoudig anti-alias)
    y = [(x[i] + x[i + 1]) // 2 for i in range(0, len(x) - 1, 2)]
    y = y[: int(maxsec * SR)]
    # piek op -1 dB, laatste 5 ms fade-out
    pk = max(abs(v) for v in y) or 1
    g = 0.89 * 32767 / pk
    y = [max(-32767, min(32767, int(round(v * g)))) for v in y]
    fade = min(len(y), int(0.005 * SR))
    for k in range(fade):
        y[-fade + k] = int(y[-fade + k] * (fade - k) / fade)
    return y

lines = ["/* Dark Matter: de makers samples, 22050 Hz 16-bit mono (gen_dm_samples.py; prive test) */",
         '#include "samples.h"', ""]
table, total = [], 0
for idx, (fn, name, maxsec) in enumerate(SAMPLES):
    d = load(os.path.join(SRC, fn), maxsec)
    total += len(d)
    lines.append(f"static const int16_t s{idx}[{len(d)}] = {{")
    for k in range(0, len(d), 16):
        lines.append("    " + ", ".join(map(str, d[k:k + 16])) + ",")
    lines.append("};")
    table.append(f'    {{s{idx}, {len(d)}u, "{name}"}},')
lines += ["", "const smp_t SMP[SMP_N] = {"] + table + ["};", ""]
open(sys.argv[1], "w").write("\n".join(lines))
print("ok", total, "waarden,", total * 2, "Bytes")
