#!/usr/bin/env python3
"""Generates source/music_data.c and source/music.h: original chiptune loops.

Three looping tracks (8-bit signed PCM, 11025 Hz, mono) made from pulse,
triangle and noise oscillators:

  mus_title   - slow, uneasy theme for the menus        (92 BPM, 8 bars)
  mus_survive - driving survival theme during the waves (146 BPM, 12 bars)
  mus_horde   - faster, heavier theme when brutes show  (164 BPM, 8 bars)

Written from scratch for this game; no existing tunes or samples are used.
"""
import math, random

RATE = 11025
TWO_PI = 2.0 * math.pi

_BASE = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def midi(name):
    n = _BASE[name[0]]
    i = 1
    while i < len(name) and name[i] in '#b':
        n += 1 if name[i] == '#' else -1
        i += 1
    return n + 12 * (int(name[i:]) + 1)


def freq(m):
    return 440.0 * (2.0 ** ((m - 69) / 12.0))


# chord table: name -> (bass root midi, [three chord tones])
CH = {
    'Am': (45, [57, 60, 64]),
    'F':  (41, [53, 57, 60]),
    'C':  (36, [55, 60, 64]),
    'G':  (43, [55, 59, 62]),
    'Dm': (38, [53, 57, 62]),
    'Bb': (46, [58, 62, 65]),
    'Em': (40, [52, 55, 59]),
    'E':  (40, [52, 56, 59]),
    'A':  (45, [57, 61, 64]),
    'D':  (38, [50, 54, 57]),
}


def tone(buf, start, nsamp, f, vol, wave='pulse', duty=0.5, attack=0.004,
         decay=0.10, sustain=0.6, release=0.02, vib=0.0, vib_rate=5.5,
         vib_delay=0.12):
    n = len(buf)
    ph = 0.0
    dt = 1.0 / RATE
    att = max(1, int(attack * RATE))
    dec = max(1, int(decay * RATE))
    rel = max(1, int(release * RATE))
    dec_end = att + dec
    for i in range(nsamp):
        if vib != 0.0 and i > vib_delay * RATE:
            t = (i / RATE) - vib_delay
            fv = f * (1.0 + vib * math.sin(TWO_PI * vib_rate * t))
        else:
            fv = f
        ph += fv * dt
        p = ph - int(ph)
        if wave == 'pulse':
            s = 1.0 if p < duty else -1.0
        elif wave == 'tri':
            s = 4.0 * p - 1.0 if p < 0.5 else 3.0 - 4.0 * p
        elif wave == 'saw':
            s = 2.0 * p - 1.0
        else:
            s = math.sin(TWO_PI * ph)
        if i < att:
            e = i / att
        elif i < dec_end:
            e = 1.0 - (1.0 - sustain) * ((i - att) / dec)
        else:
            e = sustain
        rem = nsamp - i
        if rem < rel:
            e *= rem / rel
        buf[(start + i) % n] += s * e * vol


def kick(buf, start, vol=0.85, f0=150.0, f1=46.0, dur=0.11):
    n = len(buf)
    ns = int(dur * RATE)
    ph = 0.0
    for i in range(ns):
        t = i / ns
        f = f0 + (f1 - f0) * t
        ph += f / RATE
        e = (1.0 - t) ** 1.6
        buf[(start + i) % n] += math.sin(TWO_PI * ph) * e * vol


def snare(buf, start, rng, vol=0.5, dur=0.14, tone_hz=185.0, decay=1.6):
    n = len(buf)
    ns = int(dur * RATE)
    ph = 0.0
    for i in range(ns):
        t = i / ns
        ph += tone_hz / RATE
        e = (1.0 - t) ** decay
        s = math.sin(TWO_PI * ph) * 0.45 + rng.uniform(-1, 1) * 0.75
        buf[(start + i) % n] += s * e * vol


def hat(buf, start, rng, vol=0.15, dur=0.035, decay=1.2):
    n = len(buf)
    ns = int(dur * RATE)
    for i in range(ns):
        t = i / ns
        buf[(start + i) % n] += rng.uniform(-1, 1) * ((1.0 - t) ** decay) * vol


def tom(buf, start, vol=0.6, f0=120.0, f1=75.0, dur=0.16):
    n = len(buf)
    ns = int(dur * RATE)
    ph = 0.0
    for i in range(ns):
        t = i / ns
        f = f0 + (f1 - f0) * t
        ph += f / RATE
        buf[(start + i) % n] += math.sin(TWO_PI * ph) * ((1.0 - t) ** 1.5) * vol


class Song:
    def __init__(self, bpm, chords, seed):
        self.bpm = bpm
        self.beat = 60.0 / bpm
        self.bar = self.beat * 4
        self.chords = chords
        self.rng = random.Random(seed)
        self.buf = [0.0] * (int(round(self.bar * len(chords) * RATE)))

    def pos(self, bar, beat=0.0):
        return int(round((bar * 4 + beat) * self.beat * RATE))

    def samples(self, beats):
        return int(round(beats * self.beat * RATE))


def add_bass(s, pattern, wave='tri', vol=0.5, gate=0.86, decay=0.12, sustain=0.62, attack=0.003):
    for b, beat in enumerate(pattern):
        if beat is None:
            continue
        ch = s.chords[b // 4 % len(s.chords)]
        root = ch[0] + (12 if (b % 4 == 2) else 0)
        if isinstance(beat, tuple):
            root += beat[1]
            beat = beat[0]
        f = freq(midi('C2') + root - 36)
        tone(s.buf, s.pos(b, beat), s.samples(gate), f, vol, wave=wave, duty=0.5,
             attack=attack, decay=decay, sustain=sustain, release=0.015)


def add_arp(buf, s, seq, step, duty=0.125, vol=0.17, gate=0.78, octave=0):
    for b, beat in enumerate(seq):
        if beat is None:
            continue
        ch = s.chords[b // 4 % len(s.chords)]
        f = freq(ch[1][beat] + 12 * (octave + 1))
        tone(buf, s.pos(b, 0), s.samples(gate), f, vol, wave='pulse', duty=duty,
             attack=0.002, decay=0.05, sustain=0.5, release=0.01)


def add_lead(buf, s, bars, vol=0.30, duty=0.25, gate=0.9, sustain=0.62, vib=0.006,
             decay=0.09, octave=0):
    """bars: list (one per bar) of [(beat, beats, note), ...]"""
    for bi, notes in enumerate(bars):
        bar = bi % len(s.chords)
        for beat, beats, nt in notes:
            f = freq(midi(nt) + 12 * octave)
            tone(buf, s.pos(bar, beat), s.samples(beats * gate), f, vol, wave='pulse',
                 duty=duty, attack=0.004, decay=decay, sustain=sustain, release=0.02,
                 vib=vib)


def add_pad(s, vol=0.07, duty=0.5, attack=0.09, release=0.22, detune=0.004):
    for bar in range(len(s.chords)):
        ch = s.chords[bar]
        for k in range(3):
            f = freq(ch[1][k] + 12)
            for dt in (-detune, detune):
                tone(s.buf, s.pos(bar, 0), s.samples(4.0), f * (1.0 + dt), vol, wave='pulse',
                     duty=duty, attack=attack, decay=0.05, sustain=0.9, release=release)


def add_drums(s, kicks, snares, hats, step=0.25, kick_vol=0.85, snare_vol=0.5,
              hat_vol=0.14, extra=None):
    nsteps = 16
    for bar in range(len(s.chords)):
        for st in range(nsteps):
            beat = st * step
            pos = s.pos(bar, beat)
            if st in kicks:
                kick(s.buf, pos, kick_vol)
            if st in snares:
                snare(s.buf, pos, s.rng, snare_vol)
            if st in hats:
                hat(s.buf, pos, s.rng, hat_vol)
        if extra:
            extra(s, bar)


def add_echo(dst, src, delay_beats, gain, s):
    d = s.samples(delay_beats)
    n = len(dst)
    for i in range(len(src)):
        dst[(i + d) % n] += src[i] * gain


def finish(buf, peak=114):
    hi = max(abs(v) for v in buf) or 1.0
    k = peak / hi
    return [max(-127, min(127, int(round(v * k)))) for v in buf]


def make_title():
    chords = [CH['Am'], CH['F'], CH['Dm'], CH['E'], CH['Am'], CH['F'], CH['Dm'], CH['E']]
    s = Song(92, chords, 11)
    add_pad(s, vol=0.085, duty=0.35, attack=0.12, release=0.3)
    lead = [  # 8 bars, one entry per bar
        [(0, 1.5, 'A4'), (2, 1.0, 'C5'), (3, 1.0, 'B4')],
        [(0, 1.5, 'A4'), (2, 2.0, 'F4')],
        [(0, 1.0, 'D5'), (1, 1.0, 'C5'), (2, 1.0, 'A4'), (3, 1.0, 'F4')],
        [(0, 2.0, 'E4'), (2, 1.0, 'G#4'), (3, 1.0, 'B4')],
        [(0, 1.5, 'C5'), (2, 1.0, 'E5'), (3, 1.0, 'D5')],
        [(0, 1.5, 'C5'), (2, 2.0, 'A4')],
        [(0, 1.0, 'F5'), (1, 1.0, 'E5'), (2, 1.0, 'D5'), (3, 1.0, 'A4')],
        [(0, 2.0, 'B4'), (2, 2.0, 'E4')],
    ]
    es = [0.0] * len(s.buf)
    add_lead(es, s, lead, vol=0.30, duty=0.25, sustain=0.65, vib=0.007)
    add_echo(s.buf, es, 0.75, 0.35, s)
    for i in range(len(s.buf)):
        s.buf[i] += es[i]
    arp = [0, 1, 2, None, 1, 2, 0, None] * 4
    add_arp(s.buf, s, arp, 0.5, duty=0.125, vol=0.10, octave=0)
    for bar in range(8):
        for beat in (0.0, 2.5):
            tone(s.buf, s.pos(bar, beat), s.samples(2.0), freq(s.chords[bar][0]), 0.34,
                 wave='tri', attack=0.01, decay=0.25, sustain=0.55, release=0.05)
    for bar in range(8):
        hat(s.buf, s.pos(bar, 1.0), s.rng, 0.06, 0.03)
        hat(s.buf, s.pos(bar, 3.0), s.rng, 0.06, 0.03)
    return s


def make_survive():
    chords = [CH['Dm'], CH['Bb'], CH['F'], CH['C'], CH['Dm'], CH['Bb'], CH['F'], CH['C'],
              CH['Dm'], CH['Bb'], CH['G'], CH['A']]
    s = Song(146, chords, 23)
    bass_pat = []
    for bar in range(12):
        bass_pat += [0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5]
    add_bass(s, bass_pat, wave='tri', vol=0.44, gate=0.40, decay=0.07, sustain=0.55)
    for bar in range(12):
        root = s.chords[bar][0]
        for beat in (0.0, 1.5, 2.0, 3.5):
            tone(s.buf, s.pos(bar, beat), s.samples(0.35), freq(midi('C2') + root - 36 + 12), 0.12,
                 wave='saw', duty=0.5, attack=0.002, decay=0.06, sustain=0.4)
    arp = [0, 1, 2, 1, 0, 2, 1, 2] * 6
    add_arp(s.buf, s, arp, 0.25, duty=0.125, vol=0.125, octave=0)
    lead = [
        [(0, 0.75, 'D5'), (1, 0.75, 'F5'), (1.5, 0.5, 'A5'), (2.5, 1.0, 'G5'), (3.5, 0.5, 'F5')],
        [(0, 1.0, 'D5'), (1.5, 0.5, 'F5'), (2, 1.0, 'D5'), (3, 0.5, 'C5'), (3.5, 0.5, 'D5')],
        [(0, 0.75, 'C5'), (1, 0.75, 'F5'), (1.5, 0.5, 'A5'), (2.5, 1.5, 'G5')],
        [(0, 0.75, 'E5'), (1, 0.75, 'G5'), (1.5, 0.5, 'E5'), (2, 1.0, 'D5'), (3.5, 0.5, 'C5')],
        [(0, 0.75, 'D5'), (1, 0.75, 'F5'), (1.5, 0.5, 'A5'), (2.5, 1.0, 'C6'), (3.5, 0.5, 'A5')],
        [(0, 1.0, 'Bb5'), (1.5, 0.5, 'A5'), (2, 1.0, 'F5'), (3, 0.5, 'G5'), (3.5, 0.5, 'A5')],
        [(0, 0.75, 'F5'), (1, 0.75, 'A5'), (1.5, 0.5, 'C6'), (2.5, 1.5, 'A5')],
        [(0, 0.75, 'G5'), (1, 0.75, 'E5'), (1.5, 0.5, 'G5'), (2, 1.0, 'C5'), (3.5, 0.5, 'E5')],
        [(0, 0.75, 'D5'), (1, 0.75, 'F5'), (1.5, 0.5, 'A5'), (2.5, 1.0, 'G5'), (3.5, 0.5, 'F5')],
        [(0, 1.0, 'D5'), (1.5, 0.5, 'F5'), (2, 1.0, 'Bb5'), (3.5, 0.5, 'A5')],
        [(0, 0.75, 'G5'), (1, 0.75, 'Bb5'), (1.5, 0.5, 'D6'), (2.5, 1.5, 'Bb5')],
        [(0, 0.75, 'A5'), (1, 0.75, 'G5'), (1.5, 0.5, 'E5'), (2, 1.0, 'C#5'), (3, 1.0, 'E5')],
    ]
    es = [0.0] * len(s.buf)
    add_lead(es, s, lead, vol=0.27, duty=0.25, sustain=0.6, vib=0.005)
    add_echo(s.buf, es, 0.5, 0.22, s)
    for i in range(len(s.buf)):
        s.buf[i] += es[i]

    def extra(song, bar):
        if bar % 4 == 3:
            tom(song.buf, song.pos(bar, 2.5), 0.5, 140, 90, 0.12)
            tom(song.buf, song.pos(bar, 3.0), 0.55, 120, 75, 0.14)
            tom(song.buf, song.pos(bar, 3.5), 0.6, 100, 60, 0.16)

    add_drums(s, kicks={0, 6, 8, 11}, snares={4, 12}, hats={0, 2, 4, 6, 8, 10, 12, 14},
              kick_vol=0.8, snare_vol=0.42, hat_vol=0.11, extra=extra)
    return s


def make_horde():
    chords = [CH['Em'], CH['C'], CH['G'], CH['D'], CH['Em'], CH['C'], CH['A'], CH['D']]
    s = Song(164, chords, 37)
    bass_pat = []
    for bar in range(8):
        bass_pat += [0.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 2.25, 2.5, 2.75, 3.0, 3.5]
    add_bass(s, bass_pat, wave='saw', vol=0.30, gate=0.26, decay=0.05, sustain=0.45)
    for bar in range(8):
        root = s.chords[bar][0]
        for beat in (0.0, 1.0, 2.0, 3.0, 3.5):
            tone(s.buf, s.pos(bar, beat), s.samples(0.42), freq(midi('C2') + root - 36 + 12), 0.16,
                 wave='pulse', duty=0.35, attack=0.002, decay=0.07, sustain=0.4)
    arp = [0, 2, 1, 2, 0, 2, 1, 2] * 4
    add_arp(s.buf, s, arp, 0.25, duty=0.125, vol=0.13, octave=1)
    lead = [
        [(0, 0.5, 'E5'), (0.5, 0.5, 'G5'), (1, 0.5, 'B5'), (1.5, 1.0, 'A5'), (2.5, 0.5, 'G5'), (3, 0.5, 'E5'), (3.5, 0.5, 'G5')],
        [(0, 0.75, 'E5'), (0.75, 0.75, 'G5'), (1.5, 0.5, 'C6'), (2, 1.0, 'B5'), (3, 1.0, 'G5')],
        [(0, 0.5, 'D5'), (0.5, 0.5, 'G5'), (1, 0.5, 'B5'), (1.5, 1.0, 'D6'), (2.5, 0.5, 'B5'), (3, 0.5, 'A5'), (3.5, 0.5, 'G5')],
        [(0, 1.0, 'F#5'), (1, 0.5, 'A5'), (1.5, 0.5, 'D6'), (2, 1.5, 'A5')],
        [(0, 0.5, 'E5'), (0.5, 0.5, 'G5'), (1, 0.5, 'B5'), (1.5, 1.0, 'E6'), (2.5, 0.5, 'D6'), (3, 0.5, 'B5'), (3.5, 0.5, 'G5')],
        [(0, 0.75, 'G5'), (0.75, 0.75, 'C6'), (1.5, 0.5, 'E6'), (2, 1.0, 'D6'), (3, 1.0, 'C6')],
        [(0, 0.5, 'C#6'), (0.5, 0.5, 'B5'), (1, 0.5, 'A5'), (1.5, 0.5, 'E5'), (2, 1.0, 'A5'), (3, 0.5, 'C#6'), (3.5, 0.5, 'E6')],
        [(0, 0.5, 'D6'), (0.5, 0.5, 'A5'), (1, 0.5, 'F#5'), (1.5, 0.5, 'A5'), (2, 1.0, 'D5'), (3, 0.5, 'F#5'), (3.5, 0.5, 'A5')],
    ]
    es = [0.0] * len(s.buf)
    add_lead(es, s, lead, vol=0.26, duty=0.25, sustain=0.58, vib=0.004, decay=0.07)
    add_echo(s.buf, es, 0.5, 0.2, s)
    for i in range(len(s.buf)):
        s.buf[i] += es[i]

    def extra(song, bar):
        tom(song.buf, song.pos(bar, 3.0), 0.6, 130, 70, 0.13)
        tom(song.buf, song.pos(bar, 3.5), 0.7, 110, 55, 0.16)
        if bar % 2 == 1:
            crash = 0.0
            for j in range(int(0.5 * RATE)):
                crash += 0
            for j in range(int(0.3 * RATE)):
                t = j / (0.3 * RATE)
                song.buf[(song.pos(bar, 0) + j) % len(song.buf)] += song.rng.uniform(-1, 1) * (1 - t) ** 2 * 0.22

    add_drums(s, kicks={0, 3, 6, 8, 10, 11, 14}, snares={4, 12}, hats={0, 2, 4, 6, 8, 10, 12, 13, 14, 15},
              kick_vol=0.85, snare_vol=0.48, hat_vol=0.12, extra=extra)
    return s


def main():
    songs = [('mus_title', make_title()), ('mus_survive', make_survive()), ('mus_horde', make_horde())]
    c = ["/* music_data.c - generated by tools/gen_music.py. 8-bit signed PCM, 11025 Hz mono loops. */",
         '#include "music.h"', ""]
    h = ["/* music.h - looping music tracks (see music_data.c). */",
         "#ifndef MUSIC_H", "#define MUSIC_H", '#include "gfx.h"', ""]
    info = {}
    for name, s in songs:
        data = finish(s.buf)
        # pad to a multiple of 16 samples so the loop length works as 32-bit words
        while len(data) % 16:
            data.append(0)
        c.append("const s8 %s[%d] __attribute__((aligned(4))) = {" % (name, len(data)))
        for i in range(0, len(data), 20):
            c.append("\t" + ", ".join(str(v) for v in data[i:i + 20]) + ",")
        c.append("};")
        c.append("const int %s_len = %d;" % (name, len(data)))
        c.append("")
        h.append("extern const s8 %s[%d] __attribute__((aligned(4)));" % (name, len(data)))
        h.append("extern const int %s_len;" % name)
        info[name] = (len(data), round(len(data) / RATE, 2))
    h += ["", "#endif", ""]
    open("source/music_data.c", "w").write("\n".join(c))
    open("source/music.h", "w").write("\n".join(h))
    for name, (n, sec) in info.items():
        print("  %s: %d bytes, %.2f s loop" % (name, n, sec))
    print("wrote source/music_data.c and source/music.h")


if __name__ == '__main__':
    main()
