#!/usr/bin/env python3
"""Generate the Subway Surfers (fan clone) sound effects: 11025 Hz, 16-bit
mono WAV. A short UI click, a rising jump, a rolling slide, a lane swish, a
bright two-note coin ding, a rising power-up arpeggio and a heavy crash thud.
Writes extra_apps/subwaysurfers/sfx_data.h. Run from the repo root."""
import math, random, struct

SR = 11025
TWO_PI = 2.0 * math.pi


def env(t, dur, attack, decay, release=0.008):
    if t < attack:
        return t / attack
    if t > dur - release:
        return max(0.0, (dur - t) / release)
    return math.exp(-decay * (t - attack))


def tone(f0, f1, dur, amp, attack, decay, harm=((1, 1),)):
    n = int(SR * dur)
    out = []
    ph = 0.0
    for i in range(n):
        t = i / SR
        f = f0 + (f1 - f0) * (t / dur)
        ph += TWO_PI * f / SR
        s = sum(g * math.sin(k * ph) for k, g in harm)
        out.append(amp * env(t, dur, attack, decay) * s)
    return out


def bell(freq, dur, amp, decay, partials):
    n = int(SR * dur)
    out = []
    for i in range(n):
        t = i / SR
        e = min(1.0, t / 0.002) * min(1.0, max(0.0, (dur - t) / 0.012))
        s = 0.0
        for ratio, g in partials:
            s += g * math.sin(TWO_PI * freq * ratio * t) * math.exp(-decay * (1.0 + 0.5 * (ratio - 1.0)) * t)
        out.append(amp * e * s)
    return out


def noise(dur, amp, seed, attack, decay, lp):
    rnd = random.Random(seed)
    n = int(SR * dur)
    out = []
    y = 0.0
    for i in range(n):
        t = i / SR
        y += lp * (rnd.uniform(-1, 1) - y)
        out.append(amp * env(t, dur, attack, decay, release=0.01) * y)
    return out


def swish(dur, amp, seed, f0, f1, f2):
    """Band-passed noise that sweeps up and back down."""
    rnd = random.Random(seed)
    n = int(SR * dur)
    out = []
    lo = hi = 0.0
    for i in range(n):
        u = i / (SR * dur)
        f = f0 + (f1 - f0) * min(1.0, u / 0.4) if u < 0.4 else f1 + (f2 - f1) * ((u - 0.4) / 0.6)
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
    f = min(36, n // 4)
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


WARM = ((1.0, 1.0), (2.0, 0.36), (3.0, 0.14))
BRIGHT = ((1.0, 1.0), (2.0, 0.30), (3.0, 0.10))

SOUNDS = {
    # UI click: soft wooden tap
    "click": mix(
        [
            (0.0, noise(0.024, 0.5, 7, attack=0.0006, decay=170, lp=0.55), 0.45),
            (0.0, tone(1120, 720, 0.040, 0.5, attack=0.0008, decay=90), 0.55),
        ],
        0.055, peak=0.48,
    ),
    # jump: springy upward sweep
    "jump": mix(
        [
            (0.0, tone(360, 820, 0.16, 0.46, attack=0.006, decay=8, harm=WARM), 1.0),
            (0.0, tone(180, 410, 0.15, 0.24, attack=0.006, decay=8, harm=((1, 1), (2, 0.2))), 0.6),
            (0.0, swish(0.13, 0.4, 5, f0=700, f1=1900, f2=1100), 0.35),
        ],
        0.17, peak=0.55,
    ),
    # roll: short slide under a sign
    "roll": mix(
        [
            (0.0, swish(0.16, 0.9, 9, f0=1500, f1=600, f2=300), 1.0),
            (0.0, noise(0.15, 0.5, 4, attack=0.006, decay=13, lp=0.2), 0.55),
            (0.0, tone(220, 120, 0.10, 0.25, attack=0.01, decay=18, harm=((1, 1), (2, 0.2))), 0.5),
        ],
        0.16, peak=0.50,
    ),
    # lane change: quick side swish
    "lane": mix(
        [
            (0.0, swish(0.08, 0.8, 3, f0=800, f1=2600, f2=1500), 1.0),
            (0.0, noise(0.018, 0.2, 6, attack=0.001, decay=160, lp=0.7), 0.25),
        ],
        0.08, peak=0.42,
    ),
    # coin: bright two-note ding B5 -> E6
    "coin": mix(
        [
            (0.0, bell(987.77, 0.075, 0.44, 26, BRIGHT), 1.0),
            (0.045, bell(1318.51, 0.115, 0.52, 16, BRIGHT), 1.0),
            (0.045, bell(2637.02, 0.10, 0.12, 24, ((1, 1), (1.5, 0.3))), 1.0),
            (0.0, noise(0.012, 0.2, 11, attack=0.0006, decay=170, lp=0.8), 0.3),
        ],
        0.16, peak=0.58,
    ),
    # power-up: rising C major arpeggio
    "power": mix(
        [
            (0.0, tone(523.25, 523.25, 0.11, 0.40, attack=0.004, decay=8, harm=WARM), 1.0),
            (0.070, tone(659.25, 659.25, 0.11, 0.40, attack=0.004, decay=8, harm=WARM), 1.0),
            (0.140, tone(783.99, 783.99, 0.11, 0.42, attack=0.004, decay=8, harm=WARM), 1.0),
            (0.210, tone(1046.5, 1046.5, 0.15, 0.46, attack=0.004, decay=6, harm=WARM), 1.0),
            (0.210, bell(2093.0, 0.15, 0.16, 15, ((1, 1), (2.0, 0.35))), 0.9),
        ],
        0.36, peak=0.60,
    ),
    # crash: heavy thud with a noisy burst
    "crash": mix(
        [
            (0.0, noise(0.50, 0.9, 21, attack=0.002, decay=7, lp=0.18), 1.0),
            (0.0, tone(170, 48, 0.34, 0.62, attack=0.002, decay=8, harm=((1, 1), (2, 0.35), (3, 0.12))), 1.0),
            (0.0, noise(0.12, 0.5, 23, attack=0.001, decay=28, lp=0.85), 0.5),
            (0.03, bell(420, 0.22, 0.26, 12, ((1, 1), (1.48, 0.5), (2.37, 0.3))), 0.7),
        ],
        0.52, peak=0.62,
    ),
}


def main():
    parts = ["/* Generated by host/gen_sfx.py: original effects (11025 Hz, 16-bit mono WAV). */\n"]
    total = 0
    for name, samples in SOUNDS.items():
        data = wav_bytes(samples)
        assert 44 < len(data) <= 20480, name
        total += len(data)
        dur = (len(data) - 44) / 2 / SR
        parts.append(f"\n/* {name}: {dur:.2f} s, {len(data)} bytes */\n")
        parts.append(f"static const uint8_t SFX_{name.upper()}_WAV[{len(data)}] = {{\n")
        for i in range(0, len(data), 16):
            parts.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",\n")
        parts.append("};\n")
    out = "extra_apps/subwaysurfers/sfx_data.h"
    with open(out, "w") as f:
        f.write("".join(parts))
    print("wrote", out)
    for name, samples in SOUNDS.items():
        n = len(wav_bytes(samples))
        print("  %-6s %5d bytes %.2f s" % (name, n, (n - 44) / 2 / SR))
    print("total %d bytes" % total)


if __name__ == "__main__":
    main()
