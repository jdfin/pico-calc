#!/usr/bin/env python3
"""Build the calculator's sound effects as C arrays for flash.

Every sound is synthesized here (standard library only, no numpy), shaped for
the 20 mm speaker, dithered to 8 bits and written as uint16_t PWM levels that
the firmware DMAs straight from flash into the PWM compare register.

    python make_sounds.py --out-dir build/generated [--wav-dir previews]

--wav-dir also writes each sound as a WAV file (plus a 12 s chatter demo) so
the sounds can be auditioned on a PC. The previews are at "high" volume.

Sample format: 0..255, silence = 128. Played sounds are kept within 1..255 so
the PWM pin never stops toggling, which keeps the amplifier awake.
"""

import argparse
import math
import os
import random
import struct
import wave

# --- Timing: must match the firmware (audio.c checks clk_sys at init) -------
SYS_CLK_HZ = 150_000_000
PACER_CYCLES = 6144  # one sample per 6144 clk_sys cycles
FS = SYS_CLK_HZ / PACER_CYCLES  # 24414.0625 Hz
MID = 128
RAMP_MS = 30  # pop-free ramp between 0 and MID

# --- Speaker shaping ---------------------------------------------------------
HIGHPASS_HZ = 400  # the speaker can't reproduce much below ~500 Hz
SHELF_HZ = 3000  # slight treble lift
SHELF_DB = 3.0
RMS_LIMIT = 0.70  # full-scale sine = 0.707 rms = ~0.36 W; square waves capped here


def n_samples(seconds):
    return max(1, int(round(seconds * FS)))


# --- DSP helpers -------------------------------------------------------------
class Biquad:
    """RBJ cookbook biquad, direct form I."""

    def __init__(self, b0, b1, b2, a0, a1, a2):
        self.b = (b0 / a0, b1 / a0, b2 / a0)
        self.a = (a1 / a0, a2 / a0)

    @classmethod
    def highpass(cls, f, q=0.7071):
        w = 2 * math.pi * f / FS
        alpha = math.sin(w) / (2 * q)
        c = math.cos(w)
        return cls((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha)

    @classmethod
    def high_shelf(cls, f, gain_db, s=1.0):
        a = 10 ** (gain_db / 40)
        w = 2 * math.pi * f / FS
        c = math.cos(w)
        alpha = math.sin(w) / 2 * math.sqrt((a + 1 / a) * (1 / s - 1) + 2)
        sa = 2 * math.sqrt(a) * alpha
        return cls(
            a * ((a + 1) + (a - 1) * c + sa),
            -2 * a * ((a - 1) + (a + 1) * c),
            a * ((a + 1) + (a - 1) * c - sa),
            (a + 1) - (a - 1) * c + sa,
            2 * ((a - 1) - (a + 1) * c),
            (a + 1) - (a - 1) * c - sa,
        )

    def run(self, x):
        b0, b1, b2 = self.b
        a1, a2 = self.a
        x1 = x2 = y1 = y2 = 0.0
        out = []
        for v in x:
            y = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
            x2, x1 = x1, v
            y2, y1 = y1, y
            out.append(y)
        return out


def edge_fade(x, attack_s, release_s):
    """Raised-cosine fade in and out, in place."""
    na = min(len(x), n_samples(attack_s))
    nr = min(len(x), n_samples(release_s))
    for i in range(na):
        x[i] *= 0.5 - 0.5 * math.cos(math.pi * i / na)
    for i in range(nr):
        x[len(x) - 1 - i] *= 0.5 - 0.5 * math.cos(math.pi * i / nr)
    return x


def tone(freqs, partials=((1, 1.0),), phase=0.0):
    """Phase-continuous oscillator following a per-sample frequency list.

    partials: (harmonic number, amplitude). Harmonics above 0.45*FS are
    dropped sample by sample, so sweeps stay alias-free.
    """
    out = []
    nyq = 0.45 * FS
    for f in freqs:
        phase += 2 * math.pi * f / FS
        s = 0.0
        for k, a in partials:
            if k * f < nyq:
                s += a * math.sin(k * phase)
        out.append(s)
    return out


def silence(seconds):
    return [0.0] * n_samples(seconds)


def concat(*parts):
    out = []
    for p in parts:
        out.extend(p)
    return out


# Slightly bright timbre: the fundamental carries well on a small speaker,
# the 2nd and 3rd harmonics add presence.
DROID_PARTIALS = ((1, 1.0), (2, 0.22), (3, 0.08))


# --- Final processing --------------------------------------------------------
def finish(x, peak=0.9, rms_limit=RMS_LIMIT):
    """Shape for the speaker, normalize and fade the edges. Returns floats."""
    x = Biquad.highpass(HIGHPASS_HZ).run(x)
    x = Biquad.high_shelf(SHELF_HZ, SHELF_DB).run(x)
    edge_fade(x, 0.0005, 0.002)
    m = max(abs(v) for v in x) or 1.0
    x = [v * peak / m for v in x]
    rms = math.sqrt(sum(v * v for v in x) / len(x))
    if rms > rms_limit:
        x = [v * rms_limit / rms for v in x]
    return x


def quantize(x, rng):
    """Floats in -1..1 to 8-bit PWM levels with TPDF dither, kept in 1..255."""
    out = []
    for v in x:
        d = rng.random() - rng.random()
        q = int(round(MID + v * 127 + d))
        out.append(min(255, max(1, q)))
    # Begin and end exactly at the silence level so sounds join without clicks.
    for i in range(min(4, len(out))):
        out[i] = MID
        out[-1 - i] = MID
    return out


# --- Key clicks ----------------------------------------------------------------
def click(freq, noise_mix, decay_s, seed):
    rng = random.Random(seed)
    n = n_samples(0.007)
    body = tone([freq] * n, ((1, 1.0), (2, 0.3)))
    noise = Biquad.highpass(1800).run([rng.uniform(-1, 1) for _ in range(n)])
    x = []
    for i in range(n):
        t = i / FS
        env = math.exp(-t / decay_s) * min(1.0, t / 0.0002)
        x.append(env * ((1 - noise_mix) * body[i] + noise_mix * noise[i]))
    return finish(x, peak=0.85)


# --- Error buzz ------------------------------------------------------------------
def error_buzz():
    """Two-part "bzzt-bzzt". A 100-150 Hz buzzer fundamental would vanish on
    this speaker, so the buzz is a harmonic-rich 480 Hz tone gated at 42 Hz:
    the gating is what the ear hears as buzzy."""
    def burst(seconds, f0):
        n = n_samples(seconds)
        saw = [(1, 1.0)] + [(k, 1.0 / k) for k in range(2, 24)]
        a = tone([f0] * n, saw)
        b = tone([f0 * 1.013] * n, saw, phase=1.0)  # slight detune for roughness
        x = []
        for i in range(n):
            t = i / FS
            gate = 0.5 * (1 + math.tanh(5 * math.sin(2 * math.pi * 42 * t)))
            x.append((a[i] + b[i]) * (0.35 + 0.65 * gate))
        return edge_fade(x, 0.004, 0.012)

    x = concat(burst(0.15, 480), silence(0.06), burst(0.19, 455))
    return finish(x, peak=0.95)


# --- Droid chatter -----------------------------------------------------------------
# Original synthesized "robot" phrases: sweeps, warbles, blips and burbles.
# Pitches stay in the speaker's sweet spot, about 0.9-4.5 kHz.

def prim_chirp(rng):
    dur = rng.uniform(0.04, 0.16)
    f0, f1 = rng.uniform(900, 4200), rng.uniform(900, 4500)
    curve = rng.choice((0.5, 1.0, 2.0))
    n = n_samples(dur)
    freqs = [f0 * (f1 / f0) ** ((i / n) ** curve) for i in range(n)]
    return edge_fade(tone(freqs, DROID_PARTIALS), 0.003, 0.006)


def prim_warble(rng):
    dur = rng.uniform(0.08, 0.22)
    fc = rng.uniform(1400, 3200)
    depth = rng.uniform(250, 900)
    rate = rng.uniform(14, 32)
    n = n_samples(dur)
    freqs = [fc + depth * math.sin(2 * math.pi * rate * i / FS) for i in range(n)]
    return edge_fade(tone(freqs, DROID_PARTIALS), 0.004, 0.010)


def prim_blips(rng):
    out = []
    for _ in range(rng.randint(2, 5)):
        n = n_samples(rng.uniform(0.018, 0.045))
        f = rng.choice((1046, 1318, 1568, 1760, 2093, 2637, 3136, 3520))
        f *= rng.uniform(0.97, 1.03)
        out += edge_fade(tone([f] * n, DROID_PARTIALS), 0.002, 0.004)
        out += silence(rng.uniform(0.008, 0.025))
    return out


def prim_burble(rng):
    """Random pitch steps with portamento, ring-modulated for an electronic edge."""
    dur = rng.uniform(0.10, 0.25)
    step = n_samples(rng.uniform(0.010, 0.022))
    lo, hi = 1000, rng.uniform(2500, 4200)
    n = n_samples(dur)
    target = f = rng.uniform(lo, hi)
    glide = 1 - math.exp(-1 / n_samples(0.003))
    freqs = []
    for i in range(n):
        if i % step == 0:
            target = rng.uniform(lo, hi)
        f += (target - f) * glide
        freqs.append(f)
    a = tone(freqs)
    b = tone([v * 1.5 for v in freqs])
    x = [0.6 * a[i] + 0.8 * a[i] * b[i] for i in range(n)]
    return edge_fade(x, 0.004, 0.010)


def prim_whistle(rng):
    dur = rng.uniform(0.12, 0.30)
    f0, f1 = rng.uniform(1200, 2600), rng.uniform(1500, 3800)
    vib_rate, vib_depth = rng.uniform(5, 8), rng.uniform(0.01, 0.03)
    n = n_samples(dur)
    freqs = []
    for i in range(n):
        u = 0.5 - 0.5 * math.cos(math.pi * i / n)
        f = f0 + (f1 - f0) * u
        freqs.append(f * (1 + vib_depth * math.sin(2 * math.pi * vib_rate * i / FS)))
    return edge_fade(tone(freqs, DROID_PARTIALS), 0.008, 0.020)


PRIMITIVES = (
    (prim_chirp, 4),
    (prim_warble, 2),
    (prim_blips, 3),
    (prim_burble, 2),
    (prim_whistle, 2),
)


def droid_phrase(seed):
    rng = random.Random(seed)
    funcs = [f for f, w in PRIMITIVES for _ in range(w)]
    parts = []
    total = 0.0
    for _ in range(rng.randint(2, 5)):
        p = rng.choice(funcs)(rng)
        parts.append(p)
        total += len(p) / FS
        if total > 0.6:
            break
        parts.append(silence(rng.uniform(0.0, 0.035)))
    return finish(concat(*parts), peak=0.9)


# --- Sound table ---------------------------------------------------------------------
DROID_COUNT = 24


def build_sounds():
    """Returns [(enum name, float samples)] in enum order, plus group info."""
    sounds = [
        ("SND_CLICK_0", click(3200, 0.25, 0.0011, 1)),
        ("SND_CLICK_1", click(2800, 0.35, 0.0013, 2)),
        ("SND_CLICK_2", click(3600, 0.45, 0.0009, 3)),
        ("SND_ERROR", error_buzz()),
    ]
    for i in range(DROID_COUNT):
        sounds.append((f"SND_DROID_{i}", droid_phrase(1000 + i)))
    return sounds


def ramps():
    n = n_samples(RAMP_MS / 1000)
    up = [int(round(MID * (0.5 - 0.5 * math.cos(math.pi * (i + 1) / n)))) for i in range(n)]
    down = [MID - v for v in up]
    return up, down


# --- Output --------------------------------------------------------------------------
def c_array(name, values, per_line=16):
    lines = [f"const uint16_t {name}[{len(values)}] = {{"]
    for i in range(0, len(values), per_line):
        lines.append("    " + ", ".join(str(v) for v in values[i:i + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines)


def write_c(out_dir, levels, up, down):
    names = [n for n, _ in levels]
    clicks = [n for n in names if n.startswith("SND_CLICK_")]
    droids = [n for n in names if n.startswith("SND_DROID_")]
    h = [
        "// Generated by tools/make_sounds.py. Do not edit.",
        "#pragma once",
        "",
        "#include <stdint.h>",
        "",
        f"#define AUDIO_SYS_CLK_HZ {SYS_CLK_HZ}u",
        f"#define AUDIO_PACER_CYCLES {PACER_CYCLES}u",
        f"#define AUDIO_SAMPLE_RATE_HZ {int(FS)}u // exactly {FS} Hz",
        f"#define AUDIO_MID_LEVEL {MID}u",
        f"#define AUDIO_RAMP_LEN {len(up)}u",
        "",
        "typedef enum {",
    ]
    h += [f"    {n}," for n in names]
    h += [
        "    SND_COUNT",
        "} sound_id_t;",
        "",
        f"#define SND_CLICK_FIRST {clicks[0]}",
        f"#define SND_CLICK_COUNT {len(clicks)}",
        f"#define SND_DROID_FIRST {droids[0]}",
        f"#define SND_DROID_COUNT {len(droids)}",
        "",
        "typedef struct {",
        "    const uint16_t *samples; // PWM levels 1..255, in flash",
        "    uint32_t count;",
        "} audio_sound_t;",
        "",
        "extern const audio_sound_t audio_sounds[SND_COUNT];",
        "extern const uint16_t audio_ramp_up[AUDIO_RAMP_LEN]; // 0 -> MID",
        "extern const uint16_t audio_ramp_down[AUDIO_RAMP_LEN]; // MID -> 0",
        "",
    ]
    c = [
        "// Generated by tools/make_sounds.py. Do not edit.",
        '#include "sounds.h"',
        "",
        c_array("audio_ramp_up", up),
        "",
        c_array("audio_ramp_down", down),
        "",
    ]
    for n, v in levels:
        c += [c_array(n.lower(), v), ""]
        c[-2] = "static " + c[-2]
    c.append("const audio_sound_t audio_sounds[SND_COUNT] = {")
    c += [f"    [{n}] = {{{n.lower()}, {len(v)}u}}," for n, v in levels]
    c += ["};", ""]

    os.makedirs(out_dir, exist_ok=True)
    for fname, text in (("sounds.h", h), ("sounds.c", c)):
        path = os.path.join(out_dir, fname)
        new = "\n".join(text)
        # Leave the file alone when nothing changed, so it doesn't force a rebuild.
        if os.path.exists(path):
            with open(path, encoding="utf-8") as f:
                if f.read() == new:
                    continue
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(new)


def write_wav(path, levels):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(int(round(FS)))
        w.writeframes(b"".join(struct.pack("<h", (v - MID) * 256) for v in levels))


def chatter_demo(levels, seconds=12.0):
    """Mimics the firmware's chatter sequencer: random phrases, random gaps."""
    rng = random.Random(7)
    droids = [v for n, v in levels if n.startswith("SND_DROID_")]
    out, last = [], -1
    while len(out) < seconds * FS:
        if last < 0:
            i = rng.randrange(len(droids))
        else:
            i = rng.randrange(len(droids) - 1)
            i += i >= last  # never the same phrase twice in a row
        last = i
        out += droids[i]
        gap = rng.uniform(0.4, 0.9) if rng.random() < 0.12 else rng.uniform(0.04, 0.28)
        out += [MID] * n_samples(gap)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out-dir", required=True, help="where to write sounds.c/.h")
    ap.add_argument("--wav-dir", help="also write WAV previews here")
    args = ap.parse_args()

    rng = random.Random(12345)
    levels = [(n, quantize(x, rng)) for n, x in build_sounds()]
    up, down = ramps()
    write_c(args.out_dir, levels, up, down)

    total = sum(len(v) for _, v in levels) + 2 * len(up)
    print(f"make_sounds: {len(levels)} sounds, {total / FS:.1f} s, "
          f"{total * 2 / 1024:.0f} KiB of flash at {FS:.1f} Hz")

    if args.wav_dir:
        os.makedirs(args.wav_dir, exist_ok=True)
        for n, v in levels:
            write_wav(os.path.join(args.wav_dir, n.lower() + ".wav"), v)
        write_wav(os.path.join(args.wav_dir, "chatter_demo.wav"), chatter_demo(levels))
        print(f"make_sounds: WAV previews in {args.wav_dir}")


if __name__ == "__main__":
    main()
