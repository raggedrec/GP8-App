# Stage 3: Delay, Chorus, Master Volume and Both Outputs, Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The app and plugin play the rack's whole chain: all eight effects, the rack's own MASTER VOLUME, stereo sound, and a choice between OUTPUT and LINE OUT.

**Architecture:** The analog parts around both digital chips are circuits, solved like the rest. The two chips are rebuilt from Roland's published figures. Everything after SEND runs in the rack's 2x section, and the chorus splits the sound into left and right. The steep filters next to the converters are linear, so they are solved exactly ahead of time.

**Tech Stack:** C++20, CMake 3.22+, JUCE 9.0.7, Catch2 3.16.1, ngspice 42 and Python 3 (checks only), pluginval 1.0.4, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-24-gp8-digital-unit-design.md`. **Every part value, chip figure and ngspice result:** `docs/STAGE-3-CIRCUITS.md`, called "the parts list" below.

## Global Constraints

- All Global Constraints of stages 1 and 2 still hold: formats, starts muted, safe ceiling, no Roland names in view, no allocation or locks on the audio thread, no `-ffast-math`, estimates only in `unit/UnitSettings.h`, every part in `circuits/READING.md`.
- Full circuit model. No simplified effect without asking the owner. The one shortcut here is named under "What planning already settled" and is part of what the owner approves.
- Match ngspice within 1 dB from 40 Hz to 12 kHz, and within 2 dB on the first five harmonics, at low, middle and high settings.
- Roland's checks: delay 40 Hz to 12 kHz and chorus 40 Hz to 15 kHz, +0/−3 dB (we allow +1); E.LEVEL 100 (delay) and 70 (chorus) equal to the direct sound (we allow 2 dB); F.BACK 100 on the chorus just at the edge of howling; −20 dBm in gives −20 dBm out at MASTER VOLUME 70.
- Added delay stays as it is now, under 3 ms.
- The six analog effects must sound exactly as in 0.2.1 at SEND: `tests/reference/` for them does not change.

## Review Focus

Things a player will hit that the spec implies but does not spell out, most likely first. Each has a test in the task named.

1. Turning D.TIME while a note rings: a short silence as on the rack, no click, no burst of noise, no slide in pitch. (Task 5)
2. A mono track, or one speaker: nothing goes missing. It gets half of each side, as the rack does with one jack used. (Task 7)
3. A song made with 0.2.1: opens with delay and chorus off, on OUTPUT, and within 0.5 dB as loud at MASTER VOLUME 50, 70 and 100. (Task 7)
4. F.BACK at 100 on both effects with a loud chord: it may ring, never runs away, and dies when F.BACK is turned down. (Task 6)
5. Leftover sound: POWER off and on starts with empty memories, and a music program that exports a song does not cut the last echoes off. (Tasks 5 and 7)

## What planning already settled

Do not reopen without new evidence.

- **All circuits work in ngspice** and agree with Roland. Results are at the end of the parts list. Three misprints in the drawing are corrected there, with reasons.
- **The one shortcut.** The 12 transistor followers in the filters next to the converters (5 in the delay, 7 in the chorus) are treated as perfect ones with 18.1 ohm. In ngspice, real transistors and perfect ones differ by 0.12 dB at most, and the transistors' own overtones are 58 dB or more under the note. The two followers in the feedback paths, Q45 and Q54, stay real transistors. The files for ngspice keep every transistor.
- **Why.** With real transistors, delay and chorus would add 13% of a core at 2x, and at 2x the ordinary solver would still be up to 2 dB wrong at 15 kHz, because these filters are so steep. At 4x they would add about 25%. Solved exactly at 2x, they are right within 0.12 dB up to 15 kHz and cost almost nothing.
- **Load, timed on this machine at 2x:** squeeze 1.6%, one stretch 0.4%, one mixer 0.4%, master and one output 0.5%. Expected: delay 3%, chorus 4.5%, the rest 1.5%.
- **So all eight effects will need about 34% of a core on average and 43% at worst here, and up to 47% at worst on the Windows machine.** The spec's goal is 25%. The six analog effects already use it up. Nothing breaks up below 100%, and typical patches use three or four effects. Task 8 measures it, and the owner decides whether another round of speed work comes first.
- **RATE, DEPTH and PRE DELAY of the chorus are estimates.** Roland published the ends of RATE and PRE DELAY for a sister unit with the same chip. How the knobs run between them, and DEPTH in milliseconds, are guesses that fit the names of Roland's factory sounds. The owner's ear decides.

## File Structure

| Path | Responsibility |
|---|---|
| `circuits/return.cir`, `delay_boost.cir`, `delay_feedback.cir`, `delay_mix.cir`, `chorus_buffer.cir`, `chorus_feedback.cir`, `chorus_mix.cir`, `master.cir`, `line_out.cir` | One circuit each, for the app and ngspice |
| `circuits/converter_squeeze.cir` | 77b and 92b, which are the same |
| `circuits/delay_stretch.cir`, `chorus_stretch.cir` | 79a; 84a and 84b, which have 100p more |
| `tools/converter_input.cir`, `delay_output.cir`, `chorus_output.cir` | The filters with real transistors. ngspice only |
| `unit/ExactFilter.h/.cpp` | The filters next to the converters, solved ahead of time |
| `unit/Converter.h/.cpp` | The chips' clock, 12-bit steps, memory, and the squeeze and stretch around them |
| `unit/Delay.h/.cpp`, `unit/Chorus.h/.cpp` | One effect each |
| `unit/Outputs.h/.cpp` | Master volume, OUTPUT and LINE OUT for both sides |
| `unit/Rack.*` | Stereo from the chorus on, and which socket is heard |
| `unit/Controls.*`, `unit/UnitSettings.h` | New control laws and estimates |
| `tools/make_reference.py`, `tests/reference/delay.csv`, `chorus.csv`, `outputs.csv` | ngspice checks and tables |
| `plugin/*` | New settings, panel with all eight effects |

---

### Task 1: The circuit files and their ngspice checks

**Files:**
- Create: every `.cir` file in the table above, `tests/reference/delay.csv`, `chorus.csv`, `outputs.csv`
- Modify: `tools/make_reference.py`, `circuits/READING.md`

**Interfaces:**
- Produces, as `.param` names: `converter_squeeze` `squeeze back`; `delay_stretch`, `chorus_stretch` `stretch`; `delay_feedback` `feedback`; `chorus_feedback` `feedback trim`; `delay_mix`, `chorus_mix` `level wet`; `master` `volume`. `back` and `wet` feed a `V` source each, the second input of that circuit. In `chorus_mix.cir`, `wet` is the left or the right side.
- Nodes the app reads: `converter_squeeze` `out` (DELAY IN, CHO IN); `*_mix` `b`, the wet sound after its level chip.
- `make_reference.py delay|chorus|outputs`, with `--check` and `--write` as before.

- [ ] **Step 1: Write the checks first**, each printing `ok` or `FAILED`. The converter is `min(5,max(0,V))`, with the loss of its sample and hold, `sin(x)/x` with `x = π·f/rate`, worked in afterwards:
  - all off, MASTER VOLUME 70, 1 kHz at −20 dBm: −20 ± 0.5 dBm at OUTPUT
  - echo and chorus alone against the direct sound at 40, 100, 1000, 6000 Hz and 12 kHz (15 kHz for the chorus): between +1 and −3 dB of their level at 1 kHz
  - E.LEVEL 100 (delay): +1.6 ± 0.3 dB; E.LEVEL 70 (chorus): −0.9 ± 0.3 dB, both sides alike
  - 1 kHz with 12.15 V peak into 77a: the converter's input clips at both ends, its middle at 2.50 ± 0.05 V, for both effects
  - chorus feedback once round, F.BACK 100: loudest between 3 and 7 kHz, −0.1 ± 0.1 dB with `trim` as in `UnitSettings.h`
  - delay feedback once round at F.BACK 50, 60 and 100: −17.9, −10.0 and −3.8 ± 0.5 dB
  - LINE OUT against OUTPUT at 40, 300, 1000, 3000 and 10,000 Hz: +3.9, −2.0, +1.0, +8.1, +5.4 ± 0.3 dB
- [ ] **Step 2: Run** `python3 tools/make_reference.py --check delay chorus outputs`. Expected: fails, no such circuit files.
- [ ] **Step 3: Write the circuit files** from the parts list, and `READING.md` with both readings and the three misprints. Two notes. A `V` line whose value is a formula must reach ngspice as a `B` source. And ngspice sometimes trips over its first step: start the note 1, 3.7, 13 or 41 µs later and try again.
- [ ] **Step 4: Run** the same command. Expected: every line `ok`, in about a minute.
- [ ] **Step 5: Tables.** `delay.csv`: E.LEVEL 50, 75, 100 with F.BACK 0, read at the mixer's node `b`, at 40, 100, 300, 1000, 3000, 6000 and 12,000 Hz with 0.05, 0.5 and 3 V peak at the return amp's output. `chorus.csv`: E.LEVEL 50, 70, 100, both sides, RATE and DEPTH 0. `outputs.csv`: from the guitar, all effects off, OUTPUT at MASTER VOLUME 30, 70 and 100 and LINE OUT at 70, all of `FREQUENCIES` at `TEST_PEAK` and 0.3 V. Leave out overtones above half the chip's rate. Run `--write` for the three.
- [ ] **Step 6: Run** `python3 tools/make_reference.py --check` and `ctest --test-dir build -j4`. Expected: all `ok`, all pass (new `.cir` files get program code of their own, and `CircuitCodeTests` covers them).
- [ ] **Step 7: Commit** `feat: circuits for the delay, chorus, master volume and outputs`

### Task 2: Filters solved ahead of time

**Files:** Create `unit/ExactFilter.h`, `unit/ExactFilter.cpp`, `tests/ConverterTests.cpp`. Modify `CMakeLists.txt`.

**Interfaces:**
- Produces:
```cpp
namespace unit {
struct FollowerStage { double emitterFarads, baseFarads; };  // the capacitors to a and to b. Every resistor is 10K
struct Coupling { double farads = 0.0, ohms = 0.0; };        // in front of the first stage, or nothing
// The sound between two samples is taken as a smooth curve (a cubic), so the answer comes one sample late.
class SmoothFilter {
public:
    explicit SmoothFilter(std::initializer_list<FollowerStage> stages);
    void prepare(double rate);
    void reset(double volts) noexcept;  // as if it had always been at "volts"
    double next(double volts) noexcept;
};
// For a converter's staircase: it holds still, and may jump once in each sample.
class StepFilter {
public:
    StepFilter(Coupling coupling, std::initializer_list<FollowerStage> stages);
    void prepare(double rate);
    void reset(double volts) noexcept;
    double next() noexcept;                             // no jump in this sample
    double next(double volts, double when) noexcept;    // jumps to "volts" at "when", 0 to 1
};
}
```

- [ ] **Step 1: Write the failing tests**

```cpp
// From the formula of three followers with two poles each: 1 / (1 + 2 s R Cb + s^2 R^2 Ca Cb), parts list
TEST_CASE("the converters' input filter is exact at 2x") {
    for (const double rate : {88200.0, 96000.0}) {
        SmoothFilter filter{{2.2e-9, 1.2e-9}, {3.3e-9, 220e-12}, {8.2e-9, 100e-12}};
        filter.prepare(rate);
        CHECK(gainDb(filter, rate, 1000) == Approx(0.0).margin(0.1));
        CHECK(gainDb(filter, rate, 10000) == Approx(2.0).margin(0.15));
        CHECK(gainDb(filter, rate, 12000) == Approx(3.0).margin(0.2));
        CHECK(gainDb(filter, rate, 15000) == Approx(6.4).margin(0.3));
        CHECK(gainDb(filter, rate, 25000) == Approx(-17.6).margin(1.2));
    }
}
```
  Also `"the output filter takes a step at its true moment"`: one step of 1 V at `when` 0, 0.3 and 0.9 against the same filter run 64 times as fast, within 0.1 mV at every sample; `"the output filter's response"`: 10, 15, 20 and 25 kHz give +0.3, +0.7, −1.8 and −12.2 ± 0.2 dB; and `"the exact filters match the transistors"`: against `tools/converter_input.cir`, read from a `TOOLS_DIR` that CMake sets, and solved by `Circuit` at 768 kHz, within 0.2 dB from 40 Hz to 15 kHz.

- [ ] **Step 2: Run** `cmake --build build --target unit_tests && build/unit_tests "*filter*exact*,*output filter*"`. Expected: does not compile, `ExactFilter.h` missing.
- [ ] **Step 3: Implement.** Each stage has two states: the voltage on its emitter capacitor and the one on b. A follower passes 0.9982 of its input. With `T` one sample, `x' = Ax + Bu` gives `x ← e^{AT}x + Σ Γk·u[k]`, where `Γk = ∫ e^{A(T−t)}·B·Lk(t) dt` and `Lk` are the four cubics through samples −1, 0, 1 and 2. Work both out in `prepare`: the exponential by scaling and squaring, the integrals with 12-point Gauss-Legendre. For the staircase, `x ← e^{AT}x + G(T)·old + G((1−when)·T)·(new − old)` with `G(t) = ∫₀ᵗ e^{As}·B ds`, from a table of 256 steps with straight lines between them. Fixed-size arrays, no allocation outside `prepare`.
- [ ] **Step 4: Run** the same command. Expected: PASS.
- [ ] **Step 5: Commit** `feat: the converters' filters, solved exactly ahead of time`

### Task 3: Stereo rack, master volume and both outputs

**Files:** Create `unit/Outputs.h/.cpp`. Modify `unit/Rack.*`, `unit/Controls.*`, `tests/UnitRig.h`, `tests/ReferenceTests.cpp`, `tests/RolandTests.cpp`, `tests/PlayingTests.cpp`, `tools/bench.cpp`, `plugin/PluginProcessor.cpp` (only so that it still builds, playing left on both sides).

**Interfaces:**
- Consumes: Task 1's `return.cir`, `master.cir`, `line_out.cir`; `sweepGain(pin3Volts)`, the M5207L's law.
- Produces:
```cpp
namespace unit {
struct Stereo { double left, right; };
enum class Socket { output, lineOut, send };  // "send" is for tests: the rest of the rack then sleeps
double masterGain(double volts);              // sweepGain(joined({{volts, 47e3 + 4.7e3}, {0.0, 12e3}}).volts)
class Outputs {  // prepare, reset, unsolved as in every effect
    void setKnobs(double masterVolume, Socket socket, bool jump) noexcept;
    void updateKnobs() noexcept;
    Stereo next(Stereo volts) noexcept;
};
}
// Knobs gains: double masterVolume = 70; Socket socket = Socket::output;
void Rack::process(float* left, float* right, int count) noexcept;  // guitar volts in "left"; the socket's volts out
```
- `allOff()` in `UnitRig.h` sets `socket = Socket::send`, so every existing test and table keeps its meaning. `Rig::play` still returns the left side and also keeps `std::vector<double> right`.

The equalizer's loop at 2x now runs on: equalizer, `send.cir`, `return.cir`, (delay and chorus from Tasks 5 and 6), `Outputs`. `toHalf` gets two channels: one goes up, two come down. Changing the socket fades over `kSwitchSeconds`, with both running only while it fades.

- [ ] **Step 1: Write the failing tests**

```cpp
TEST_CASE("Roland: -20 dBm in gives -20 dBm out at MASTER VOLUME 70") {
    auto knobs = allOff();
    knobs.socket = unit::Socket::output;
    Rig rig(knobs);
    const auto note = sine(1000, 100.0 * kTestPeak);  // 40 dB above -60 dBm
    rig.play(0.5, note);
    const auto left = rig.play(0.5, note);
    CHECK(dbm(left) == Approx(-20.0).margin(0.5));
    CHECK(rig.right == left);  // nothing has split the sound yet
}
```
  Also: `"MASTER VOLUME follows the chip"` in `ControlsTests.cpp`: `masterGain` of 0, 0.5, 2.5, 3.5 and 5 V is 0, −0.028, −0.2245, −0.3226 and −0.4697 ± 0.001; `"matches ngspice: outputs"` over the four sets of `outputs.csv`; `"changing the socket or MASTER VOLUME does not click"` with stage 1's click measure; and all six effects' tables again, unchanged.

- [ ] **Step 2: Run** `build/unit_tests`. Expected: does not compile, `Socket` missing.
- [ ] **Step 3: Implement.** MASTER VOLUME glides with `controlSeconds(51.7e3)`, like the other knobs.
- [ ] **Step 4: Run** the whole suite. Expected: pass, with no change to the six effects' tables or their limits.
- [ ] **Step 5: Commit** `feat: the rack's own master volume, OUTPUT and LINE OUT, in stereo`

### Task 4: The converters and the noise reduction around them

**Files:** Create `unit/Converter.h/.cpp`. Modify `unit/PhaserSweep.h/.cpp`, `unit/Phaser.*`, `unit/Effect.h`, `unit/UnitSettings.h`. Test: `tests/ConverterTests.cpp`.

**Interfaces:**
- Consumes: `SmoothFilter`, `StepFilter`, `converter_squeeze.cir`, `delay_stretch.cir`, `chorus_stretch.cir`.
- Produces:
```cpp
// NoiseLevel gains a constructor: NoiseLevel(double riseSeconds, double fallSeconds). The phaser passes 0.010, 0.100.
// Phaser's private Line moves to unit/Effect.h.
class ChipClock {                             // a chip that runs at a rate of its own, slower than the rack's
public:
    void prepare(double rackRate, double chipHz);
    void reset() noexcept;
    std::optional<double> tick() noexcept;    // where in this sample the chip takes its next one, 0 to 1
};
int toCode(double volts) noexcept;            // 0 to 5 V in 4095 steps. Beyond them it stops at the ends
double fromCode(int code) noexcept;
class ConverterInput {                        // filter and squeeze: from DRY and the feedback to DELAY IN or CHO IN
public:
    void prepare(double rate);
    void reset() noexcept;
    double next(double dry, double feedback) noexcept;
    int codeAt(double when) const noexcept;   // what the converter reads at that moment of the sample before last
    std::uint64_t unsolved() const noexcept;
};
class ConverterOutput {                       // the staircase, its filter and the stretch: from the ladder to WET
public:
    explicit ConverterOutput(std::string_view stretchCircuit);
    void prepare(double rate);
    void reset() noexcept;
    double next() noexcept;
    double next(int code, double when) noexcept;
    std::uint64_t unsolved() const noexcept;
};
```
- `UnitSettings.h` gains `kConverterRiseSeconds = 0.001`, `kConverterFallSeconds = 0.068` (Derived), `kConverterBiasOhms = 24.5e3` (Fitted: VR8 and VR9, service notes page 9).

- [ ] **Step 1: Write the failing tests:** `"12 bits over 5 volts"`: 0, 2.5 and 5 V give codes 0, 2048 (or 2047) and 4095, −1 V and 9 V the ends, and `fromCode(toCode(v))` is within 0.62 mV; `"the chip's clock keeps its own time"`: at 88.2, 96 and 192 kHz, one second holds 31,250 ± 1 ticks, evenly spaced to 1e-9 of a sample; `"squeezed and stretched, a note comes back"`: 1 kHz at 0.01, 0.1, 1 and 3 V peak through both, straight from code to code, is 3.7 ± 0.3 dB louder at every level, and 0.01 V is 40 dB above the noise between its overtones; `"Roland: the converters clip evenly"`: 12.15 V peak at 1 kHz reaches code 0 and code 4095, for equally long ± 10%.
- [ ] **Step 2: Run** `build/unit_tests "*converter*,*12 bits*,*chip's clock*,*squeezed*"`. Expected: does not compile.
- [ ] **Step 3: Implement.** `codeAt` puts a cubic through the last four squeezed voltages. The gain cells are set from `NoiseLevel` about 48,000 times a second with a straight line between, as in the phaser. The input level is that of DELAY IN minus 2.5 V, the output level that of the filtered staircase through 10 µF into 22.27K.
- [ ] **Step 4: Run** the whole suite. Expected: pass, the phaser's tests unchanged.
- [ ] **Step 5: Commit** `feat: 12-bit converters and the noise reduction around them`

### Task 5: Digital Delay

**Files:** Create `unit/Delay.h/.cpp`. Modify `unit/Rack.*`, `unit/Controls.*`, `unit/UnitSettings.h`, `tests/EffectTests.cpp`, `tests/ReferenceTests.cpp`, `tests/RolandTests.cpp`, `tests/PlayingTests.cpp`, `tests/UnitRig.h`.

**Interfaces:**
- Consumes: Task 4; `delay_boost.cir`, `delay_feedback.cir`, `delay_mix.cir`; `toneChipGains<2>` with `Pin3{82e3, 1.5e3}` and the phaser's pin (47K + 4.7K, 4.7K).
- Produces: `struct DelayKnobs { bool on = false; double level = 59; int timeMs = 300; double feedback = 42; };` `class Delay` with the functions every effect has, plus `double echoVolts() const noexcept` (node `b` of the mixer) and `bool silent() const noexcept`. `struct DelayGains { double feedback, level; }; DelayGains delayGains(double feedbackVolts, double levelVolts);`
- `UnitSettings.h`: `kDelayHz = 31250` (Derived), `kDelayWords = 32768`, `kDelayMuteSeconds = 0.033` (Derived, page 10).

`Delay` does not use `Switched`. Its dry path always runs through 77a and 79b. Three gates fade over `kSwitchSeconds`: into the squeeze (open when off), and the feedback and the echo (open when off, or while D.TIME's mute lasts). After it is switched off the wet path keeps running for 1.05 s, so its memory fills with silence, and then sleeps. The words read are `max(1, round(timeMs × 31.25))` back.

- [ ] **Step 1: Write the failing tests**
  - `"matches ngspice: delay"` over `delay.csv`, through `echoVolts()`, D.TIME 100.
  - `"Roland: delay response"` and `"Roland: at E.LEVEL 100 the echo is as loud as the guitar"` (±2 dB).
  - `"the echo comes after D.TIME"`: a 5 ms burst at D.TIME 0, 1, 100, 300 and 1000; the echo's loudest moment lies D.TIME + 0.1 ms ± 0.1 ms after the burst's, less the filters' own delay measured at 0.
  - `"each repeat fades as the circuit says"`: a 100 ms note at D.TIME 500: the second echo is 17.9, 10.0 and 3.8 ± 1 dB under the first at F.BACK 50, 60 and 100.
  - `"turning D.TIME silences the echo and never slides"`: during a held 1 kHz note, 300 → 310 → 500: echo below −60 dB from 12 ms to 30 ms after the last turn, back within 60 ms, no click by stage 1's measure, and only 1 kHz ± 5 Hz before and after.
  - `"switched off, the echo stops, and nothing old comes back"`: off for 2 s, then on: silence. And after `reset()`: silence.
  - `"the delay costs nothing much while it is off"`: `silent()` is true 1.1 s after it is switched off.
  - `"no click: delay on and off"`, and the random-knob test with D.TIME among the knobs.
- [ ] **Step 2: Run** `build/unit_tests "*delay*,*echo*,*D.TIME*"`. Expected: does not compile.
- [ ] **Step 3: Implement.** Order in each sample: boost, converter input with the last sample's feedback, one tick at most (write, then read), converter output, feedback circuit, mixer.
- [ ] **Step 4: Run** the whole suite. Expected: pass.
- [ ] **Step 5: Commit** `feat: Digital Delay`

### Task 6: Digital Chorus

**Files:** Create `unit/Chorus.h/.cpp`. Modify the same files as Task 5.

**Interfaces:**
- Consumes: Task 4; `chorus_buffer.cir`, `chorus_feedback.cir`, `chorus_mix.cir` twice, `chorus_stretch.cir` twice.
- Produces: `struct ChorusKnobs { bool on = false; double rate = 38, depth = 58, level = 100, preDelay = 35, feedback = 0; };` `class Chorus` whose `next` returns `Stereo`, plus `Stereo wetVolts() const noexcept`. `struct ChorusGains { double feedback, left, right; }; ChorusGains chorusGains(double feedbackVolts, double levelVolts);` (the level line feeds two chips: each pin sees it with twice the ohms).
- `UnitSettings.h`: `kChorusHz = 50000` (Published), `kChorusSlowestHz = 0.1`, `kChorusFastestHz = 14` (Published for the RCE-10), `kChorusLeastMs = 0.5`, `kChorusMostMs = 35` (the same), `kChorusDepthMs = 5` (**Guess**), `kChorusFeedbackTrimOhms = 7.2e3` (Fitted: VR10, service notes page 9).

RATE is `0.1 · 140^(rate/100)` Hz. With `t` a triangle from 0 to 1, output A reads `pre + depth · t` and output B `pre + depth · (1 − t)` milliseconds back, on a straight line between two words, and rounds to 12 bits again. Output B is the left side and the only one that feeds back. PRE DELAY and DEPTH glide over 20 ms (**our choice**: a jump would click, and nobody has published what the chip does). The triangle keeps going while the chorus is off. It is reset only by `Rack::reset()`.

- [ ] **Step 1: Write the failing tests**
  - `"matches ngspice: chorus"` over `chorus.csv`, both sides, RATE and DEPTH 0.
  - `"Roland: chorus response"`, `"Roland: at E.LEVEL 70 the chorus is as loud as the guitar"` (±2 dB).
  - `"Roland: F.BACK 100 is just at the edge"`: service notes' own setting (RATE 100, DEPTH 0, E.LEVEL 100, PRE DELAY 50, F.BACK 100). After a loud chord it still rings 1 s later and is quieter after 5 s; with `kChorusFeedbackTrimOhms` at 8.5K it is not.
  - `"the two sides move against each other"`: a 1 kHz note alone in the wet path: its pitch on the left is above 1 kHz while that on the right is below, changing over every half cycle.
  - `"RATE runs from 0.1 to 14 Hz"`: 0, 38, 78 and 100 give 0.100, 0.654, 4.72 and 14.0 Hz ± 1%, timed on the wet sound's pitch.
  - `"both F.BACK at 100 never run away"`: delay and chorus on, a chord at INPUT LEVEL +24: every sample solved and inside ±13.5 V, and 60 dB down within 20 s of turning both F.BACK to 0.
  - `"false tones in the chorus stay down"`: a loud 5 kHz note, DEPTH 0: nothing between 20 Hz and 15 kHz above −50 dB of it, except its overtones.
  - `"no click: chorus on and off, PRE DELAY, DEPTH"`, `"off, both sides are the same"`, and the random-knob test over all 27 controls.
- [ ] **Step 2: Run** `build/unit_tests "*chorus*,*F.BACK*,*RATE*"`. Expected: does not compile.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** the whole suite. Expected: pass.
- [ ] **Step 5: Commit** `feat: Digital Chorus`

### Task 7: App, plugin and panel

**Files:** Modify `plugin/PluginProcessor.*`, `plugin/RackEditor.*`, `tests/ProcessorTests.cpp`, `tests/PanelTests.cpp`.

**Interfaces:**
- New parameters, version hint 3: `dd_on`, `dd_level` 59, `dd_time` 0–1000 start 300 with label "ms", `dd_feedback` 42; `dc_on`, `dc_rate` 38, `dc_depth` 58, `dc_level` 100, `dc_predelay` 35, `dc_feedback` 0; `output_socket`, a choice of "NORMAL" and "LINE OUT". Both effects start off. Their knobs start on two sounds of Roland's own: A-8-4 and A-8-5.
- `masterGain()` and `kMasterUnity` go away. MASTER VOLUME goes into the rack's knobs. `volts / kVoltsAtFullScale` and the ceiling stay, for each side.
- A mono output gets `(left + right) / 2`. `getTailLengthSeconds()`: with the delay on, `D.TIME × (1 + 60 / loss per repeat in dB)`, 20 s at most, plus 0.1 s; otherwise 0.1 s.

The panel stays the simple one until stage 4 and grows to 1100 x 598:

```
RACK EIGHT          [ Digital Chorus  ]   1  2  3  4  5  6  7  8      POWER
                    [ * 2 3 * * 6 * 8 ]
INPUT 1|2   INPUT LEVEL ----|----   meter                             MUTED
 1 DYNAMIC FILTER          2 COMPRESSOR     3 OVER DRIVE
 4 DISTORTION      5 PHASER                 6 EQUALIZER               MASTER VOLUME
 7 DIGITAL DELAY           8 DIGITAL CHORUS                           OUTPUT
   E.LEVEL D.TIME F.BACK     RATE DEPTH E.LEVEL PRE DELAY F.BACK      NORMAL / LINE OUT
```

The spec puts the output switch on the strip. Until stage 4 it sits under MASTER VOLUME, where there is room.

- [ ] **Step 1: Write the failing tests:** `"a mono track gets half of each side"`; `"chorus is stereo on a stereo track"`; `"a song made with 0.2.1 opens unchanged"` (its state kept as text; delay and chorus off, NORMAL; level at MASTER VOLUME 50, 70 and 100 within 0.5 dB of `volume / 70`); `"POWER off and on brings back no old echo"`; `"tells the host how long the echoes last"`; `"D.TIME shows milliseconds and can be typed"`; `"OUTPUT chooses the socket"`. `"keys 7 and 8 do nothing yet"` is replaced by `"each key switches its own effect"` over all eight, and the tests for size, names, clicks and every knob run over the new controls.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement.** Two more rows in `sections()`; the value box under D.TIME is 64 wide, for "1000 ms".
- [ ] **Step 4: Run** the whole suite. Expected: pass. Render the panel at 1x and 2x, look at it, and compare it with the owner's photos.
- [ ] **Step 5: Commit** `feat: all eight effects and both outputs on the panel`

### Task 8: Load, builds and handover

**Files:** Modify `tools/bench.cpp`, `.github/workflows/apps.yml`, `VERSION.txt` (0.3.0), `README.md`, `docs/TRYING-IT.md`, the spec (misprints and settled estimates), `tests/PlayingTests.cpp`, `engine/Netlist.cpp:71` (outdated comment). Create `docs/STAGE-3-DECISIONS.md`.

- [ ] **Step 1: "sounds the same at any buffer size"** with all eight effects on, instead of the overdrive alone. Expected: pass; if not, fix what it finds.
- [ ] **Step 2: Bench rows:** delay alone, chorus alone, all eight with hard strumming, all eight at INPUT LEVEL +24, silence after playing, and four of Roland's factory sounds whole: A-1-1, A-1-5, A-3-5 and A-8-5.
- [ ] **Step 3: Run** `build/bench`. Expected: no unsolved samples, silence no dearer than playing, every worst block under 100%, all eight near 34% on average. Write all figures down, also those that miss.
- [ ] **Step 4: Memory-checked build:** the whole suite with `-fsanitize=address,undefined`, in the background. Expected: all pass.
- [ ] **Step 5: pluginval** at strictness 7. Expected: `SUCCESS`.
- [ ] **Step 6: Push, and wait for the GitHub checks** on Linux, Mac and Windows. Expected: green. Copy the Mac and Windows load figures into `STAGE-3-DECISIONS.md`.
- [ ] **Step 7: Guide.** In plain words: what is new, Roland's own settings to try for echo, chorus, vibrato and flange, NORMAL against LINE OUT and which one suits headphones, that D.TIME goes silent for a moment as on the rack, the load to expect, and the three chorus knobs that are guesses and need the owner's ear.
- [ ] **Step 8: Commit** `docs: how to try the whole chain`

## Final checks

Run: `python3 tools/make_reference.py --check` Expected: every line `ok`.
Run: `ctest --test-dir build -j4` Expected: 100% passed.
Run: `git grep -il "roland\|gp-8" -- plugin` Expected: only comments and tests, nothing a user can see.

Then one fresh reviewer reads the whole branch, with the Review Focus list above.
