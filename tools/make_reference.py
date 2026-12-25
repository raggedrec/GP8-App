#!/usr/bin/env python3
"""The stand-in for a real unit: runs the circuits in ngspice, a separate circuit simulator.

  --check [EFFECT ...]   fail unless the circuits meet Roland's published figures
  --write [EFFECT ...]   regenerate tests/reference/EFFECT.csv, which the C++ tests compare against

Without a name, every effect. Needs ngspice and nothing else. The circuit files are the same ones the app solves.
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
from typing import NamedTuple

ROOT = Path(__file__).resolve().parent.parent
CIRCUITS = ROOT / "circuits"
TABLES = ROOT / "tests" / "reference"

DBM_VOLTS = 0.7746          # 0 dBm, RMS
TEST_PEAK = 1.0954e-3       # -60 dBm sine, peak
CYCLES = 10                 # cycles measured
MOST_STEP = 2.5e-6          # seconds
LEAST_STEP = 0.5e-6
FREQUENCIES = [40, 82, 200, 1000, 3000, 6000, 12000]
INPUTS = [TEST_PEAK, 0.03, 0.3]                         # volts, peak


# --- Knobs to circuit values. These repeat the formulas in unit/ on purpose, so that a slip in one shows up against
# the other.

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
    amps = TRIM_AMPS[turbo] + volts / (4.7e3 + 4.7e3 / 2) / 2
    return min(20e3 * (amps / 355e-6) ** -0.9, 5e6)


# --- The chain

class Circuit(NamedTuple):
    file: str
    settings: dict = {}


def overdrive(turbo, tone, drive):
    return [Circuit(f"overdrive_turbo_{turbo.lower()}.cir",
                    {"drive_ohms": drive_ohms(drive, turbo), "zener_farads": 150e-12}),
            Circuit("overdrive_tone.cir", overdrive_tone(tone))]


# From knobs to circuits, in the rack's order.
EFFECTS = {"filter": None, "compressor": None, "overdrive": overdrive, "distortion": None, "phaser": None,
           "equalizer": None}


def chain(**on):
    """Every circuit from the guitar to SEND. The effects named are on, with their knobs. The others are bypassed."""
    out = [Circuit("input_amp.cir")]
    for effect, build in EFFECTS.items():
        if effect in on:
            out += build(**on[effect])
        else:
            out.append(Circuit("bypass_overdrive.cir" if effect == "overdrive" else "bypass.cir"))
    return out + [Circuit("send.cir")]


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


def run(circuits, source, step, stop, start):
    """Runs circuits in a row, each fed by a perfect follower. Returns the times and voltages ngspice solved."""
    deck = f"* rack\n.include {CIRCUITS / 'models.lib'}\nVguitar n0 0 {source}\n"
    for i, circuit in enumerate(circuits):
        deck += place(circuit.file, f"c{i}_", f"n{i}", f"o{i}", circuit.settings)
        deck += f"Ebuf{i} n{i + 1} 0 o{i} 0 1\n"
    if "{" in deck:
        sys.exit("a circuit setting was left empty")
    out = f"o{len(circuits) - 1}"
    deck += (f".options reltol=1e-6 vntol=1e-8 abstol=1e-13 trtol=1000\n.save v({out})\n.control\n"
             f"tran {step:g} {stop:g} {start:g} {step:g}\nset numdgt=12\nwrdata out v({out})\nquit\n.endc\n.end\n")
    with tempfile.TemporaryDirectory() as folder:
        Path(folder, "deck.cir").write_text(deck)
        result = subprocess.run(["ngspice", "-b", "deck.cir"], cwd=folder, capture_output=True, text=True)
        try:
            rows = [line.split() for line in Path(folder, "out").read_text().splitlines()]
        except FileNotFoundError:
            sys.exit("ngspice failed:\n" + (result.stdout + result.stderr)[-2000:])
    times, volts = [float(r[0]) for r in rows], [float(r[1]) for r in rows]
    if not times or times[-1] < stop * 0.999:
        sys.exit(f"ngspice stopped early for {circuits}, {source}")
    return times, volts


# --- Measuring

def average(times, values):
    total = sum((t1 - t0) * (a + b) / 2 for t0, t1, a, b in zip(times, times[1:], values, values[1:]))
    return total / (times[-1] - times[0])


def sine(circuits, hz, peak, settle=0.2):
    # Coarser steps than this put noise on the quiet harmonics, 50 to 60 dB below the note.
    # The top note has no harmonics below 20 kHz to protect.
    step = 1 / hz / 100 if 2 * hz > 20000 else max(LEAST_STEP, min(MOST_STEP, 1 / hz / 667))
    return run(circuits, f"SIN(0 {peak:g} {hz:g})", step, settle + CYCLES / hz, settle)


def square(circuits, hz, peak, settle=0.2):
    """Two cycles of a square wave."""
    period = 1 / hz
    return run(circuits, f"PULSE({-peak:g} {peak:g} 0 1u 1u {period / 2 - 1e-6:g} {period:g})", period / 1000,
               settle + 2 * period, settle)


def level_dbm(circuits, hz=1000, peak=TEST_PEAK):
    times, volts = sine(circuits, hz, peak)
    middle = average(times, volts)
    rms = math.sqrt(average(times, [(v - middle) ** 2 for v in volts]))
    return 20 * math.log10(rms / DBM_VOLTS)


def harmonics(circuits, hz, peak, settle=0.2):
    """The first five, in dB from 1 V peak. "nan" above 20 kHz."""
    times, volts = sine(circuits, hz, peak, settle)
    out = []
    for n in range(1, 6):
        if n * hz > 20000:
            out.append("nan")
            continue
        spin = [v * cmath.exp(-2j * math.pi * n * hz * t) for t, v in zip(times, volts)]
        real, imag = average(times, [s.real for s in spin]), average(times, [s.imag for s in spin])
        out.append(f"{20 * math.log10(max(2 * math.hypot(real, imag), 1e-9)):.3f}")
    return out


# --- Each effect's checks: a list of functions, each returning (name, what was found and wanted, good or not)

def level_check(name, want, margin, circuits, **test):
    def check():
        found = level_dbm(circuits, **test)
        return name, f"{found:.2f} dBm, want {want:.1f} +/- {margin}", abs(found - want) <= margin
    return check


def overdrive_square():
    """Service notes page 9: 1 V from top to bottom, balanced, and each top falls by about a third before it ends."""
    times, volts = square(chain(overdrive=dict(turbo="ON", tone=50, drive=100)), 200, 0.06)
    top, bottom = max(volts), min(volts)
    end = [v for t, v in zip(times, volts) if t >= times[0] + 0.0002][0]  # the top lasts until just after the input turns
    sag = 1 - end / top
    return ("Turbo ON square wave", f"{top:+.3f} and {bottom:+.3f} V, tops fall {100 * sag:.0f}%, "
            "want 1.0 V +/- 0.15 top to bottom, balanced, falling 32% +/- 6",
            abs(top - bottom - 1.0) <= 0.15 and abs(top + bottom) < 0.08 and abs(sag - 0.32) <= 0.06)


CHECKS = {
    "overdrive": [
        level_check("Turbo ON level", -20, 0.3, chain(overdrive=dict(turbo="ON", tone=50, drive=100))),
        level_check("Turbo OFF level", -25, 0.3, chain(overdrive=dict(turbo="OFF", tone=50, drive=100))),
        overdrive_square,
    ],
}

# --- Each effect's table: its settings by name, then a note and a level for every row


class Table(NamedTuple):
    settings: dict              # name to knobs
    notes: list                 # (frequency, peak volts)
    settle: float = 0.2         # seconds before measuring


OVERDRIVE_NOTES = [(hz, peak) for hz in FREQUENCIES for peak in INPUTS]
REFERENCES = {
    "overdrive": Table({f"Turbo {turbo}, knobs at {k}": dict(turbo=turbo, tone=k, drive=k)
                        for turbo in ("ON", "OFF") for k in (0, 50, 100)}, OVERDRIVE_NOTES),
}


def write(effects, pool):
    rows = [(effect, name, hz, peak) for effect in effects for name in REFERENCES[effect].settings
            for hz, peak in REFERENCES[effect].notes]

    def measure(row):
        effect, name, hz, peak = row
        table = REFERENCES[effect]
        return harmonics(chain(**{effect: table.settings[name]}), hz, peak, table.settle)

    # Slowest first, so no long run is left alone at the end.
    order = sorted(rows, key=lambda row: -row[2])
    done = dict(zip(order, pool.map(measure, order)))
    TABLES.mkdir(parents=True, exist_ok=True)
    for effect in effects:
        path = TABLES / f"{effect}.csv"
        settings = REFERENCES[effect].settings
        knobs = list(next(iter(settings.values())))
        with open(path, "w", newline="") as file:
            out = csv.writer(file, lineterminator="\n")
            out.writerow(["set", *knobs, "settle", "freq_hz", "input_vpeak", "h1", "h2", "h3", "h4", "h5"])
            for row in rows:
                if row[0] == effect:
                    out.writerow([row[1], *settings[row[1]].values(), REFERENCES[effect].settle, row[2],
                                  f"{row[3]:g}", *done[row]])
        print(f"wrote {path.relative_to(ROOT)}")


def check(effects, pool):
    good = True
    for name, text, passed in pool.map(lambda test: test(), [test for effect in effects for test in CHECKS[effect]]):
        print(f"{name}: {text}: {'ok' if passed else 'FAILED'}")
        good = good and passed
    return good


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--write", action="store_true")
    parser.add_argument("effects", nargs="*", metavar="EFFECT")
    args = parser.parse_args()
    known = [effect for effect, build in EFFECTS.items() if build]
    if not (args.check or args.write):
        parser.error("choose --check or --write")
    if set(args.effects) - set(known):
        parser.error("the effects are " + ", ".join(known))
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        if args.check and not check(args.effects or known, pool):
            sys.exit(1)
        if args.write:
            write(args.effects or known, pool)


if __name__ == "__main__":
    main()
