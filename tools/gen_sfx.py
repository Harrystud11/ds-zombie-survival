#!/usr/bin/env python3
"""Generates source/sfx_data.c and source/sfx.h: 8-bit PCM sound effects (11025 Hz).

All sounds are synthesized here from square waves and noise; nothing is sampled.
"""
import math, random

RATE = 11025
random.seed(21)


def env(i, n, attack=0.01, release=0.6):
    t = i / RATE
    dur = n / RATE
    a = min(1.0, t / attack) if attack > 0 else 1.0
    r = max(0.0, 1.0 - (t / dur) ** (1.0 / release))
    return a * r


def square(phase, duty=0.5):
    return 1.0 if (phase % 1.0) < duty else -1.0


def sweep(n, f0, f1, curve=1.0, duty=0.5, noise=0.0, vol=1.0):
    out = []
    ph = 0.0
    for i in range(n):
        k = (i / max(1, n - 1)) ** curve
        f = f0 + (f1 - f0) * k
        ph += f / RATE
        s = square(ph, duty) * (1.0 - noise) + (random.uniform(-1, 1)) * noise
        out.append(s * env(i, n) * vol)
    return out


def noise_burst(n, decay=0.35, noise=1.0, tone=0.0, f0=140, f1=60, vol=1.0):
    out = []
    ph = 0.0
    for i in range(n):
        t = i / n
        f = f0 + (f1 - f0) * t
        ph += f / RATE
        s = random.uniform(-1, 1) * noise + square(ph, 0.5) * tone
        e = (1.0 - t) ** (1.0 / decay)
        out.append(s * e * vol)
    return out


def notes(seq, duty=0.5, gap=30, vol=1.0):
    out = []
    for f, sec in seq:
        n = int(sec * RATE)
        ph = 0.0
        for i in range(n):
            ph += f / RATE
            e = min(1.0, i / 60.0) * (1.0 if i < n - gap else max(0.0, (n - i) / max(1, gap)))
            out.append(square(ph, duty) * e * vol)
    return out


def mix(a, b):
    n = max(len(a), len(b))
    return [(a[i] if i < len(a) else 0.0) + (b[i] if i < len(b) else 0.0) for i in range(n)]


def fin(x, gain=0.9):
    return [max(-127, min(127, int(v * gain * 127))) for v in x]


sfx = {}

# pistol shot: short crack
sfx['sfx_pistol'] = fin(mix(noise_burst(int(0.11 * RATE), decay=0.22, vol=0.75),
                            sweep(int(0.11 * RATE), 420, 90, curve=0.6, duty=0.5, noise=0.2, vol=0.7)))
# shotgun blast: deep boom
sfx['sfx_shotgun'] = fin(mix(noise_burst(int(0.30 * RATE), decay=0.35, vol=0.9),
                             sweep(int(0.30 * RATE), 190, 40, curve=0.8, duty=0.5, noise=0.35, vol=0.8)))
# smg burst shot: lighter, higher
sfx['sfx_smg'] = fin(mix(noise_burst(int(0.075 * RATE), decay=0.2, vol=0.6),
                         sweep(int(0.075 * RATE), 620, 160, curve=0.6, duty=0.25, noise=0.2, vol=0.6)))
# assault rifle shot: mid crack with a short body
sfx['sfx_rifle'] = fin(mix(noise_burst(int(0.14 * RATE), decay=0.24, vol=0.75),
                           sweep(int(0.14 * RATE), 330, 85, curve=0.7, duty=0.4, noise=0.25, vol=0.7)))
# axe whoosh
sfx['sfx_swing'] = fin(noise_burst(int(0.17 * RATE), decay=0.5, noise=0.85, tone=0.15, f0=260, f1=90, vol=0.7), 0.8)
# axe chops into a zombie
sfx['sfx_axe'] = fin(mix(noise_burst(int(0.18 * RATE), decay=0.3, noise=0.6, tone=0.7, f0=150, f1=55, vol=0.9),
                         sweep(int(0.18 * RATE), 340, 90, curve=0.7, duty=0.5, vol=0.45)))
# bullet hits zombie
sfx['sfx_hit'] = fin(mix(noise_burst(int(0.07 * RATE), decay=0.3, noise=0.5, tone=0.8, f0=170, f1=70, vol=0.8),
                        sweep(int(0.07 * RATE), 480, 170, duty=0.25, vol=0.3)))
# zombie goes down
sfx['sfx_zdie'] = fin(sweep(int(0.32 * RATE), 320, 60, curve=0.7, duty=0.35, noise=0.28, vol=0.85), 0.8)
# zombie groan
sfx['sfx_groan'] = fin(sweep(int(0.42 * RATE), 120, 70, curve=0.6, duty=0.35, noise=0.22, vol=0.8), 0.75)
# survivor hurt
sfx['sfx_hurt'] = fin(mix(sweep(int(0.20 * RATE), 430, 120, curve=0.7, duty=0.5, noise=0.15, vol=0.75),
                          noise_burst(int(0.20 * RATE), decay=0.25, vol=0.45)), 0.8)
# survivor downed
sfx['sfx_down'] = fin(mix(sweep(int(0.50 * RATE), 380, 60, curve=0.6, duty=0.4, noise=0.15, vol=0.85),
                          noise_burst(int(0.50 * RATE), decay=0.4, noise=0.4, vol=0.4)), 0.8)
# revive complete
sfx['sfx_revive'] = fin(notes([(392, 0.08), (523, 0.08), (659, 0.16)], duty=0.4, vol=0.7), 0.8)
# pickup
sfx['sfx_pickup'] = fin(notes([(660, 0.06), (880, 0.10)], duty=0.25, vol=0.7), 0.8)
# heal / medkit
sfx['sfx_heal'] = fin(notes([(523, 0.07), (659, 0.07), (784, 0.07), (1047, 0.18)], duty=0.3, vol=0.7), 0.8)
# reload click
sfx['sfx_reload'] = fin(mix(noise_burst(int(0.05 * RATE), decay=0.3, vol=0.5),
                            sweep(int(0.05 * RATE), 900, 500, duty=0.5, vol=0.35)), 0.8)
# wave incoming horn
sfx['sfx_wave'] = fin(mix(sweep(int(0.55 * RATE), 180, 240, curve=1.0, duty=0.4, noise=0.08, vol=0.85),
                          sweep(int(0.55 * RATE), 90, 120, curve=1.0, duty=0.5, vol=0.5)), 0.8)
# wave cleared jingle
sfx['sfx_clear'] = fin(notes([(523, 0.08), (659, 0.08), (784, 0.08), (1047, 0.22)], vol=0.7), 0.8)
# menu click / start
sfx['sfx_start'] = fin(notes([(392, 0.07), (523, 0.07), (659, 0.07), (784, 0.16)], duty=0.4, vol=0.7), 0.8)
sfx['sfx_click'] = fin(notes([(740, 0.05)], duty=0.25, vol=0.6), 0.8)
# run over
sfx['sfx_over'] = fin(notes([(392, 0.20), (330, 0.20), (262, 0.24), (196, 0.55)], duty=0.35, vol=0.75, gap=60), 0.8)

lines = ["/* sfx_data.c - generated by tools/gen_sfx.py. 8-bit signed PCM, 11025 Hz. */",
         '#include "sfx.h"', ""]
for name, data in sfx.items():
    lines.append("const s8 %s[%d] = {" % (name, len(data)))
    for i in range(0, len(data), 20):
        lines.append("\t" + ", ".join(str(v) for v in data[i:i + 20]) + ",")
    lines.append("};")
    lines.append("const int %s_len = %d;" % (name, len(data)))
    lines.append("")
open("source/sfx_data.c", "w").write("\n".join(lines))

hdr = ["/* sfx.h - sound effect buffers (see sfx_data.c). */",
       "#ifndef SFX_H", "#define SFX_H", '#include "gfx.h"', ""]
for name, data in sfx.items():
    hdr.append("extern const s8 %s[%d];" % (name, len(data)))
    hdr.append("extern const int %s_len;" % name)
hdr += ["", "#endif", ""]
open("source/sfx.h", "w").write("\n".join(hdr))
print("wrote source/sfx_data.c and source/sfx.h:", {k: len(v) for k, v in sfx.items()})
