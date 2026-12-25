# Stage 2: The Other Five Analog Effects, Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The app and plugin play all six analog effects, in the rack's own order: Dynamic Filter, Compressor, Overdrive, Distortion, Phaser, Equalizer.

**Architecture:** As in stage 1, each circuit is one text file that both the app and ngspice solve. The solver learns the new parts (op-amps that clip, NPN transistors, gain-control chips, the phaser's chip). `unit/Rack` replaces `unit/OverdriveUnit` and runs one small class per effect. Each effect fades between its own circuit and the rack's bypass wiring.

**Tech Stack:** C++20, CMake 3.22+, JUCE 9.0.7, Catch2 3.16.1, ngspice 42 and Python 3 (checks only), pluginval 1.0.4, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-24-gp8-digital-unit-design.md`. **Every part value, chip formula, model line and control voltage:** `docs/STAGE-2-CIRCUITS.md`. Tasks below say "the parts list" for that file and do not repeat it.

## Global Constraints

- All of stage 1's Global Constraints still hold (`2026-12-24-stage-1-overdrive.md`): formats, starts muted, safe ceiling, no Roland names in view, no allocation or locks on the audio thread, no `-ffast-math`, estimates only in `unit/UnitSettings.h`.
- Full circuit model for every effect. Do not swap in a simplified effect without asking the owner.
- Match ngspice within 1 dB from 40 Hz to 12 kHz, and within 2 dB on the first five harmonics, at low, middle and high settings.
- Roland's checks: equalizer ±15 dB at ±50; compressor 35 dB of compression; distortion offset −25 mV ± 10 mV at IC54 pin 8 with no input, TONE 50, DIST 0 and 100; phaser, 400 Hz 200 mVpp square, all controls 0, peaks of equal height; overdrive −20 and −25 dBm ± 2 dB **after the equalizer**.
- Load goal: all eight effects under 25% of one core at 48 kHz, 128 samples. Added delay under 3 ms.
- Every part goes into `circuits/READING.md` with both readings when its circuit file is written.
- Order of effects is fixed.

## Review Focus

Things a player will hit that the spec implies but does not spell out, most likely first. Each has a test in the task named.

1. Turning any effect on or off, or any knob, while a note rings: no click, and no thump from the compressor or filter waking up. (Task 5, and again in each effect's task)
2. Several effects on at once, played hard: every sample is solved, nothing runs away. (Task 10)
3. A song made with the stage 1 plugin: opens with the same sound and the new effects off. (Task 11)
4. RESONANCE at 100 with a loud chord: rings, but never howls by itself or gets stuck. (Task 9)
5. Letting a note die with SUSTAIN at 100: the compressor's gain climbs smoothly, and silence stays silent. (Task 7)

## What planning already settled

Checked against the service notes, the datasheets, ngspice and a throwaway version of the solver. Do not reopen without new evidence.

- **The overdrive's TONE in stage 1 is too dark.** Stage 1 missed two resistors inside the tone chip and the current its pins draw. At TONE 50 the treble half should pass about 0.25 of its signal, not 0.117. Task 1 fixes it before anything is built on top.
- **SUSTAIN runs 5 V to 0 V**, the reverse of the design's first table. The design is corrected.
- **All five circuits work in ngspice** and agree with Roland's figures. Results are at the end of the parts list.
- **All five also run in the throwaway solver, with no unsolved samples** on hard strumming.
- **Internal rate.** Overdrive, Distortion and Phaser run at 4x (192 kHz). Filter, Compressor and Equalizer run at 2x: against 16x the last two differ by 0.00 dB up to 12 kHz, and the filter by 0.4 dB at 8 kHz and 0.9 dB at 12 kHz. The phaser does not qualify: at 2x it is 1.9 dB off at 8 kHz.
- **Op-amps that clip.** The output of every op-amp becomes a node to solve for, with the op-amp's own equation in place of the current sum: `Vout / gain + V(−) − V(+) = 0`. When the output passes 13.5 V, that equation is swapped for `Vout = ±13.5`, and swapped back as soon as its left side shows the op-amp wants to come back. A second, unrelated method gave the same peaks to 0.01 V. It also cuts big circuits into sections, which makes them faster.
- **What makes the solver faster, measured on this machine:** its own exponential function (15%); stopping at a last step of 1 mV instead of 0.1 mV (20 to 25%, error at least 131 dB down); cutting at op-amps (up to 40%); adding rows four at a time (about 10%). Reusing the last sample's matrix does **not** help. Do not try it again.
- **Expected load with all six on, hard strumming: about 40% of one core on this machine.** That is over the design's 25%, which was meant for all eight. Typical patches use three or four effects, and effects that are off sleep, so most sounds should land between 12% and 25%. Task 12 measures it. If it is still over, the owner decides what to do; no effect gets simplified.

## File Structure

| Path | Responsibility |
|---|---|
| `engine/Devices.h` | Adds: own exponential, NPN, `CurrentAmp`, `PhaserCell` |
| `engine/Netlist.*`, `engine/Solver.*` | New part kinds, op-amps that clip, changing supplies, speed |
| `circuits/filter.cir`, `filter_envelope.cir`, `filter_smoothing.cir`, `filter_sweep.cir` | Dynamic Filter |
| `circuits/compressor.cir`, `compressor_level.cir` | Compressor |
| `circuits/distortion.cir`, `distortion_tone.cir` | Distortion |
| `circuits/phaser.cir` | Phaser |
| `circuits/equalizer.cir` | Equalizer |
| `circuits/bypass.cir` | One effect's wiring when it is off. `.param last=470k` |
| `unit/ToneChip.h/.cpp` | M5241L control pins to gains |
| `unit/Controls.h/.cpp` | Every knob to its voltage, every voltage to circuit values |
| `unit/Effect.h/.cpp` | `Fader`, `Circuit`, `Switched`: shared by all effects |
| `unit/Filter.*`, `Compressor.*`, `Overdrive.*`, `Distortion.*`, `Phaser.*`, `Equalizer.*` | One effect each |
| `unit/Rack.h/.cpp` | The chain, rates and buffers. Replaces `OverdriveUnit` |
| `tools/make_reference.py` | One table per effect in `tests/reference/` |
| `plugin/*` | New parameters, panel with all six effects |

---

### Task 1: Correct the overdrive's tone chip

**Files:**
- Create: `unit/ToneChip.h`, `unit/ToneChip.cpp`
- Modify: `unit/Controls.*`, `unit/UnitSettings.h`, `circuits/overdrive_tone.cir`, `circuits/READING.md`, `tools/make_reference.py`, `tests/reference/overdrive.csv`, `CMakeLists.txt`
- Test: `tests/ControlsTests.cpp`

**Interfaces:**
- Produces:
```cpp
namespace unit {
struct ControlPin { double volts, ohms; };  // what drives the pin, with nothing drawn from it
struct Pin3 { double topOhms, bottomOhms; int chips = 1; double rcOhms = 1.5e3; };
// The gain of each half, 0 to 1, for the control pins that share one pin 3.
template <size_t N> std::array<double, N> toneChipGains(const std::array<ControlPin, N>& pins, const Pin3& pin3);
ControlPin joined(std::initializer_list<ControlPin> sources);  // several resistors to one pin
struct OverdriveTone { double treble, sum; };
OverdriveTone overdriveTone(double toneVolts);  // replaces trebleControlVolts
}
```
- `UnitSettings.h` gains `kToneChipBeta = 100` (Estimate). `overdrive_tone.cir` params become `treble` and `sum`, both gains.

- [ ] **Step 1: Write the failing tests** in `tests/ControlsTests.cpp`, replacing the `treble_vc` test:

```cpp
TEST_CASE("the tone chip's pins draw current and pin 3 has two resistors inside") {
    CHECK(overdriveTone(2.5).treble == Approx(0.250).margin(0.01));
    CHECK(overdriveTone(2.5).sum == Approx(0.946).margin(0.01));
    CHECK(overdriveTone(5.0).treble == Approx(0.782).margin(0.01));
    CHECK(overdriveTone(0.0).treble == Approx(0.023).margin(0.003));
}
TEST_CASE("pins that share pin 3 affect each other") {
    const Pin3 shared{47e3, 1e3, 2, 1e3};
    const auto low = toneChipGains<2>({{{0.2, 4.4e3}, {0.0, 4.4e3}}}, shared);
    const auto high = toneChipGains<2>({{{0.2, 4.4e3}, {0.45, 4.4e3}}}, shared);
    CHECK(low[0] == Approx(0.0622).margin(0.001));
    CHECK(high[0] == Approx(0.0544).margin(0.001));  // pin 3 carries less current, so it sits higher
}
```

- [ ] **Step 2: Run** `cmake --build build --target unit_tests && build/unit_tests "*tone chip*,*share pin 3*"`. Expected: does not compile, `overdriveTone` missing.

- [ ] **Step 3: Implement `toneChipGains`.** Pin 3 is `15 / top` over `1/top + 1/bottom + 2·chips/30K`. Each pin's current is `2I/β`, with `2I = 340 µA · 3327 / (rc + 1527)`. Repeat `new = 1 / (1 + exp(−(v − r·ib·g − pin3) / 25.85 mV))`, with pin 3 lowered by `ib·Σ(1−g)·R(pin3)`, mixing `0.7·old + 0.3·new`, until no gain moves by 1e-9 or 300 rounds. It runs at knob rate only.

- [ ] **Step 4: Repeat the same formula in `make_reference.py`** (on purpose, as in stage 1). Refit the two DRIVE trimmers with `--check` until Turbo ON reads −20.00 ± 0.05 dBm and OFF −25.00 ± 0.05 dBm. Put them in `UnitSettings.h` and the script. Starting guesses: 21.4 µA and 7.9 µA.

- [ ] **Step 5:** `python3 tools/make_reference.py --check` Expected: three `ok` lines. Then `--write`, then `ctest --test-dir build -j4`. Expected: all pass.

- [ ] **Step 6: Commit** `fix: the overdrive's TONE was darker than the rack's`

### Task 2: Op-amps that clip, and faster solving

**Files:**
- Modify: `engine/Netlist.*`, `engine/Solver.*`, `engine/Devices.h`, `circuits/input_amp.cir`, `circuits/models.lib`, `tools/bench.cpp`
- Test: `tests/DeviceSolverTests.cpp`, `tests/NetlistTests.cpp`

**Interfaces:**
- Produces: the part line `Xname plus minus out opamp`, understood by both programs. In the engine: gain 100,000, output held to ±13.5 V. In `models.lib`: `.subckt opamp`, the same limits with a smooth corner. `E` stays for ideal buffers.
- `Solver` cuts each circuit at every `opamp` output. API unchanged.

- [ ] **Step 1: Write the failing tests**

```cpp
TEST_CASE("an op-amp stops at its supply and comes back") {
    // Gain of 10: 10K in, 100K back.
    auto s = solver("R1 in n 10k\nR2 n out 100k\nX1 0 n out opamp\n", 192000);
    CHECK(settled(s, 1.0) == Approx(-10.0).margin(0.001));
    CHECK(settled(s, 3.0) == Approx(-13.5));
    CHECK(s.nodeVoltage("n") == Approx(1.5).margin(0.001));  // no longer held at 0 V
    CHECK(settled(s, 1.0) == Approx(-10.0).margin(0.001));
}
TEST_CASE("the input amp distorts by itself when the guitar is far too loud") {
    auto s = load(circuits::kInputAmp, 192000);   // gain 5.545, so it clips above 2.43 V
    CHECK(peak(s, sineAt(1000, 2.0)) == Approx(11.1).margin(0.2));
    CHECK(peak(s, sineAt(1000, 4.0)) == Approx(13.5).margin(0.01));
}
TEST_CASE("the engine's exponential is as good as the library's") {
    for (double x = -700; x <= 34; x += 0.0137) REQUIRE(std::abs(quickExp(x) / std::exp(x) - 1) < 1e-15);
}
```
Also in `NetlistTests.cpp`: an `opamp` line with too few nodes names its line in the error.

- [ ] **Step 2: Run** `build/engine_tests "*op-amp*,*input amp dist*,*exponential*"`. Expected: fails, unknown part.

- [ ] **Step 3: Implement clipping op-amps** as described under "What planning already settled". In `reduce()`, the row of an op-amp's output node holds the op-amp's equation; parts connected to that node add nothing to the row. On each pass, before the devices are added: a clipped op-amp whose equation says "come back" is released; one that stays clipped gets the row `Vout = ±13.5`. After the move, an output past the limit is set to the limit and marked, and another pass is made. Clipped or not is part of what a failed sample restores.

- [ ] **Step 4: Run** the tests again. Expected: pass. Run the whole suite. Expected: pass.

- [ ] **Step 5: Speed.** `quickExp(double)` in `Devices.h`: split off the power of two, then a polynomial, no table. Stop at a last step of 1 mV; the test that a device was worked out at its true voltage stays at 0.1 mV. `SparseRows` keeps each row from its first to its last entry that is not zero and adds four products side by side. Measure each change with `bench` alternating old and new, best of at least 10 runs, because this machine's speed drifts by 40%.

- [ ] **Step 6: Run** the whole suite and `build/bench`. Expected: all pass, and "Turbo ON, hard strumming" at most 0.75 times its figure before this task.

- [ ] **Step 7: Commit** `feat: op-amps clip at the supply, and the solver is faster`

### Task 3: The new kinds of part

**Files:**
- Modify: `engine/Netlist.*`, `engine/Solver.*`, `engine/Devices.h`, `circuits/models.lib`, `circuits/overdrive_tone.cir`, `tools/make_reference.py`
- Test: `tests/NetlistTests.cpp`, `tests/DeviceSolverTests.cpp`

**Interfaces:**
- Produces these part lines. Values in braces may change while running.
  - `Xname in out amp gain={g} most=315u`: a gain-control chip. The input is held at 0 V through 50 ohm. `gain × input current`, held to ±`most` before the gain, comes **out** of `out`. A negative gain inverts. `most` may be a param. Replaces `vca vc=`, which is removed.
  - `Xname in out ota gm={gm}`: one phaser stage. No input current. `gm × 51.7 mV × tanh(V(in) / 51.7 mV)` comes out of `out`.
  - `Qname c b e MODEL` with an `NPN` model.
  - `Vname node 0 {volts}`: a supply that can change.

- [ ] **Step 1: Write the failing tests:** `"NPN transistor"` (common emitter, 1 mA at V(be) = 25.85 mV × ln(1e-3 / 1e-14), base current 1/300 of it, ± 0.5%); `"gain chip"` (gain −2.5 with 100 µA in gives 250 µA the other way, and holds at `most`); `"phaser cell"` (tanh at 10, 51.7 and 200 mV, ± 0.1%); `"a supply can change while running"` (divider follows `setParam` on the next sample, and `reset()` settles at the new value); `NetlistTests`: an unknown X kind and a missing `gain=` name their line.
- [ ] **Step 2: Run** `build/engine_tests`. Expected: the five new tests fail.
- [ ] **Step 3: Implement.** NPN is the PNP with all three voltages and currents reversed. A changing supply gets its own column in the state, like the input.
- [ ] **Step 4: Move `overdrive_tone.cir`** to `amp gain={treble}` and `amp gain={sum}`, and add `amp` and `ota` to `models.lib`.
- [ ] **Step 5: Run** `python3 tools/make_reference.py --check` and the whole suite. Expected: the same figures as after Task 1, all pass.
- [ ] **Step 6: Commit** `feat: the parts the other five effects are made of`

### Task 4: One reference table per effect

**Files:**
- Modify: `tools/make_reference.py`, `tests/ReferenceTests.cpp`, `tests/UnitRig.h`, `CMakeLists.txt`
- Create: `circuits/bypass.cir`

**Interfaces:**
- Produces: `make_reference.py --check [EFFECT ...]` and `--write [EFFECT ...]`, with effects `overdrive filter compressor distortion phaser equalizer`; none named means all. Each writes `tests/reference/EFFECT.csv`.
- `EFFECTS`: a dict from name to a function `(settings) -> list of placed circuits`, in chain order. An effect that is off places `bypass.cir`.
- Test macro: `REFERENCE_DIR` replaces `REFERENCE_CSV`. `compare(effect, settings)` reads the table's own setting columns.

- [ ] **Step 1: Write `bypass.cir`** from the parts list's output lines, with `.param last=470k` (1 MΩ for the overdrive), and give the overdrive's own output the same follower. Log all six effects' bypass parts in `READING.md`.
- [ ] **Step 2: Restructure the script** so the chain is a list. ngspice runs share the four cores, slowest first, as now.
- [ ] **Step 3: Run** `python3 tools/make_reference.py --check overdrive` with the five bypasses in the chain. Expected: levels within 0.3 dB of −20 and −25; if not, refit the trimmers as in Task 1. Also print the sag of the square wave's flat tops, and note in `STAGE-1-DECISIONS.md` whether the bypass wiring explains Roland's 30%.
- [ ] **Step 4: Commit** `feat: reference tables for each effect, with the rack's bypass wiring`

The C++ side fails its overdrive comparison until Task 5 adds the bypass wiring, so Tasks 4 and 5 are pushed together.

### Task 5: The chain

**Files:**
- Create: `unit/Effect.h/.cpp`, `unit/Overdrive.h/.cpp`, `unit/Rack.h/.cpp`
- Delete: `unit/OverdriveUnit.h/.cpp`
- Modify: `plugin/PluginProcessor.*`, `tools/bench.cpp`, `tests/UnitRig.h`, `tests/PlayingTests.cpp`, `CMakeLists.txt`

**Interfaces:**
- Produces:
```cpp
struct Knobs {   // unit/Rack.h. Each later task adds its effect's own struct here
    OverdriveKnobs overdrive;
};
class Rack {     // same calls as OverdriveUnit had
public:
    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    void setKnobs(const Knobs&) noexcept;
    void process(float* volts, int count) noexcept;
    int latencySamples() const noexcept;
    std::uint64_t unsolvedSamples() const noexcept;
};
// unit/Effect.h. What each effect class provides; Rack calls them directly, there are no virtual functions.
//   void prepare(double rate, double knobUpdatesPerSecond);   void reset() noexcept;
//   void setKnobs(const XKnobs&, bool jump) noexcept;         void updateKnobs() noexcept;
//   double next(double volts) noexcept;                       std::uint64_t unsolved() const noexcept;
class Switched { // an effect's bypass wiring, and the fade between it and the effect
public:
    explicit Switched(double lastOhms = 470e3);
    template <typename Effect> double next(double volts, Effect&& effect) noexcept;
};
```
- Every `XKnobs` starts with `bool on`. Only the overdrive starts on.

- [ ] **Step 1: Write the failing tests** in `PlayingTests.cpp`: `"effects are heard in the rack's order"` is added in Task 10; here, `"with every effect off it is as loud as the guitar"` (±0.3 dB, 80 Hz to 10 kHz), `"the bypass wiring never sleeps"` (switching on after 2 s of a 40 Hz note leaves no slow drift: the average over the next 0.2 s stays within 1% of the note's peak), and every stage 1 playing test moved to `Rack`.
- [ ] **Step 2: Run** them. Expected: do not compile.
- [ ] **Step 3: Implement.** Three speeds: `rate` (input amp, SEND), `half` (2x), `full` (4x), from two nested one-stage JUCE oversamplers. At 88.2/96 kHz `half` equals `rate`; at 176.4/192 kHz all three do. Bypass circuits always run; effect circuits sleep when faded out, and wake from rest under the fade.
- [ ] **Step 4: Run** the whole suite and `build/bench`. Expected: all pass, latency under 3 ms at 44.1, 48, 96 and 192 kHz, and the load with every effect off under 3%.
- [ ] **Step 5: Commit** `feat: the rack's chain, with its real bypass wiring`

---

**Tasks 6 to 10 build one effect each and share these steps.** Each task lists only what differs.

- [ ] **a. Circuit files** from the parts list, and their rows in `READING.md`, both readings.
- [ ] **b. ngspice:** add the effect to `EFFECTS` and its checks to `--check`. Run `--check EFFECT`. Expected: the figures under "ngspice check". Run `--write EFFECT`.
- [ ] **c. Failing tests** as listed. Always included: `matches ngspice: EFFECT, low / middle / high`; `no click: EFFECT` (on and off, and each knob swept, under a ringing chord, using stage 1's click test); `EFFECT sounds the same at any sample rate`. Run them. Expected: fail.
- [ ] **d. Implement** the class, the control laws in `Controls.*` and the estimates in `UnitSettings.h`. Run the tests. Expected: pass.
- [ ] **e. Whole suite and `bench`** with a new row for the effect alone. Expected: all pass, no unsolved samples, load at most the figure given.
- [ ] **f. Commit** `feat: EFFECT`, and push.

### Task 6: Dynamic Filter

**Files:** Create `unit/Filter.h/.cpp`, the four `circuits/filter*.cir`, `tests/reference/filter.csv`. Modify `unit/Rack.*`, `unit/Controls.*`, `tests/RolandTests.cpp`.

**Interfaces:**
- Produces: `struct FilterKnobs { bool on; double sens, cutoff, q; bool up; };` and
  `double sweepGain(double pin3Volts)`: M5207L, `−0.5·max(0, (V − 0.04) / 0.96)` with the corner rounded over 20 mV.
- `filter.cir` params `sweep`, `q`. `filter_envelope.cir` param `sens`, in F, out 61b. `filter_smoothing.cir`, in `5·|61b|`, out ENV. `filter_sweep.cir` params `cutoff` (a supply), `up_ohms`, `down_ohms`, in ENV, out IC46 pin 3.

How they run: the envelope and smoothing at `half`, the sweep circuit at `rate` with its output drawn as a straight line between samples. The rectifier (61a, 62a) is worked out as `5·|V|`.

**ngspice check:** the full rectifier with 61a, 62a and both diodes agrees with `5·|V|` within 2% on a 200 Hz, 50 mV peak note; the filter sweeps from 210 ± 30 Hz to 2.2 ± 0.3 kHz over CUTOFF at SENS 0; the peak is +9.5, +14.7 and +16.6 dB ± 1 at Q 0, 50 and 100.

**Reference table:** CUTOFF/Q (0, 0), (50, 50), (100, 100) at SENS 0; and SENS 50, UP and DOWN, CUTOFF 50, with a steady 200 Hz note.

If 12 kHz misses 1 dB in the table, run this effect and the compressor at `full`. That costs about 5% more and changes nothing else.

**Extra tests:** `"UP opens the filter with harder playing and DOWN closes it"` (level at 2 kHz of a soft and a hard chord); `"the filter opens in about 40 ms"` (30 to 50 ms to 63%).

**Load:** 4%.

### Task 7: Compressor

**Files:** Create `unit/Compressor.h/.cpp`, `circuits/compressor.cir`, `circuits/compressor_level.cir`, `tests/reference/compressor.csv`. Modify `unit/Rack.*`, `unit/Controls.*`, `tests/RolandTests.cpp`.

**Interfaces:**
- Produces: `struct CompressorKnobs { bool on; double attack, sustain; };`,
  `struct ChipGain { double gain, mostAmps; };` and `ChipGain logGain(double pin2Volts, double setAmps)`: µPC1252H2, gain `10^(V / 5.9 mV / 20)`, `mostAmps = setAmps / (1 + gain)`. Task 8 uses it too.
- `compressor.cir` params `gain`, `most`. `compressor_level.cir` params `attack` (gain), `ceiling` (a supply, 67a's output), in CO, out pin 2.

How they run: both at `half`. The level circuit is given CO from the sample before, 10 µs late, in a loop that needs milliseconds.

**ngspice check:** at SUSTAIN 100 and 1 kHz, the output stays within 1.5 dB for −35 to 0 dBm at the compressor's input (Roland's 35 dB). Small-signal gain +4.2, +25.4 and +46.7 dB ± 1 at SUSTAIN 0, 50 and 100. After a loud note the gain comes back in 163, 33 and 7 ms ± 15% (to 63%) at ATTACK 0, 50 and 100, with SUSTAIN 50. It comes down in 3 to 6 ms at any ATTACK: on this rack the knob sets how fast the next note is let through, not how fast a loud one is caught.

**Reference table:** steady 1 kHz, 82 Hz and 6 kHz notes at −50, −30 and −10 dBm; ATTACK/SUSTAIN (0, 0), (50, 50), (100, 100).

**Extra tests:** `"Roland: 35 dB of compression"`; `"ATTACK sets how fast the gain comes back"` (the three times above, within 15%); `"a dying note rises smoothly and silence stays silent"` (a chord fading over 5 s at SUSTAIN 100: no step in level above 1 dB between 10 ms windows, and after 10 s of silence the output is under −90 dBm).

**Load:** 4%.

### Task 8: Distortion

**Files:** Create `unit/Distortion.h/.cpp`, `circuits/distortion.cir`, `circuits/distortion_tone.cir`, `tests/reference/distortion.csv`. Modify `unit/Rack.*`, `unit/Controls.*`, `unit/UnitSettings.h`, `tests/RolandTests.cpp`.

**Interfaces:**
- Consumes: `logGain` (Task 7), `toneChipGains` (Task 1).
- Produces: `struct DistortionKnobs { bool on; double tone, dist; };`. `distortion.cir` params `gain`, `most`. `distortion_tone.cir` params `treble`, `sum`.
- The −25 mV offset is what trimmer VR6 is set for on page 9. It is a 28.3 MΩ resistor from +15 V into 54b(−), 0.53 µA, listed in `READING.md` as standing for VR6.

Runs at `full`.

**ngspice check:** 20, 44 and 68 dB of gain ± 1 at DIST 0, 50 and 100; 54b stops at ±13.5 V; the zener node at 2.3 to 2.7 V on a hard note; offset −25 ± 1 mV.

**Reference table:** TONE/DIST (0, 0), (50, 50), (100, 100), at stage 1's seven frequencies and three levels.

**Extra tests:** `"Roland: distortion offset"` (54b, no input, TONE 50, DIST 0 and 100: −25 mV ± 10); `"false tones stay 40 dB down"` for a 3.5 kHz note at DIST 100. If that fails, report the figure and run this effect at 8x only if the load allows it.

**Load:** 7%.

### Task 9: Phaser

**Files:** Create `unit/Phaser.h/.cpp`, `unit/PhaserSweep.h/.cpp`, `circuits/phaser.cir`, `tests/reference/phaser.csv`. Modify `unit/Rack.*`, `unit/Controls.*`, `unit/UnitSettings.h`, `tests/RolandTests.cpp`.

**Interfaces:**
- Produces: `struct PhaserKnobs { bool on; double rate, depth, resonance; };`,
```cpp
class PhaserSweep {   // 75a, 75b and IC76: a triangle, then DEPTH. Returns the voltage at IC59 pin 9
    void prepare(double rate); void reset() noexcept;
    void setControls(double rateGain, double depthGain) noexcept;
    double next() noexcept;
};
class NoiseLevel {    // one NE572 rectifier and its two capacitors. Returns IR in amps
    void prepare(double rate); void reset() noexcept;
    double next(double volts) noexcept;
};
```
- `phaser.cir` params `squeeze`, `expand` (the two NE572 gain cells), `stage` (the four IR3109 cells' gm), `resonance`. The whole sound path, including the resonance loop, is one circuit, so the loop has no added delay.
- `UnitSettings.h`: `kPhaserRestVolts = −0.073` (Fitted: equal peaks, page 9), `kNoiseLeastAmps = 0.1e-6` (Estimate), the RD4.3JB2 curve (Estimate).

Runs at `full`; the sweep and the two level detectors at `rate`, with `stage`, `squeeze` and `expand` drawn as straight lines between samples.

**ngspice check:** 400 Hz, 200 mVpp square with all controls at 0: six peaks within 0.05 ms and 15% of the parts list's table, first two highs equal within 15%. Triangle ±11.2 V, 0.064 Hz ± 10% at RATE 0 and 6.4 Hz ± 10% at RATE 100. `method=gear` and plain op-amps; compare one hard note with clipping op-amps too.

**Reference table:** DEPTH 0 and RESONANCE 0, 50, 100, at 30 frequencies from 40 Hz to 12 kHz. The test allows 1 dB where the level is within 12 dB of the highest, and elsewhere checks that each notch sits within 3% of its frequency.

**Extra tests:** `"Roland: phaser waveform"` (all controls 0, peaks as above); `"RATE and DEPTH move the sweep as far and as fast as the rack's"`; `"RESONANCE 100 rings but dies away"` (1 s of loud chord, then silence: 60 dB down within 3 s, at 20 settings of the sweep).

**Load:** 17%. This is the dearest effect. If it lands above that, take the output section (71a onward) out into its own circuit file, which changes nothing in the sound.

### Task 10: Equalizer

**Files:** Create `unit/Equalizer.h/.cpp`, `circuits/equalizer.cir`, `tests/reference/equalizer.csv`. Modify `unit/Rack.*`, `unit/Controls.*`, `tests/RolandTests.cpp`, `tests/PlayingTests.cpp`.

**Interfaces:**
- Consumes: `toneChipGains<4>` with `Pin3{47e3, 1e3, 2, 1e3}`: all four controls share one pin 3.
- Produces: `struct EqualizerKnobs { bool on; double hi, mid, lo, outLevel; };` with the bands −50 to +50. `equalizer.cir` params `hi`, `mid`, `lo`, `level`. Gain chips overload at 380 µA.

Runs at `half`, after the 4x section.

**ngspice check:** each band at ±50 gives ±15 ± 2 dB; flat within 0.5 dB from 20 Hz to 20 kHz at 0; −4.5 and −7.9 dB ± 0.5 at OUT LEVEL 100 and 70.

**Reference table:** bands and OUT LEVEL at (−50, 0), (0, 50), (50, 100), and one band at a time at ±50.

**Extra tests:** `"Roland: each equalizer band gives 15 dB"` (±2); and now that the chain is whole: `"effects are heard in the rack's order"` (compressor before distortion differs from the reverse: SUSTAIN 100 holds the distortion's harmonics steady over 20 dB of input); `"everything on, played hard, is solved from start to end"` (stage 1's random-knob test over all 18 controls, 20 seeds, each effect switching at random, no unsolved samples).

**Load:** 3%.

### Task 11: App, plugin and panel

**Files:** Modify `plugin/PluginProcessor.*`, `plugin/RackEditor.*`, `tests/ProcessorTests.cpp`, `tests/PanelTests.cpp`.

**Interfaces:**
- New parameters, all with version hint 2 so that songs made with stage 1 keep their automation: `df_on df_sens df_cutoff df_q df_up`, `cs_on cs_attack cs_sustain`, `ds_on ds_tone ds_dist`, `ph_on ph_rate ph_depth ph_resonance`, `eq_on eq_hi eq_mid eq_lo eq_level`. Knobs start at 50, the bands at 0, OUT LEVEL at 100, UP. New effects start off.
- `std::array<std::string, 2> displayLines(bool power, const std::array<bool, 8>& on, const std::string& topLine)`.

The panel stays the simple one until stage 4, and grows to 1100 x 470:

```
RACK EIGHT          [ Compressor      ]   1  2  3  4  5  6  7  8      POWER
                    [ * 2 3 * * 6 * * ]   lit = on. 7 and 8 wait for stage 3
INPUT 1|2   INPUT LEVEL ----|----   meter                             MUTED
 1 DYNAMIC FILTER          2 COMPRESSOR     3 OVER DRIVE
   SENS CUTOFF Q  UP/DOWN    ATTACK SUSTAIN   TONE DRIVE  TURBO       MASTER
 4 DISTORTION      5 PHASER                 6 EQUALIZER               VOLUME
   TONE DIST         RATE DEPTH RESONANCE     HI MID LO OUT LEVEL
```

- The top line shows the effect touched last, by its name on the rack's lid. Keys 7 and 8 are dark and do nothing; pointing at them says "Digital Delay, coming in stage 3" and "Digital Chorus, coming in stage 3".

- [ ] **Step 1: Write the failing tests:** `"a song made with stage 1 opens unchanged"` (a state saved by 0.1.2, kept as text in the test: same six settings, every new effect off, output equal to a fresh rack with those settings); `"the display shows the number of each effect that is on"`; `"each key switches its own effect"`; `"every knob moves its own setting"` over all controls; `"keys 7 and 8 do nothing yet"`. The stage 1 tests for size, names and clicks run over the new controls too.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement.** Build the six sections from one table of names, parameters and positions.
- [ ] **Step 4: Run** the whole suite. Expected: pass. Render the panel at 1x and 2x, look at it, and compare its lettering, keys and spacing with the owner's photos.
- [ ] **Step 5: Commit** `feat: all six analog effects on the panel`

### Task 12: Load, builds and handover

**Files:** Modify `tools/bench.cpp`, `.github/workflows/apps.yml`, `VERSION.txt` (0.2.0), `README.md`. Rename `docs/TRYING-STAGE-1.md` to `docs/TRYING-IT.md`. Create `docs/STAGE-2-DECISIONS.md`.

- [ ] **Step 1: Bench rows:** each effect alone; three patches from the owner's manual's factory charts, one clean, one lead and one phased (settings copied into `bench.cpp`, delay and chorus left out); all six on with hard strumming; all six on at INPUT LEVEL +24; silence after playing.
- [ ] **Step 2: Run** `build/bench`. Expected: no unsolved samples, silence no dearer than playing, every worst block under 100%, factory patches at most 25%. Write all figures down, also those that miss.
- [ ] **Step 3: Memory-checked build:** the whole suite with `-fsanitize=address,undefined`. Expected: all pass.
- [ ] **Step 4: pluginval** at strictness 7. Expected: `SUCCESS`.
- [ ] **Step 5: Push, and wait for the GitHub checks** on Linux, Mac and Windows. Expected: green. Copy the Mac and Windows load figures into `STAGE-2-DECISIONS.md`.
- [ ] **Step 6: Guide.** In plain words: what is new, a sound to try for each effect, that TONE on the overdrive is now brighter than in 0.1.2 and why, that the equalizer is quieter than bypass by design, and the load to expect.
- [ ] **Step 7: Commit** `docs: how to try the six analog effects`

## Final checks

Run: `python3 tools/make_reference.py --check` Expected: every line `ok`.
Run: `ctest --test-dir build -j4` Expected: 100% passed.
Run: `git grep -il "roland\|gp-8" -- plugin` Expected: only comments and tests, nothing a user can see.

Then one fresh reviewer reads the whole branch, as in stage 1, with the Review Focus list above.
