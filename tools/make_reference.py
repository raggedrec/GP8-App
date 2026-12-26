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
import re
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


def tone_gains(tone, knob_ohms):
    """The overdrive's TONE has 150K in its line, the distortion's 120K."""
    pin6 = joined((15, 470e3), (5 * tone / 100, knob_ohms + 4.7e3), (0, 4.7e3))
    pin7 = joined((15, 100e3), (0, 2.2e3))
    treble, everything = tone_chip_gains([pin6, pin7], 82e3, 1.5e3)
    return {"treble": treble, "sum": everything}


def drive_ohms(drive, turbo):
    volts = 5 * (1 - drive / 100)
    amps = TRIM_AMPS[turbo] + volts / (4.7e3 + 4.7e3 / 2) / 2
    return min(20e3 * (amps / 355e-6) ** -0.9, 5e6)


# --- The chain

class Side(NamedTuple):
    """A circuit that listens to the main one and controls it. It is driven by "volts"."""
    file: str
    settings: dict
    volts: str


class Circuit(NamedTuple):
    """In "volts", and in a setting that is a formula, [node] is a voltage here and [side.node] one in a side circuit."""
    file: str
    settings: dict = {}
    sides: dict = {}            # name to Side


def filter_chip_gains(sens, q):
    """Q's half of IC60, and SENS's."""
    q, sens = (joined((5 * v / 100, 47e3 + 4.7e3), (0, 4.7e3)) for v in (100 - q, sens))
    return tone_chip_gains([q, sens], 82e3, 1.5e3)


def sweep_gain(volts):
    """The M5207L: a straight line from 0.04 V to -0.5 at 1 V, with its corner rounded. As a formula for ngspice, whose
    exp() silently stops growing at 228."""
    above = f"({volts}-0.04)"
    return f"-0.5*(max(0,{above})+0.005*ln(1+exp(-abs({above})/0.005)))/0.96"


def filter_circuit(sens, cutoff, q, direction):
    q_gain, sens_gain = filter_chip_gains(sens, q)
    switches = (100, 1e9) if direction == "UP" else (1e9, 100)
    return [Circuit("filter_input.cir"), Circuit("filter.cir", {"q": q_gain, "sweep": sweep_gain("[sweep.out]")}, {
        "envelope": Side("filter_envelope.cir", {"sens": sens_gain}, "[in]"),
        "smoothing": Side("filter_smoothing.cir", {}, "min(13.5,5*abs([envelope.out]))"),
        "sweep": Side("filter_sweep.cir", {"cutoff": 5 * (1 - cutoff / 100), "up_ohms": switches[0],
                                           "down_ohms": switches[1]}, "[smoothing.out]")})]


def compressor(attack, sustain):
    attack_gain = tone_chip_gains([joined((5 * attack / 100, 47e3 + 4.7e3), (0, 4.7e3)), (0, 1)], 82e3, 1.5e3)[0]
    # Op-amp 67a, which turns SUSTAIN's voltage over and lifts it.
    ceiling = -(5 * (1 - sustain / 100) * 150e3 / (82e3 + 4.7e3) - 15 * 150e3 / 220e3)
    # The uPC1252H2: 5.9 mV per decibel. It turns the signal over, and so does the op-amp after it.
    gain = "pow(10,[level.out]/0.0059/20)"
    return [Circuit("compressor.cir", {"gain": f"-{gain}", "most": f"0.00225/(1+{gain})"}, {
        "level": Side("compressor_level.cir", {"attack": attack_gain, "ceiling": ceiling}, "[co]")})]


def overdrive(turbo, tone, drive):
    return [Circuit(f"overdrive_turbo_{turbo.lower()}.cir",
                    {"drive_ohms": drive_ohms(drive, turbo), "zener_farads": 150e-12}),
            Circuit("overdrive_tone.cir", tone_gains(tone, 150e3))]


def distortion(tone, dist):
    # Op-amp 54a turns DIST's voltage over and lifts it. Then the resistors at pin 2 of the gain chip.
    lifted = -(5 * (1 - dist / 100) * 100e3 / (47e3 + 4.7e3) - 15 * 100e3 / 180e3)
    pin2, _ = joined((lifted, 33e3), (0, 1e3), (0, 47 + 100e3 + 35.25e3))
    gain = 10 ** (pin2 / 0.0059 / 20)
    return [Circuit("distortion.cir", {"gain": -gain, "most": 0.00467 / (1 + gain)}),
            Circuit("distortion_tone.cir", tone_gains(tone, 120e3))]


def phaser(rate, depth, resonance, pin9=None):
    """The sweep stands still at "pin9", the voltage at pin 9 of IC59. It rests at -73 mV."""
    pin = joined((5 * resonance / 100, 47e3 + 4.7e3), (0, 4.7e3))
    # IR3109: 250 Hz with 240 pF at 0 V, twice as high for every 19 mV down. The 68K and 560 ohm resistors divide.
    corner = 250 * 240e-12 * 2 ** (-(-0.073 if pin9 is None else pin9) / 0.019)  # hertz times farads
    divider = 1 / (68e3 * (2 / 68e3 + 1 / 560))
    # Each half of the NE572 passes 2 x IR / 140 uA, and IR is [level.out] / 10K.
    cell = "[level.out]/0.7"
    return [Circuit("phaser.cir", {"squeeze": cell, "expand": cell, "stage": -2 * math.pi * corner / divider,
                                   "resonance": tone_chip_gains([pin, pin], 82e3, 1.5e3)[0]},
                    {"level": Side("../tools/phaser_level.cir", {}, "[w2]")}),
            Circuit("phaser_output.cir")]


def equalizer(hi, mid, lo, out_level):
    def band(knob):
        return joined((5 * (knob + 50) / 100, 150e3 + 4.7e3), (15, 560e3), (0, 4.7e3))
    level = joined((5 * out_level / 100, 47e3 + 4.7e3), (0, 4.7e3))
    gains = tone_chip_gains([band(hi), band(mid), band(lo), level], 47e3, 1e3, 2, 1e3)
    return [Circuit("equalizer.cir", dict(zip(("hi", "mid", "lo"), gains))), Circuit("equalizer_level.cir", {"level": gains[3]})]


def plain_pin(knob, lines=1):
    """A control line with 47K and 4.7K at its end. Two chips on one line load it twice, so each sees twice the ohms."""
    volts, ohms = joined((5 * knob / 100, 47e3 + 4.7e3), (0, 4.7e3))
    return volts, lines * ohms


CHORUS_TRIM_OHMS = 7.2e3    # trimmer VR10


DELAY_HZ, CHORUS_HZ = 31250, 50000      # how often the two digital chips read the sound


def hold_loss(hz, rate):
    """A converter's output stands still between two readings, which makes a note quieter the higher it is."""
    x = math.pi * hz / rate
    return math.sin(x) / x


def converter(out_filter, stretch_circuit, hz, rate, loop):
    """From DRY to WET: filter, squeeze, the converter, filter, stretch. The sound comes out at once. The converter has no
    steps, but it stops at 0 and 5 V, and "hz" loses what the real one's stairs would lose. The stretch loses it twice.
    What the feedback sends back is not joined: with no time in between, the circuit would feed itself. With "loop", the
    note comes in where the feedback does, so that [feedback.out] is the note after one time round."""
    limited = "min(5,max(0,[squeeze.out]))"
    return {
        "filter": Side("../tools/converter_input.cir", {}, "0" if loop else "[in]"),
        "squeeze": Side("converter_squeeze.cir", {"squeeze": "[inlevel.out]/0.7", "back": "[in]" if loop else 0.0}, "[filter.out]"),
        "inlevel": Side("../tools/converter_level.cir", {}, "[squeeze.out]"),
        "smooth": Side(out_filter, {}, f"2.5+{hold_loss(hz, rate)}*({limited}-2.5)"),
        "stretch": Side(stretch_circuit, {"stretch": "[outlevel.out]/0.7"}, "[smooth.out]"),
        "outlevel": Side("../tools/converter_level.cir", {}, "[smooth.out]")}


def delay(level, feedback=0, hz=1000, loop=False):
    """From the return amp to the delay's output. [level.out] is the echo."""
    back, echo = tone_chip_gains([plain_pin(feedback), plain_pin(level)], 82e3, 1.5e3)
    sides = converter("../tools/delay_output.cir", "delay_stretch.cir", hz, DELAY_HZ, loop)
    sides["level"] = Side("delay_level.cir", {"level": echo}, "[stretch.out]")
    if loop:
        sides["feedback"] = Side("delay_feedback.cir", {"feedback": back}, "[stretch.out]")
    return [Circuit("delay_boost.cir"), Circuit("delay_mix.cir", {"echo": "[level.out]"}, sides)]


def chorus(level, side="left", feedback=0, hz=1000, loop=False):
    """From the delay's output to one side of the chorus, standing still. [level.out] is the sound that was in the chip."""
    back, left = tone_chip_gains([plain_pin(feedback), plain_pin(level, 2)], 82e3, 1.5e3)
    right, _ = tone_chip_gains([plain_pin(level, 2), (0, 1)], 82e3, 1.5e3)
    sides = converter("../tools/chorus_output.cir", "chorus_stretch.cir", hz, CHORUS_HZ, loop)
    sides["level"] = Side("chorus_level.cir", {"level": left if side == "left" else right}, "[stretch.out]")
    if loop:
        sides["feedback"] = Side("chorus_feedback.cir", {"feedback": back, "trim": CHORUS_TRIM_OHMS}, "[stretch.out]")
    return [Circuit("chorus_buffer.cir"), Circuit("chorus_mix.cir", {"wet": "[level.out]"}, sides)]


def outputs(socket, master):
    """From the guitar to a socket, with every effect off."""
    volts = joined((5 * master / 100, 47e3 + 4.7e3), (0, 12e3))[0] - 0.04
    volume = -0.5 * (max(0, volts) + 0.005 * math.log(1 + math.exp(-abs(volts) / 0.005))) / 0.96
    return chain() + [Circuit("return.cir"), Circuit("delay_boost.cir"), Circuit("delay_mix.cir", {"echo": 0.0}),
                      Circuit("chorus_buffer.cir"), Circuit("chorus_mix.cir", {"wet": 0.0}),
                      Circuit("master.cir", {"volume": volume}),
                      Circuit("output.cir" if socket == "NORMAL" else "line_out.cir")]


# From knobs to circuits, in the rack's order.
EFFECTS = {"filter": filter_circuit, "compressor": compressor, "overdrive": overdrive, "distortion": distortion, "phaser": phaser,
           "equalizer": equalizer}


AFTER_SEND = {"delay": delay, "chorus": chorus, "outputs": outputs}


def chain(**on):
    """Every circuit from the guitar to SEND. The effects named are on, with their knobs. The others are bypassed."""
    out = [Circuit("input_amp.cir")]
    for effect, build in EFFECTS.items():
        if effect in on:
            out += build(**on[effect])
        else:
            out.append(Circuit("bypass_overdrive.cir" if effect == "overdrive" else "bypass.cir"))
    return out + [Circuit("send.cir")]


def circuits_of(effect, knobs, hz):
    if effect in EFFECTS:
        return chain(**{effect: knobs})
    return outputs(**knobs) if effect == "outputs" else AFTER_SEND[effect](**knobs, hz=hz)


NODE_COUNT = {"B": 2, "V": 2, "R": 2, "C": 2, "J": 3, "Q": 3, "D": 2, "E": 4}
CHIP_NODE_COUNT = {"opamp": 3, "amp": 2, "ota": 2}


def place(filename, prefix, node_in, node_out, settings):
    """One circuit file as ngspice text, with its private names made unique and its settings filled in."""
    # A setting that is a formula cannot be handed to the "amp" of models.lib, so that is written out here.
    formulas = [name for name, value in settings.items() if isinstance(value, str)]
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
        if words[0][0] == "V" and any("{" + setting + "}" in line for setting in formulas):
            words[0], words[3] = "B" + words[0], "V=" + words[3]  # a supply that follows a formula
        elif words[0][0] == "B":  # a formula, which names nodes too
            words = re.sub(r"V\(([\w,]+)\)", lambda m: "V(" + ",".join(names.get(n, prefix + n) for n in m[1].split(",")) +
                           ")", line).split()
        name = prefix + words[0]
        if "amp" in words and any("{" + setting + "}" in line for setting in formulas):
            gain, most = words[4].removeprefix("gain="), words[5].removeprefix("most=")
            text = (f"V{name} {nodes[0]} {name}_s 0\nR{name} {name}_s 0 50\n"
                    f"B{name} 0 {nodes[1]} I=({gain})*max(-({most}),min({most},i(V{name})))")
        else:
            text = " ".join([words[0][0] + name] + nodes + words[1 + count:])
        for setting, value in settings.items():
            text = text.replace("{" + setting + "}", value if isinstance(value, str) else repr(value))
        lines.append(text)
    return "\n".join(lines) + "\n"


def node(i, name):
    """The name in ngspice's text of a node of the circuit in place i of the chain."""
    side, _, own = name.rpartition(".")
    if side:
        return f"c{i}{side}_{own}"
    return {"in": f"n{i}", "out": f"o{i}"}.get(own, f"c{i}_{own}")


def place_all(circuits, source):
    """Circuits in a row, each fed by a perfect follower."""
    deck = f"* rack\n.include {CIRCUITS / 'models.lib'}\n"
    deck += f"Bguitar n0 0 {source}\n" if source.startswith("V=") else f"Vguitar n0 0 {source}\n"
    for i, circuit in enumerate(circuits):
        def fill(value):
            return re.sub(r"\[([\w.]+)\]", lambda m: f"V({node(i, m[1])})", value) if isinstance(value, str) else value
        settings = {name: fill(value) for name, value in circuit.settings.items()}
        deck += place(circuit.file, f"c{i}_", node(i, "in"), node(i, "out"), settings)
        for name, side in circuit.sides.items():
            deck += f"Bside{i}{name} {node(i, name + '.in')} 0 V={fill(side.volts)}\n"
            deck += place(side.file, f"c{i}{name}_", node(i, name + ".in"), node(i, name + ".out"),
                          {name: fill(value) for name, value in side.settings.items()})
        deck += f"Ebuf{i} n{i + 1} 0 o{i} 0 1\n"
    if "{" in deck:
        sys.exit("a circuit setting was left empty")
    return deck


class NgspiceFailed(Exception):
    pass


def ngspice(deck, commands, saved):
    """Runs a deck and returns the columns of numbers it wrote for the voltages in "saved"."""
    vectors = " ".join(saved)
    deck += (f".options reltol=1e-6 vntol=1e-8 abstol=1e-13 trtol=1000\n.save {vectors}\n.control\n"
             f"{commands}\nset numdgt=12\nset wr_singlescale\nwrdata out {vectors}\nquit\n.endc\n.end\n")
    with tempfile.TemporaryDirectory() as folder:
        Path(folder, "deck.cir").write_text(deck)
        result = subprocess.run(["ngspice", "-b", "deck.cir"], cwd=folder, capture_output=True, text=True)
        try:
            rows = [line.split() for line in Path(folder, "out").read_text().splitlines()]
        except FileNotFoundError:
            raise NgspiceFailed("ngspice failed:\n" + (result.stdout + result.stderr)[-2000:]) from None
    return [[float(x) for x in column] for column in zip(*rows)] or [[]] * (1 + len(saved))


def run(circuits, source, step, stop, start, at=("out",)):
    """The times ngspice solved, and the voltages at each of these nodes of the last circuit."""
    times, *volts = ngspice(place_all(circuits, source), f"tran {step:g} {stop:g} {start:g} {step:g}",
                            [f"v({node(len(circuits) - 1, name)})" for name in at])
    if not times or times[-1] < stop * 0.999:
        raise NgspiceFailed(f"ngspice stopped early for {circuits}, {source}")
    return times, *volts


def response(circuit, top, bottom):
    """How loud node "top" is against node "bottom", for quiet notes from 20 Hz to 20 kHz. Pairs of (hertz, dB)."""
    hz, *parts = ngspice(place_all([circuit], "0 AC 1"), "ac dec 100 20 20000",
                         [f"v({node(0, top)})", f"v({node(0, bottom)})"])
    top, bottom = ([math.hypot(*z) for z in zip(*parts[i:i + 2])] for i in (0, 2))
    return [(f, 20 * math.log10(a / b)) for f, a, b in zip(hz, top, bottom)]


# --- Measuring

def average(times, values):
    total = sum((t1 - t0) * (a + b) / 2 for t0, t1, a, b in zip(times, times[1:], values, values[1:]))
    return total / (times[-1] - times[0])


def sine(circuits, hz, peak, settle=0.2, at=("out",)):
    # Coarser steps than this put noise on the quiet harmonics, 50 to 60 dB below the note.
    # The top note has no harmonics below 20 kHz to protect.
    step = 1 / hz / 100 if 2 * hz > 20000 else max(LEAST_STEP, min(MOST_STEP, 1 / hz / 667))
    waits = ["", " 1u", " 3.7u", " 13u", " 41u"]
    for wait in waits:  # now and then ngspice trips over the very first step, but not a few microseconds later
        try:
            return run(circuits, f"SIN(0 {peak:g} {hz:g}{wait})", step, settle + CYCLES / hz, settle, at)
        except NgspiceFailed:
            if wait == waits[-1]:
                raise


def square(circuits, hz, peak, settle=0.2):
    """Two cycles of a square wave."""
    period = 1 / hz
    return run(circuits, f"PULSE({-peak:g} {peak:g} 0 1u 1u {period / 2 - 1e-6:g} {period:g})", period / 1000,
               settle + 2 * period, settle)


def level_dbm(circuits, hz=1000, peak=TEST_PEAK):
    return 20 * math.log10(rms(*sine(circuits, hz, peak)) / DBM_VOLTS)


def rms(times, volts):
    middle = average(times, volts)
    return math.sqrt(average(times, [(v - middle) ** 2 for v in volts]))


def harmonics(circuits, hz, peak, settle=0.2, at="out", most_hz=20000):
    """The first five, in dB from 1 V peak. "nan" above 20 kHz, or whatever is the most."""
    times, volts = sine(circuits, hz, peak, settle, (at,))
    out = []
    for n in range(1, 6):
        if n * hz > most_hz:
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


def filter_rectifier():
    """filter_smoothing.cir is driven by 5 times the size of the envelope. This is the circuit that does it."""
    times, volts = run([Circuit("../tools/filter_rectifier.cir")], "SIN(0 0.05 200)", 1e-6, 0.015, 0.005)
    found = average(times, volts)
    want = average(times, [5 * abs(0.05 * math.sin(2 * math.pi * 200 * t)) for t in times])
    return "Filter's rectifier", f"{found:.4f} V, want {want:.4f} +/- 2%", abs(found / want - 1) <= 0.02


def filter_peak(cutoff, q, direction, want_hz, want_db):
    """The peak worked out by hand is 1 / ((10K/22K) (82K || 22K) (1/82K + gain/33K)), from the parts around q1."""
    def check():
        _, circuit = filter_circuit(sens=0, cutoff=cutoff, q=q, direction=direction)
        hz, db = max(response(circuit, "lp", "in"), key=lambda point: point[1])
        return (f"Filter, {direction}, CUTOFF {cutoff}, Q {q}", f"{db:+.1f} dB at {hz:.0f} Hz, "
                f"want {want_db:+.1f} +/- 0.5 at {want_hz} +/- 5%",
                abs(db - want_db) <= 0.5 and abs(hz / want_hz - 1) <= 0.05)
    return check


def dbm(peak):
    return 20 * math.log10(max(peak, 1e-9) / math.sqrt(2) / DBM_VOLTS)


def compressor_range():
    """The owner's manual: 35 dB of compression."""
    circuits, found = compressor(attack=50, sustain=100), []
    for level in (-35, -20, 0):
        peak = DBM_VOLTS * math.sqrt(2) * 10 ** (level / 20)
        _, volts = sine(circuits, 1000, peak, 0.3)
        found.append(dbm((max(volts) - min(volts)) / 2))
    return ("Compressor at SUSTAIN 100", "-35, -20 and 0 dBm in give " + ", ".join(f"{x:+.1f}" for x in found) +
            " dBm out, want them within 1.5 dB", max(found) - min(found) <= 1.5)


def compressor_gain(sustain, want):
    def check():
        circuit, = compressor(attack=50, sustain=sustain)
        found = min(response(circuit, "out", "in"), key=lambda point: abs(point[0] - 1000))[1]
        return f"Compressor at SUSTAIN {sustain}, quiet", f"{found:+.1f} dB, want {want:+.1f} +/- 1", abs(found - want) <= 1
    return check


def compressor_recovery(attack, want_ms):
    """A quiet note, then a loud one, then quiet. How long until 63% of the lost gain is back?"""
    def check():
        circuits = compressor(attack=attack, sustain=50)
        deck = place_all(circuits, "V=sin(6283.185*time)*(time<0.3?0.154:0.0077)")
        times, pin2 = ngspice(deck, "tran 2e-5 1.3 0 2e-5", [f"v({node(0, 'level.out')})"])
        low = next(v for t, v in zip(times, pin2) if t >= 0.299)
        goal = low + 0.63 * (pin2[-1] - low)
        found = 1000 * (next(t for t, v in zip(times, pin2) if t > 0.301 and v > goal) - 0.3)
        return (f"Compressor at ATTACK {attack}, gain comes back", f"in {found:.0f} ms, want {want_ms} +/- 15%",
                abs(found / want_ms - 1) <= 0.15)
    return check


def distortion_gain(dist, want):
    """By hand: 47K / 2.25K, the chip's own gain, and 3.6 dB less for the capacitors before and after it."""
    def check():
        found = max(db for _, db in response(distortion(tone=50, dist=dist)[0], "o", "in"))
        return f"Distortion at DIST {dist}, quiet", f"{found:+.1f} dB, want {want:+.1f} +/- 1", abs(found - want) <= 1
    return check


def distortion_clipping():
    clipper = distortion(tone=50, dist=100)[:1]
    times, amp, zener = ngspice(place_all(clipper, "SIN(0 0.5 200)"), "tran 2e-6 0.2 0.18 2e-6",
                                [f"v({node(0, 'o')})", f"v({node(0, 'z')})"])
    good = all(13.4 <= x <= 13.6 for x in (max(amp), -min(amp))) and all(2.3 <= x <= 2.7 for x in (max(zener), -min(zener)))
    return ("Distortion, hard note", f"amplifier {min(amp):+.2f} to {max(amp):+.2f} V, zeners {min(zener):+.2f} to "
            f"{max(zener):+.2f} V, want 13.5 +/- 0.1 and 2.3 to 2.7 either way", good)


def distortion_offset():
    """Service notes page 9: trimmer VR6 is set for -25 mV with no sound."""
    found = [1000 * ngspice(place_all(distortion(tone=50, dist=dist), "0"), "op", [f"v({node(0, 'o')})"])[1][-1]
             for dist in (0, 100)]
    return ("Distortion, offset", f"{found[0]:.1f} and {found[1]:.1f} mV at DIST 0 and 100, want -25 +/- 1",
            all(abs(x + 25) <= 1 for x in found))


ROLAND_PHASER_PEAKS = [(0.068, 38), (0.148, -8), (0.246, 22), (0.394, -26), (0.583, 20), (0.856, -34), (1.25, 51)]  # ms, mV


def turns(times, volts, least_gap):
    """Where a wave turns around: (time, volts) of each highest and lowest point within "least_gap" either side."""
    found = []
    for i, (t, v) in enumerate(zip(times, volts)):
        near = [y for x, y in zip(times[max(0, i - 200):i + 200], volts[max(0, i - 200):i + 200]) if abs(x - t) <= least_gap]
        if 0 < i < len(times) - 1 and v in (max(near), min(near)) and max(near) > min(near):
            found.append((t, v))
    return found


def phaser_waveform():
    """Service notes page 9: a 400 Hz square wave of 200 mV, with every control at 0. Trimmer VR7 is right when the
    spike at the edge is as high as the end of the half-wave. How high that spike looks depends on the speed of the
    oscilloscope, so this compares the six humps and the end with Roland's drawing instead."""
    times, volts = square(phaser(rate=0, depth=0, resonance=0), 400, 0.1, 0.4)
    start, middle = times[0], average(times, volts)
    wave = [(t - start, v - middle) for t, v in zip(times, volts) if t - start < 1 / 800]
    found = [(1000 * t, 1000 * v) for t, v in turns(*zip(*wave), 0.03e-3) if t > 0.03e-3][:6]
    found.append((1.25, 1000 * max(v for t, v in wave if t > 1.2e-3)))
    good = len(found) == 7 and all(abs(t - want_t) <= 0.05 and abs(v - want_v) <= 10
                                   for (t, v), (want_t, want_v) in zip(found, ROLAND_PHASER_PEAKS))
    return ("Phaser, square wave", ", ".join(f"{t:.3f} ms {v:+.0f}" for t, v in found) + " mV, want " +
            ", ".join(f"{t:.3f} {v:+d}" for t, v in ROLAND_PHASER_PEAKS) + " +/- 0.05 ms and 10 mV", good)


def phaser_sweep(rate, depth, seconds, step):
    gains = tone_chip_gains([joined((5 * x / 100, 47e3 + 4.7e3), (0, 4.7e3)) for x in (rate, depth)], 82e3, 1.5e3)
    sweep = Circuit("../tools/phaser_sweep.cir", {"rate": gains[0], "depth": gains[1]})
    return ngspice(place_all([sweep], "1"), f"tran {step:g} {seconds:g} 0 {step:g} uic",
                   [f"v({node(0, 'triangle')})", f"v({node(0, 'out')})"])


def phaser_triangle(rate, want):
    def check():
        times, volts, _ = phaser_sweep(rate, 0, 3 / want, 1e-4 / want)
        late = [(t, v) for t, v in zip(times, volts) if t > 0.5 / want]
        top, bottom = max(v for _, v in late), min(v for _, v in late)
        ups = [t0 for (t0, v0), (_, v1) in zip(late, late[1:]) if v0 < 0 <= v1]
        hz = (len(ups) - 1) / (ups[-1] - ups[0])
        return (f"Phaser sweep at RATE {rate}", f"{hz:.4g} Hz, {bottom:+.2f} to {top:+.2f} V, want {want:g} +/- 10% and "
                "11.2 either way", abs(hz / want - 1) <= 0.1 and abs(top - 11.2) < 0.2 and abs(bottom + 11.2) < 0.2)
    return check


def phaser_depth():
    _, _, pin9 = phaser_sweep(0, 100, 40, 2e-3)
    top, bottom = 1000 * max(pin9), 1000 * min(pin9)
    return ("Phaser sweep at DEPTH 100", f"{bottom:+.1f} to {top:+.1f} mV, want 73 either way +/- 5%",
            all(abs(x / 73 - 1) <= 0.05 for x in (top, -bottom)))


def equalizer_response(hi=0, mid=0, lo=0, out_level=70):
    """Level from the equalizer's input to its output at each frequency, in dB."""
    bands, level = equalizer(hi, mid, lo, out_level)
    return [(f, a + b) for (f, a), (_, b) in zip(response(bands, "out", "in"), response(level, "out", "in"))]


def equalizer_band(name, hz):
    """The owner's manual: 15 dB either way."""
    def check():
        flat, up, down = (equalizer_response(**{name: knob}) for knob in (0, 50, -50))
        at = min(range(len(flat)), key=lambda i: abs(math.log(flat[i][0] / hz)))
        gains = [side[at][1] - flat[at][1] for side in (up, down)]
        return (f"Equalizer {name.upper()} at {hz} Hz", f"{gains[0]:+.1f} and {gains[1]:+.1f} dB, want +15 and -15 +/- 2",
                abs(gains[0] - 15) <= 2 and abs(gains[1] + 15) <= 2)
    return check


def equalizer_flat(out_level, want):
    def check():
        levels = [level for _, level in equalizer_response(out_level=out_level)]
        middle = (max(levels) + min(levels)) / 2
        return (f"Equalizer flat at OUT LEVEL {out_level}", f"{middle:+.1f} dB, even within {max(levels) - middle:.2f} dB from "
                f"20 Hz to 20 kHz, want {want:+.1f} and within 0.5", abs(middle - want) <= 0.5 and max(levels) - middle <= 0.5)
    return check


def loudness(circuits, top, bottom, hz, peak=0.3, settle=0.2):
    """How loud a note is at one node of the last circuit against another, in dB."""
    times, a, b = sine(circuits, hz, peak, settle, (top, bottom))
    return 20 * math.log10(rms(times, a) / rms(times, b))


def wet_response(effect, highest):
    """Roland: +0 and -3 dB from 40 Hz to 12 kHz for the delay, and to 15 kHz for the chorus."""
    def check():
        middle, *found = (loudness(AFTER_SEND[effect](level=100, hz=hz), "level.out", "in", hz)
                          for hz in (1000, 40, 100, 6000, highest))
        found = [level - middle for level in found]
        return (f"{effect.capitalize()}, wet sound at 40, 100, 6000 and {highest} Hz", ", ".join(f"{x:+.1f}" for x in found) +
                " dB from 1 kHz, want between +1 and -3", all(-3 <= x <= 1 for x in found))
    return check


def wet_level(name, want, circuits):
    def check():
        found = loudness(circuits, "level.out", "in", 1000)
        return f"{name}, against the direct sound", f"{found:+.2f} dB, want {want:+.1f} +/- 0.3", abs(found - want) <= 0.3
    return check


def converter_clips(name, circuits):
    """Service notes page 9: +6 dBm at RETURN clips evenly at both ends of the converter."""
    def check():
        _, volts = sine(circuits, 1000, 12.15, at=("squeeze.out",))
        top, bottom = max(volts), min(volts)
        return (f"{name}'s converter, +6 dBm at RETURN", f"{bottom:.2f} to {top:.2f} V, want the middle at 2.50 +/- 0.05 and "
                "both ends beyond 0 to 5", abs((top + bottom) / 2 - 2.5) <= 0.05 and top > 5 and bottom < 0)
    return check


def delay_repeat(feedback, want):
    def check():
        found = loudness(delay(100, feedback, loop=True)[1:], "feedback.out", "in", 1000)
        return f"Delay at F.BACK {feedback}, each repeat", f"{found:+.1f} dB, want {want:+.1f} +/- 0.5", abs(found - want) <= 0.5
    return check


def chorus_howl():
    """Service notes page 9: at F.BACK 100, trimmer VR10 sits just before the point where it howls."""
    notes = (300, 700, 1000, 2000, 4000)
    found = {hz: loudness(chorus(100, "left", 100, hz, loop=True)[1:], "feedback.out", "in", hz) for hz in notes}
    loudest = max(found, key=found.get)
    return ("Chorus at F.BACK 100, once round", f"{found[loudest]:+.2f} dB at most, at {loudest} Hz, want -0.2 +/- 0.1",
            abs(found[loudest] + 0.2) <= 0.1)


LINE_OUT_DB = {40: 3.9, 300: -2.0, 1000: 1.0, 3000: 8.1, 10000: 5.4}  # by hand, from its parts


def line_out_response():
    line, plain = (dict(response(Circuit(file), "out", "in")) for file in ("line_out.cir", "output.cir"))
    found = {want: next(line[hz] - plain[hz] for hz in line if hz >= want * 0.999) for want in LINE_OUT_DB}
    return ("LINE OUT against OUTPUT", ", ".join(f"{hz} Hz {db:+.1f}" for hz, db in found.items()) + " dB, want " +
            ", ".join(f"{x:+.1f}" for x in LINE_OUT_DB.values()) + " +/- 0.3",
            all(abs(db - LINE_OUT_DB[hz]) <= 0.3 for hz, db in found.items()))


CHECKS = {
    "filter": [
        filter_rectifier,
        filter_peak(0, 100, "UP", 268, 20.3),
        filter_peak(100, 100, "UP", 1671, 20.3),
        filter_peak(100, 100, "DOWN", 2196, 20.3),
        filter_peak(100, 50, "UP", 1671, 16.5),
        filter_peak(100, 0, "UP", 1650, 9.6),
    ],
    "compressor": [
        compressor_range,
        compressor_gain(0, 4.2), compressor_gain(50, 25.4), compressor_gain(100, 46.7),
        compressor_recovery(0, 163), compressor_recovery(50, 33), compressor_recovery(100, 7),
    ],
    "overdrive": [
        level_check("Turbo ON level", -20, 0.3, chain(overdrive=dict(turbo="ON", tone=50, drive=100))),
        level_check("Turbo OFF level", -25, 0.3, chain(overdrive=dict(turbo="OFF", tone=50, drive=100))),
        overdrive_square,
    ],
    "phaser": [phaser_waveform, phaser_triangle(0, 0.064), phaser_triangle(100, 6.4), phaser_depth],
    "distortion": [distortion_gain(0, 16.1), distortion_gain(50, 40.1), distortion_gain(100, 64.0), distortion_clipping,
                   distortion_offset],
    "equalizer": [equalizer_band("hi", 10000), equalizer_band("mid", 1000), equalizer_band("lo", 50),
                  equalizer_flat(100, -4.5), equalizer_flat(70, -7.9)],
    "delay": [wet_response("delay", 12000), wet_level("Delay at E.LEVEL 100", 1.6, delay(100)),
              converter_clips("Delay", delay(100)), delay_repeat(50, -17.9), delay_repeat(60, -10.0), delay_repeat(100, -3.8)],
    "chorus": [wet_response("chorus", 15000), wet_level("Chorus at E.LEVEL 70, left", -0.9, chorus(70, "left")),
               wet_level("Chorus at E.LEVEL 70, right", -0.9, chorus(70, "right")), converter_clips("Chorus", chorus(100)),
               chorus_howl],
    "outputs": [level_check("All off, MASTER VOLUME 70, -20 dBm", -20, 0.5, outputs("NORMAL", 70), peak=100 * TEST_PEAK),
                line_out_response],
}

# --- Each effect's table: its settings by name, and the notes to play at each


class Rows(NamedTuple):
    name: str
    knobs: dict
    notes: list                 # (frequency, peak volts)
    settle: float = 0.2         # seconds before measuring
    twice: bool = False         # play the loudest note again, and leave out every overtone that is not the same
    at: str = "out"             # the node of the last circuit


ALL_NOTES = [(hz, peak) for hz in FREQUENCIES for peak in INPUTS]
WET_NOTES = [(hz, peak) for hz in (40, 100, 300, 1000, 3000, 6000, 12000) for peak in (0.05, 0.5, 3)]
PHASER_NOTES = [round(40 * 300 ** (i / 29) / 2) * 2 for i in range(30)]
STEADY_NOTE = [(200, peak) for peak in INPUTS]
REFERENCES = {
    "filter":
        [Rows(f"CUTOFF {k}, Q {k}", dict(sens=0, cutoff=k, q=k, direction="UP"), ALL_NOTES, twice=True)
         for k in (0, 50, 100)] +
        [Rows(f"SENS 50, {way}", dict(sens=50, cutoff=50, q=50, direction=way), STEADY_NOTE, 0.6)
         for way in ("UP", "DOWN")],
    "compressor":
        [Rows(f"ATTACK {k}, SUSTAIN {k}", dict(attack=k, sustain=k),
              [(hz, TEST_PEAK * 10 ** ((dbm + 60) / 20)) for hz in (82, 1000, 6000) for dbm in (-50, -30, -10)], 0.6)
         for k in (0, 50, 100)],
    "overdrive":
        [Rows(f"Turbo {turbo}, knobs at {k}", dict(turbo=turbo, tone=k, drive=k), ALL_NOTES)
         for turbo in ("ON", "OFF") for k in (0, 50, 100)],
    "phaser":
        [Rows(f"RESONANCE {k}", dict(rate=0, depth=0, resonance=k), [(hz, 0.03) for hz in PHASER_NOTES]) for k in (0, 50, 100)] +
        [Rows("hard notes", dict(rate=0, depth=0, resonance=50), [(200, 0.3), (1000, 0.3)])],
    "equalizer":
        [Rows(f"bands {k}, OUT LEVEL {k + 50}", dict(hi=k, mid=k, lo=k, out_level=k + 50), ALL_NOTES) for k in (-50, 0, 50)] +
        [Rows(f"{name.upper()} {k}", {"hi": 0, "mid": 0, "lo": 0, name: k, "out_level": 70}, [(hz, 0.03) for hz in FREQUENCIES])
         for name in ("hi", "mid", "lo") for k in (-50, 50)],
    "distortion": [Rows(f"TONE {k}, DIST {k}", dict(tone=k, dist=k), ALL_NOTES) for k in (0, 50, 100)],
    # These two start at the return amp's output, with "input_vpeak" there, and read the wet sound alone.
    "delay": [Rows(f"E.LEVEL {k}", dict(level=k), WET_NOTES, at="level.out") for k in (50, 75, 100)],
    "chorus": [Rows(f"left, E.LEVEL {k}", dict(level=k, side="left"), WET_NOTES, at="level.out") for k in (50, 70, 100)] +
              [Rows("right, E.LEVEL 70", dict(level=70, side="right"), [(100, 0.5), (1000, 0.5), (6000, 0.5)], at="level.out")],
    "outputs": [Rows(f"{socket}, MASTER VOLUME {k}", dict(socket=socket, master=k),
                     [(hz, peak) for hz in FREQUENCIES for peak in (TEST_PEAK, 0.3)])
                for socket, k in (("NORMAL", 30), ("NORMAL", 70), ("NORMAL", 100), ("LINE OUT", 70))],
}


def write(effects, pool):
    jobs = [(effect, rows, hz, peak) for effect in effects for rows in REFERENCES[effect] for hz, peak in rows.notes]

    def measure(job):
        effect, rows, hz, peak = job
        circuits = circuits_of(effect, rows.knobs, hz)
        rate = {"delay": DELAY_HZ, "chorus": CHORUS_HZ}.get(effect)
        found = harmonics(circuits, hz, peak, rows.settle, rows.at, min(20000, rate / 2) if rate else 20000)
        if rate:  # the circuits lost as much at every overtone as at the note
            found = [x if x == "nan" else f"{float(x) + 20 * math.log10(hold_loss(n * hz, rate) / hold_loss(hz, rate)):.3f}"
                     for n, x in enumerate(found, 1)]
        if not rows.twice or peak < INPUTS[-1]:
            return found
        # When every op-amp in the filter clips, the wave leans to one side and never quite settles. Which side, and how
        # far, hangs on the smallest thing: 0.1% louder or 0.3 s longer moves its overtones by up to 11 dB. No two
        # simulators, or units, agree on that.
        again = harmonics(circuits, hz, 1.001 * peak, rows.settle + 0.3)
        return [a if abs(float(a) - float(b)) < 1 else "nan" for a, b in zip(found, again)]

    # Slowest first, so no long run is left alone at the end.
    order = sorted(range(len(jobs)), key=lambda i: -(jobs[i][1].settle + CYCLES / jobs[i][2]) * jobs[i][2] * jobs[i][3])
    found = dict(zip(order, pool.map(lambda i: measure(jobs[i]), order)))
    TABLES.mkdir(parents=True, exist_ok=True)
    for effect in effects:
        path = TABLES / f"{effect}.csv"
        with open(path, "w", newline="") as file:
            out = csv.writer(file, lineterminator="\n")
            out.writerow(["set", *REFERENCES[effect][0].knobs, "settle", "freq_hz", "input_vpeak",
                          "h1", "h2", "h3", "h4", "h5"])
            for i, (name, rows, hz, peak) in enumerate(jobs):
                if name == effect:
                    out.writerow([rows.name, *rows.knobs.values(), rows.settle, hz, f"{peak:g}", *found[i]])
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
    known = [*EFFECTS, *AFTER_SEND]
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
    try:
        main()
    except NgspiceFailed as failure:
        sys.exit(str(failure))
