#!/usr/bin/env python3
"""The stand-in for a real unit: runs the circuits in ngspice, a separate circuit simulator.

  --check   fail unless the circuits meet Roland's published overdrive figures
  --write   regenerate tests/reference/overdrive.csv, which the C++ tests compare against

Needs ngspice and nothing else. The circuit files are the same ones the app solves.
"""
import argparse
import cmath
import csv
import math
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CIRCUITS = ROOT / "circuits"
CSV = ROOT / "tests" / "reference" / "overdrive.csv"

DBM_VOLTS = 0.7746          # 0 dBm, RMS
TEST_PEAK = 1.0954e-3       # -60 dBm sine, peak
SETTLE = 0.2                # seconds before measuring
CYCLES = 10                 # cycles measured
MOST_STEP = 2.5e-6          # seconds
LEAST_STEP = 0.5e-6

SETTINGS = [(0, 0), (50, 50), (100, 100)]               # TONE, DRIVE
FREQUENCIES = [40, 82, 200, 1000, 3000, 6000, 12000]
INPUTS = [TEST_PEAK, 0.03, 0.3]                         # volts, peak

# These repeat the formulas in unit/Controls.cpp on purpose, so that a slip in one shows up against the other.
TONE_CHIP_BETA = 100
TRIM_AMPS = {"ON": 24.50e-6, "OFF": 9.945e-6}


def joined(*sources):
    """Resistors meeting at one pin, each (volts at the far end, ohms)."""
    ohms = 1 / sum(1 / r for _, r in sources)
    return ohms * sum(v / r for v, r in sources), ohms


def tone_chip_gains(pins, top, bottom, chips=1, rc=1.5e3):
    """The gain of each half of an M5241L whose control pins, each (volts, ohms), share one pin 3."""
    amps = 340e-6 * 3327 / (rc + 1527) / TONE_CHIP_BETA
    volts3, ohms3 = joined((15, top), (0, bottom), (15, 30e3 / chips), (-15, 30e3 / chips))
    gains = [0.5] * len(pins)
    for _ in range(300):
        reference = volts3 - ohms3 * amps * sum(1 - g for g in gains)
        gains = [0.7 * g + 0.3 / (1 + math.exp((reference - v + r * amps * g) / 0.02585))
                 for (v, r), g in zip(pins, gains)]
    return gains


def overdrive_tone(tone):
    pin6 = joined((15, 470e3), (5 * tone / 100, 154.7e3), (0, 4.7e3))
    pin7 = joined((15, 100e3), (0, 2.2e3))
    treble, everything = tone_chip_gains([pin6, pin7], 82e3, 1.5e3)
    return {"treble": treble, "sum": everything}


def drive_ohms(drive, turbo):
    volts = 5 * (1 - drive / 100)
    amps = TRIM_AMPS[turbo] + volts / 7050 / 2
    return min(20e3 * (amps / 355e-6) ** -0.9, 5e6)


NODE_COUNT = {"V": 2, "R": 2, "C": 2, "J": 3, "Q": 3, "D": 2, "E": 4}
CHIP_NODE_COUNT = {"opamp": 3, "amp": 2, "ota": 2}


def place(filename, prefix, node_in, node_out, settings=None):
    """One circuit file as ngspice text, with its private names made unique and its settings filled in."""
    lines = []
    for line in (CIRCUITS / filename).read_text().splitlines():
        words = line.split()
        if not words or words[0].startswith((".", "*")):
            continue
        if words[0][0].upper() == "X":
            count = next(n for kind, n in CHIP_NODE_COUNT.items() if words[1 + n] == kind)
        else:
            count = NODE_COUNT[words[0][0].upper()]
        names = {"0": "0", "in": node_in, "out": node_out}
        nodes = [names.get(n, prefix + n) for n in words[1:1 + count]]
        text = " ".join([words[0][0] + prefix + words[0]] + nodes + words[1 + count:])
        for name, value in (settings or {}).items():
            text = text.replace("{" + name + "}", repr(value))
        lines.append(text)
    return "\n".join(lines) + "\n"


def run(turbo, tone, drive, source, step, stop, start):
    """Runs the whole chain, guitar input to SEND. Returns the times and voltages ngspice solved."""
    overdrive = {"drive_ohms": drive_ohms(drive, turbo), "zener_farads": 150e-12}
    deck = (
        "* rack\n.include " + str(CIRCUITS / "models.lib") + "\n"
        + f"Vguitar in 0 {source}\n"
        + place("input_amp.cir", "a_", "in", "n1")
        + place(f"overdrive_turbo_{turbo.lower()}.cir", "b_", "n1", "n2", overdrive)
        + "Ebuf1 n3 0 n2 0 1\n"
        + place("overdrive_tone.cir", "c_", "n3", "n4", overdrive_tone(tone))
        + "Ebuf2 n5 0 n4 0 1\n"
        + place("send.cir", "d_", "n5", "send")
        + ".options reltol=1e-6 vntol=1e-8 abstol=1e-13 trtol=1000\n.save v(send)\n.control\n"
        + f"tran {step:g} {stop:g} {start:g} {step:g}\nset numdgt=12\nwrdata out v(send)\nquit\n.endc\n.end\n"
    )
    if "{" in deck.split(".control")[0]:
        sys.exit("a circuit setting was left empty")
    with tempfile.TemporaryDirectory() as folder:
        Path(folder, "deck.cir").write_text(deck)
        result = subprocess.run(["ngspice", "-b", "deck.cir"], cwd=folder, capture_output=True, text=True)
        try:
            rows = [line.split() for line in Path(folder, "out").read_text().splitlines()]
        except FileNotFoundError:
            sys.exit("ngspice failed:\n" + (result.stdout + result.stderr)[-2000:])
    times, volts = [float(r[0]) for r in rows], [float(r[1]) for r in rows]
    if not times or times[-1] < stop * 0.999:
        sys.exit(f"ngspice stopped early for Turbo {turbo}, TONE {tone}, DRIVE {drive}, {source}")
    return times, volts


def average(times, values):
    total = sum((t1 - t0) * (a + b) / 2 for t0, t1, a, b in zip(times, times[1:], values, values[1:]))
    return total / (times[-1] - times[0])


def sine(turbo, tone, drive, hz, peak):
    # Coarser steps than this put noise on the quiet harmonics, 50 to 60 dB below the note.
    # The top note has no harmonics below 20 kHz to protect.
    step = 1 / hz / 100 if 2 * hz > 20000 else max(LEAST_STEP, min(MOST_STEP, 1 / hz / 667))
    return run(turbo, tone, drive, f"SIN(0 {peak:g} {hz:g})", step, SETTLE + CYCLES / hz, SETTLE)


def level_dbm(turbo):
    times, volts = sine(turbo, 50, 100, 1000, TEST_PEAK)
    middle = average(times, volts)
    rms = math.sqrt(average(times, [(v - middle) ** 2 for v in volts]))
    return 20 * math.log10(rms / DBM_VOLTS)


def square_top_bottom():
    period = 1 / 200
    source = f"PULSE(-0.06 0.06 0 1u 1u {period / 2 - 1e-6:g} {period:g})"
    _, volts = run("ON", 50, 100, source, period / 1000, SETTLE + 2 * period, SETTLE)
    return max(volts), min(volts)


def harmonics(row):
    turbo, tone, drive, hz, peak = row
    times, volts = sine(turbo, tone, drive, hz, peak)
    out = []
    for n in range(1, 6):
        if n * hz > 20000:
            out.append("nan")
            continue
        spin = [v * cmath.exp(-2j * math.pi * n * hz * t) for t, v in zip(times, volts)]
        real, imag = average(times, [s.real for s in spin]), average(times, [s.imag for s in spin])
        out.append(f"{20 * math.log10(max(2 * math.hypot(real, imag), 1e-9)):.3f}")
    return [turbo, tone, drive, hz, f"{peak:g}"] + out


def check(pool):
    on, off = pool.submit(level_dbm, "ON"), pool.submit(level_dbm, "OFF")
    square = pool.submit(square_top_bottom)
    top, bottom = square.result()
    results = [
        ("Turbo ON level", f"{on.result():.2f} dBm, want -20.0 +/- 0.3", abs(on.result() + 20) <= 0.3),
        ("Turbo OFF level", f"{off.result():.2f} dBm, want -25.0 +/- 0.3", abs(off.result() + 25) <= 0.3),
        ("Turbo ON square wave", f"{top:+.3f} and {bottom:+.3f} V, want 1.0 V +/- 0.15 top to bottom, balanced",
         abs(top - bottom - 1.0) <= 0.15 and abs(top + bottom) < 0.08),
    ]
    for name, text, good in results:
        print(f"{name}: {text}: {'ok' if good else 'FAILED'}")
    return all(good for *_, good in results)


def write(pool):
    rows = [(turbo, tone, drive, hz, peak) for turbo in ("ON", "OFF") for tone, drive in SETTINGS
            for hz in FREQUENCIES for peak in INPUTS]
    # Slowest first, so no long run is left alone at the end.
    order = sorted(range(len(rows)), key=lambda i: -rows[i][3])
    done = dict(zip(order, pool.map(harmonics, [rows[i] for i in order])))
    CSV.parent.mkdir(parents=True, exist_ok=True)
    with open(CSV, "w", newline="") as file:
        out = csv.writer(file, lineterminator="\n")
        out.writerow("turbo,tone,drive,freq_hz,input_vpeak,h1,h2,h3,h4,h5".split(","))
        out.writerows(done[i] for i in range(len(rows)))
    print(f"wrote {len(rows)} rows to {CSV.relative_to(ROOT)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    if not (args.check or args.write):
        parser.error("choose --check or --write")
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        if args.check and not check(pool):
            sys.exit(1)
        if args.write:
            write(pool)


if __name__ == "__main__":
    main()
