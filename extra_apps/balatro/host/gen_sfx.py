#!/usr/bin/env python3
"""Generate the Balatro (fan clone) sound effects: 11025 Hz, 16-bit mono WAV.
Poker-table sounds: a soft card tap, a card swoosh, a chip clink, a rising
two-note chime for mult, a bright bell ding for the score, a short C-major
fanfare for a win, a falling minor phrase for a loss, and a ka-ching for a
purchase. Writes extra_apps/balatro/sfx_data.h. Run from the repo root."""
import math, random, struct

SR = 11025
TWO_PI = 2.0 * math.pi


def adsr(t, dur, attack, decay, release=0.008):
    if t < attack:
        return t / attack
    if t > dur - release:
        return max(0.0, (dur - t) / release)
    return math.exp(-decay * (t - attack))


def tone(f0, f1, dur, amp, attack, decay, harm, vib=0.0):
    n = int(SR * dur)
    out = []
    ph = 0.0
    for i in range(n):
        t = i / SR
        f = f0 + (f1 - f0) * (t / dur)
        if vib:
            f *= 1.0 + vib * math.sin(TWO_PI * 5.5 * t)
        ph += TWO_PI * f / SR
        s = sum(g * math.sin(k * ph) for k, g in harm)
        out.append(amp * adsr(t, dur, attack, decay) * s)
    return out


def bell(freq, dur, amp, decay, partials):
    """Small bell: fixed partials with faster decay on the upper ones."""
    n = int(SR * dur)
    out = []
    for i in range(n):
        t = i / SR
        env = min(1.0, t / 0.002) * min(1.0, max(0.0, (dur - t) / 0.01))
        s = 0.0
        for ratio, g in partials:
            s += g * math.sin(TWO_PI * freq * ratio * t) * math.exp(-decay * (1.0 + 0.6 * (ratio - 1.0)) * t)
        out.append(amp * env * s)
    return out


def noise(dur, amp, seed, attack, decay, lp):
    rnd = random.Random(seed)
    n = int(SR * dur)
    out = []
    y = 0.0
    for i in range(n):
        t = i / SR
        y += lp * (rnd.uniform(-1, 1) - y)
        out.append(amp * adsr(t, dur, attack, decay, release=0.006) * y)
    return out


def swish(dur, amp, seed, f0, f1, f2):
    """Card swoosh: band-passed noise that sweeps up and back down."""
    rnd = random.Random(seed)
    n = int(SR * dur)
    out = []
    lo = hi = 0.0
    for i in range(n):
        u = i / (SR * dur)
        if u < 0.42:
            f = f0 + (f1 - f0) * (u / 0.42)
        else:
            f = f1 + (f2 - f1) * ((u - 0.42) / 0.58)
        c = 1.0 - math.exp(-TWO_PI * f / SR)
        x = rnd.uniform(-1, 1)
        lo += c * (x - lo)
        hi += c * 0.35 * (lo - hi)
        out.append(amp * (math.sin(math.pi * u) ** 1.4) * (lo - hi) * 3.0)
    return out


def mix(parts, dur, peak):
    n = int(SR * dur)
    out = [0.0] * n
    for at, src, gain in parts:
        off = int(SR * at)
        for i, v in enumerate(src):
            if off + i < n:
                out[off + i] += v * gain
    pk = max(1e-6, max(abs(v) for v in out))
    out = [v * (peak / pk) for v in out]
    f = min(40, n // 4)
    for i in range(f):
        g = i / f
        out[i] *= g
        out[n - 1 - i] *= g
    return out


def wav_bytes(samples):
    pcm = b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples)
    header = (b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt " +
              struct.pack("<IHHIIHH", 16, 1, 1, SR, SR * 2, 2, 16) +
              b"data" + struct.pack("<I", len(pcm)))
    return header + pcm


WARM = ((1.0, 1.0), (2.0, 0.38), (3.0, 0.16), (4.0, 0.06))

SOUNDS = {
    # button tap: soft card on felt
    "click": mix(
        [
            (0.0, noise(0.030, 0.55, 7, attack=0.0006, decay=150, lp=0.55), 0.42),
            (0.0, tone(1060, 640, 0.040, 0.50, attack=0.0008, decay=95, harm=((1, 1), (2, 0.25), (3, 0.08))), 0.58),
            (0.0, tone(430, 380, 0.022, 0.30, attack=0.0008, decay=120, harm=((1, 1),)), 0.25),
        ],
        0.055,
        peak=0.50,
    ),
    # play/discard: a card flick through the air
    "play": mix(
        [
            (0.0, swish(0.14, 0.60, 3, f0=520, f1=2200, f2=650), 1.0),
            (0.02, tone(500, 790, 0.10, 0.22, attack=0.015, decay=7, harm=((1, 1), (2, 0.2)), vib=0.006), 0.42),
            (0.0, noise(0.018, 0.25, 5, attack=0.001, decay=140, lp=0.7), 0.3),
        ],
        0.16,
        peak=0.52,
    ),
    # scoring card: poker chip clink
    "chip": mix(
        [
            (0.0, bell(2093.0, 0.07, 0.55, 46, ((1.0, 1.0), (1.48, 0.55), (2.51, 0.30))), 1.0),
            (0.0, noise(0.014, 0.35, 11, attack=0.0005, decay=170, lp=0.8), 0.35),
            (0.0, tone(520, 390, 0.026, 0.25, attack=0.0008, decay=95, harm=((1, 1),)), 0.25),
        ],
        0.075,
        peak=0.55,
    ),
    # joker bonus: rising two-note chime
    "mult": mix(
        [
            (0.0, bell(659.25, 0.11, 0.48, 21, ((1, 1), (2, 0.24), (3, 0.08))), 1.0),
            (0.055, bell(987.77, 0.13, 0.55, 18, ((1, 1), (2, 0.22), (3, 0.07))), 1.0),
            (0.002, noise(0.012, 0.15, 13, attack=0.0006, decay=160, lp=0.7), 0.3),
        ],
        0.19,
        peak=0.58,
    ),
    # total score: bright coin-bell ding
    "score": mix(
        [
            (0.0, bell(1568.0, 0.23, 0.52, 11, ((1.0, 1.0), (1.5, 0.50), (2.0, 0.34), (3.0, 0.12))), 1.0),
            (0.012, bell(2349.3, 0.20, 0.36, 15, ((1.0, 1.0), (1.5, 0.30), (2.0, 0.10))), 0.8),
            (0.0, noise(0.016, 0.28, 17, attack=0.0005, decay=170, lp=0.85), 0.35),
        ],
        0.24,
        peak=0.57,
    ),
    # blind cleared: short C-major fanfare
    "win": mix(
        [
            (0.0, tone(523.25, 523.25, 0.13, 0.42, attack=0.008, decay=7, harm=WARM), 1.0),
            (0.085, tone(659.25, 659.25, 0.13, 0.42, attack=0.008, decay=7, harm=WARM), 1.0),
            (0.170, tone(783.99, 783.99, 0.13, 0.42, attack=0.008, decay=7, harm=WARM), 1.0),
            (0.255, tone(1046.5, 1046.5, 0.27, 0.46, attack=0.008, decay=5, harm=WARM), 1.0),
            (0.255, tone(1318.5, 1318.5, 0.25, 0.22, attack=0.010, decay=6, harm=((1, 1), (2, 0.25))), 0.8),
            (0.0, tone(130.81, 130.81, 0.23, 0.22, attack=0.012, decay=5, harm=((1, 1), (2, 0.3))), 1.0),
            (0.255, bell(2093.0, 0.24, 0.16, 16, ((1.0, 1.0), (2.76, 0.45), (5.40, 0.18))), 0.7),
        ],
        0.58,
        peak=0.62,
    ),
    # run lost: falling minor phrase
    "lose": mix(
        [
            (0.0, tone(220.0, 216.0, 0.21, 0.40, attack=0.012, decay=4.5, harm=WARM), 1.0),
            (0.17, tone(174.61, 172.0, 0.21, 0.40, attack=0.012, decay=4.5, harm=WARM), 1.0),
            (0.34, tone(146.83, 139.0, 0.31, 0.44, attack=0.012, decay=3.6, harm=WARM, vib=0.004), 1.0),
            (0.34, tone(73.42, 73.42, 0.30, 0.22, attack=0.020, decay=3.2, harm=((1, 1), (2, 0.25))), 1.0),
            (0.0, noise(0.05, 0.12, 23, attack=0.004, decay=40, lp=0.25), 0.4),
        ],
        0.68,
        peak=0.56,
    ),
    # shop purchase: ka-ching
    "buy": mix(
        [
            (0.0, bell(2637.0, 0.06, 0.42, 62, ((1.0, 1.0), (1.34, 0.50), (2.10, 0.22))), 0.8),
            (0.0, noise(0.014, 0.30, 19, attack=0.0005, decay=170, lp=0.85), 0.35),
            (0.062, bell(1568.0, 0.22, 0.50, 12, ((1.0, 1.0), (1.5, 0.55), (2.0, 0.34), (3.0, 0.12))), 1.0),
            (0.075, bell(2093.0, 0.20, 0.30, 14, ((1.0, 1.0), (1.5, 0.30), (2.0, 0.10))), 0.8),
        ],
        0.30,
        peak=0.58,
    ),
}


def main():
    wavs = {k: wav_bytes(v) for k, v in SOUNDS.items()}
    total = sum(len(v) for v in wavs.values())
    lines = [
        "/* Generated sound effects for Balatro (fan clone). 11025 Hz, 16-bit mono WAV. */",
        "#ifndef BALATRO_SFX_DATA_H",
        "#define BALATRO_SFX_DATA_H",
        "#include <stdint.h>",
        "",
    ]
    for k, data in wavs.items():
        lines.append("static const uint8_t SFX_%s_WAV[%d] = {" % (k.upper(), len(data)))
        for i in range(0, len(data), 16):
            row = ",".join("0x%02x" % b for b in data[i:i + 16])
            lines.append("    " + row + ("," if i + 16 < len(data) else ""))
        lines.append("};")
        lines.append("")
    lines.append("/* total %d bytes */" % total)
    lines.append("#endif")
    out = "extra_apps/balatro/sfx_data.h"
    with open(out, "w") as f:
        f.write("\n".join(lines) + "\n")
    for k, data in wavs.items():
        print("%-6s %5d bytes %.2fs" % (k, len(data), (len(data) - 44) / 2 / SR))
    print("total  %d bytes -> %s" % (total, out))


if __name__ == "__main__":
    main()
