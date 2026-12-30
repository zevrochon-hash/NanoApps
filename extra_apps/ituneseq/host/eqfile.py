#!/usr/bin/env python3
"""Make an iTunesEQ import file (eq.txt) from iTunes Equalizer values.

Read the 11 slider values off the iTunes Equalizer window (preamp, then
32, 64, 125, 250, 500, 1K, 2K, 4K, 8K, 16K in dB; whole numbers from -12
to +12), then run:

    python3 eqfile.py -4 -6 -1 -7 -2 1 -1 7 1 -3 -1

That example is the "AKG K52" curve from the screenshot. It writes eq.txt
in the current folder. Copy eq.txt to Data/iTunesEQ/eq.txt on the iPod
(the iPod's disk under Data/iTunesEQ/). On the next launch of iTunes EQ the
curve appears as the "IMPORTED" preset, left of MY EQ in the preset ring.
"""
import argparse
import os
import sys

BANDS = ["PREAMP", "32", "64", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"]


def main():
    ap = argparse.ArgumentParser(description="Write eq.txt for the iTunes EQ app.")
    ap.add_argument("-o", "--out", default="eq.txt", help="output file (default: eq.txt)")
    ap.add_argument("values", nargs=11, type=int, metavar="dB",
                    help="preamp and 10 band values, -12..12")
    a = ap.parse_args()
    for name, v in zip(BANDS, a.values):
        if v < -12 or v > 12:
            sys.exit("%s: %d is out of range (-12..+12)" % (name, v))
    with open(a.out, "w") as f:
        f.write(" ".join(str(v) for v in a.values) + "\n")
    print("wrote %s: %s" % (os.path.abspath(a.out), a.values))
    print("Copy it to Data/iTunesEQ/eq.txt on the iPod (the name must be eq.txt).")


if __name__ == "__main__":
    main()
