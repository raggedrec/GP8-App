# Stage 1: Playable Overdrive, Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A desktop app and plugin you can play a guitar through, containing the rack's input amp and both of its overdrive circuits, on a simple version of the panel.

**Architecture:** Each circuit is one plain-text file. The app solves those files live, and ngspice solves the same files as the stand-in unit, so the two can never drift apart. A small engine with no JUCE in it does the solving; `unit/` turns knob positions into the rack's own control voltages and chains the circuits; `plugin/` is the JUCE app, plugin and panel.

**Tech Stack:** C++20, CMake 3.22+, JUCE 9.0.7, Catch2 3.16.1, ngspice 42 and Python 3 (checks only), pluginval 1.0.4, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-24-gp8-digital-unit-design.md`

## Global Constraints

- Formats: Mac (app, AU, VST3) and Windows (app, VST3), from one project.
- Overdrive levels at SEND, 1 kHz sine at -60 dBm in, TONE 50, DRIVE 100: Turbo ON -20 dBm ± 2 dB, Turbo OFF -25 dBm ± 2 dB. 0 dBm = 0.7746 V RMS, so -60 dBm is 1.0954 mV peak.
- Match ngspice within 1 dB from 40 Hz to 12 kHz, and within 2 dB on the first five harmonics, at low, middle and high settings.
- All eight effects at 48 kHz with a 128-sample buffer: under 25% of one core on a current laptop, and under 3 ms added delay. Do not swap in a simplified effect without asking the owner.
- The app starts muted. Output is limited to a safe ceiling.
- No Roland name, logo or stripe anywhere a user can see, and "GP-8" is not the product name. Name and logo live in one place. Working title: **Rack Eight**.
- Roland's documents are linked, never stored in the repository.
- Unknowns sit in one settings file: `unit/UnitSettings.h`.
- No memory allocation, locks or file access on the audio thread. No `-ffast-math`: it breaks the checks for invalid samples.
- Nothing here talks to a real GP-8.

## Review Focus

Things a player will hit that the spec implies but does not spell out, most likely first. Each has a test in the task named.

1. Turning a knob, TURBO or the effect on or off while a note rings: no click. (Task 6)
2. An interface at 44.1, 96 or 192 kHz, or a host that sends odd or changing buffer sizes: same tone, no crash. (Task 6)
3. A cable plugged in live, or a broken plugin upstream sending invalid samples: sound recovers by itself and is never stuck silent or roaring. (Task 6)
4. A guitar on a mono or a stereo track: heard from both speakers. (Task 8)
5. Minutes of silence, then a note: computer load does not climb, and the note sounds normal. (Task 7)

## What planning already settled

These were checked against the service notes, the datasheets and ngspice. Do not reopen them without new evidence.

- **Every part value below was read twice**, separately, and both readings agree.
- **Solving method:** treat each capacitor with the trapezoidal rule, remove the purely linear nodes ahead of time, then solve only the transistor and diode nodes with Newton's method, starting from the previous sample. A throwaway version matched ngspice within 0.3 dB on quiet and loud signals, averaging 2.0 to 2.5 passes per sample.
- **Oversampling: 4x at 44.1/48 kHz.** False tones on a hard-driven 3.5 kHz note measured -16 dB with none, -33 dB at 2x, -43 dB at 4x and -55 dB at 8x.
- **Expected load:** the crude version used about 26% of one 2.1 GHz server core. Task 7 has the target and the steps to reach it.
- **M5241L tone chip:** Mitsubishi's datasheet fits `gain = 1 / (1 + exp(-Vc / 25.85 mV))` on current, within 0.2 dB down to -40 dB. It does not invert. It overloads at about 315 µA.
- **RD4.7ES zeners are soft.** NEC's curve gives 1.77 V at 1 µA, 2.54 V at 10 µA, 3.41 V at 100 µA and 4.29 V at 1 mA. Do not replace this with a hard 4.7 V limit.
- **Control voltages:** TONE runs 0 to 5 V and DRIVE runs 5 to 0 V. Each passes through 4.7K and 4.7 µF first, which is the unit's own knob smoothing.
- **Unity check:** with the effect off, the input amp (x5.545) and SEND divider (x0.1803) cancel to within 0.1 dB, so the unit is as loud as the bare guitar.
- **Open question for stage 2:** on Roland's test square wave our height is right (0.97 V against about 1.0 V drawn), but our flat tops sag about 10% where the hand-drawn picture shows about 30%. The bypassed effects after the overdrive add coupling capacitors that stage 1 leaves out, which may explain it.

## File Structure

| Path | Responsibility |
|---|---|
| `CMakeLists.txt`, `cmake/Dependencies.cmake`, `VERSION` | Build, pinned downloads, version number |
| `circuits/*.cir`, `circuits/models.lib` | The circuits. The only place part values live |
| `circuits/READING.md` | Every part: value, service-notes page, both readings |
| `engine/Netlist.h/.cpp` | Reads circuit text into elements |
| `engine/Devices.h` | Current and slope equations for JFET, PNP, diode/zener, M5241L |
| `engine/Solver.h/.cpp` | Solves one circuit, sample by sample |
| `unit/UnitSettings.h` | Every estimate and trimmer value, each with its source |
| `unit/Controls.h/.cpp` | Knob position to control voltage to circuit value |
| `unit/OverdriveUnit.h/.cpp` | Input amp, overdrive, tone, SEND; switching; oversampling |
| `plugin/Branding.h` | Name, subtitle, identifiers. The one place to rename |
| `plugin/PluginProcessor.h/.cpp` | Audio in and out, parameters, saved state |
| `plugin/RackEditor.h/.cpp`, `plugin/DotMatrix.h/.cpp` | The panel, and its red display |
| `tools/make_reference.py` | Runs ngspice, checks Roland's numbers, writes the reference file |
| `tools/bench.cpp` | Prints computer load |
| `tests/*.cpp`, `tests/reference/overdrive.csv` | Tests and ngspice results |
| `.github/workflows/checks.yml`, `apps.yml` | Checks on every push; Mac and Windows builds when `VERSION` changes |
| `docs/TRYING-STAGE-1.md` | How the owner opens and plays it |

---

### Task 1: Circuit files and the reader

**Files:**
- Create: `CMakeLists.txt`, `cmake/Dependencies.cmake`, `VERSION` (`0.1.0`), `.gitignore` (`build/`), all of `circuits/`, `engine/Netlist.h`, `engine/Netlist.cpp`
- Test: `tests/NetlistTests.cpp`

**Interfaces:**
- Produces:
```cpp
namespace engine {
struct NetlistError : std::runtime_error { int line; NetlistError(int line, const std::string& what); };
struct Value { double number; int param = -1; };            // param >= 0: use params[param]
struct Param { std::string name; double value; };
struct Model { std::string name, type; std::map<std::string, double> values; };  // keys lower case
struct Element { char kind; std::string name; std::vector<int> nodes; Value value; int model = -1; };
struct Netlist { std::vector<std::string> nodes;            // nodes[0] is "0" (ground)
                 std::vector<Param> params; std::vector<Model> models; std::vector<Element> elements;
                 int node(std::string_view name) const; };  // throws std::out_of_range
double parseValue(std::string_view text);
Netlist parseNetlist(std::string_view circuit, std::string_view models);
}
```
- Produces: generated header `CircuitText.h` with `inline constexpr std::string_view` constants `circuits::kModels`, `kInputAmp`, `kOverdriveTurboOn`, `kOverdriveTurboOff`, `kOverdriveTone`, `kSend`, built by CMake from the files so app and ngspice read identical text.
- Conventions: every circuit has nodes `in` and `out`. Kinds: `R C V J Q D E X`. `V` always goes to ground. `E name out 0 p n gain` is an op-amp. `X name in out vca vc=…` is one half of an M5241L.

- [ ] **Step 1: Create the circuit files with exactly this content**

`circuits/models.lib`
```spice
.model K184 NJF(VTO=-0.6 BETA=12.5m LAMBDA=3m IS=1e-15)
.model A1335 PNP(IS=1e-14 BF=300 BR=1)
.model RD47 D(IS=1e-14 N=1 BV=4.29 IBV=1m NBV=14.3)
.subckt vca in out PARAMS: vc=0
Vs in s 0
Rs s 0 50
Bo 0 out I={1/(1+exp(-vc/0.02585))}*max(-315u,min(315u,i(Vs)))
.ends
```

`circuits/input_amp.cir`
```spice
R51 in a1 10k
C40 a1 p 0.047u
R48 p 0 1meg
E4b out 0 p n 1e5
R50 out n 100k
C37 out n 10p
R49 n a2 22k
C34 a2 0 1u
```

`circuits/overdrive_turbo_on.cir`
```spice
.param drive_ohms=351k
V56 p56 0 5.6
V26 p26 0 2.6
C145 in q1 1u
R299 q1 0 1.2meg
RQ26 q1 b 60
C149 b x9 0.018u
R307 x9 0 100k
R306 b n1 10k
R305 n1 0 2.2k
C148 n1 g28 0.018u
R304 g28 p26 100k
R142 p56 d28 2.2k
J28 d28 g28 s1 K184
J27 p56 g27 s1 K184
R303 s1 0 4.7k
Q16 o1 d28 p56 A1335
R145 o1 0 2.2k
R302 o1 g27 330k
RPC2 o1 g27 {drive_ohms}
C147 o1 g27 100p
R301 g27 x1 4.7k
C146 x1 0 0.1u
C82 o1 n2 0.022u
R144 n2 0 100k
R143 n2 n3 10k
C81 n3 0 0.0068u
C83 n3 g17 0.018u
R146 g17 p26 100k
R153 p56 d17 2.2k
J17 d17 g17 s2 K184
J18 p56 g18 s2 K184
R147 s2 0 4.7k
Q20 o2 d17 p56 A1335
R311 o2 0 2.2k
R148 o2 g18 270k
C84 o2 g18 100p
R149 g18 x2 4.7k
C85 x2 0 0.15u
R152 o2 n4 10k
C87 n4 n5 0.01u
R151 n5 0 4.7k
C86 n4 n6 1u
R150 n6 0 1meg
RQ19 n6 t 60
R154 t 0 1meg
C88 t out 0.018u
R155 out 0 1meg
```

`circuits/overdrive_turbo_off.cir`
```spice
.param drive_ohms=1265k zener_farads=150p
VP p15 0 15
VM m15 0 -15
C145 in q1 1u
R299 q1 0 1.2meg
RQ26 q1 b 60
R306 b n1 10k
R305 n1 0 2.2k
C149 b g29 0.018u
R307 g29 0 100k
R300 p15 d29 2.2k
J29 d29 g29 s3 K184
J30 p15 g30 s3 K184
R310 s3 m15 27k
Q31 o3 d29 p15 A1335
R308 o3 g30 330k
RPC3 o3 g30 {drive_ohms}
C150 o3 g30 47p
D36 g30 zz RD47
D37 o3 zz RD47
R309 g30 x3 1k
C151 x3 0 0.22u
R318 o3 o3b 470
R319 o3b m15 2.7k
R320 o3b n7 10k
C152 n7 0 0.022u
C155 n7 n8 0.047u
R324 n8 0 1meg
RQ33 n8 t 60
R154 t 0 1meg
C88 t out 0.018u
R155 out 0 1meg
CD36 g30 zz {zener_farads}
CD37 o3 zz {zener_farads}
```

`circuits/overdrive_tone.cir`
```spice
.param treble_vc=-0.0523
VP p15 0 15
VM m15 0 -15
R174 p15 bias 120k
R164 bias m15 100k
R166 bias i1 100k
R162 bias i2 100k
C92 in h1 0.033u
R159 h1 i1 4.7k
C91 in l1 10u
R161 l1 l2 6.8k
C90 l2 0 0.047u
R160 l2 i2 6.8k
X1 i1 c1 vca vc={treble_vc}
R158 c1 i2 10k
X2 i2 c2 vca vc=0.0534
R163 c2 0 15k
C93 c2 m1 0.047u
R323 m1 0 1meg
RQ34 m1 m2 60
R156 m2 0 1meg
C89 m2 out 1u
R157 out 0 1meg
```

`circuits/send.cir`
```spice
C8 in s1 10u
R6 s1 out 1k
R5 out 0 220
```

- [ ] **Step 2: Write `circuits/READING.md`**

A table with one row per part in the five circuits: part, value, service-notes page (input amp and overdrive: 12; SEND: 15), first reading, second reading. Both readings equal the values above. State that `RQ26`, `RQ19`, `RQ33` and `RQ34` are the JFET switches in their "on" state, that `RPC2`/`RPC3` are the light-controlled resistors, and that `RD47`'s figures come from NEC data sheet D13935EJ6V0DS00, figure 1. Link the service notes.

- [ ] **Step 3: Write the failing tests**

```cpp
TEST_CASE("reads SPICE values") {
    CHECK(engine::parseValue("0.018u") == Approx(1.8e-8));
    CHECK(engine::parseValue("1.2meg") == Approx(1.2e6));
    CHECK(engine::parseValue("12.5m") == Approx(0.0125));
    CHECK(engine::parseValue("100P") == Approx(1e-10));
    CHECK(engine::parseValue("470") == Approx(470.0));
}
TEST_CASE("reads both overdrive circuits completely") {
    auto count = [](const engine::Netlist& n, char k) {
        return std::count_if(n.elements.begin(), n.elements.end(), [k](auto& e) { return e.kind == k; }); };
    auto on = engine::parseNetlist(circuits::kOverdriveTurboOn, circuits::kModels);
    CHECK(count(on, 'R') == 26); CHECK(count(on, 'C') == 13); CHECK(count(on, 'J') == 4); CHECK(count(on, 'Q') == 2);
    CHECK(on.params.at(0).name == "drive_ohms");
    auto off = engine::parseNetlist(circuits::kOverdriveTurboOff, circuits::kModels);
    CHECK(count(off, 'R') == 17); CHECK(count(off, 'C') == 9); CHECK(count(off, 'D') == 2);
    CHECK(off.params.size() == 2);
}
TEST_CASE("says which line is wrong") {
    try { engine::parseNetlist("R1 in out 1k\nZ9 in out 5\n", ""); FAIL("accepted an unknown part"); }
    catch (const engine::NetlistError& e) { CHECK(e.line == 2); }
    CHECK_THROWS_AS(engine::parseNetlist("R1 in out 1q\n", ""), engine::NetlistError);
    CHECK_THROWS_AS(engine::parseNetlist("J1 a b c NOPE\n", ""), engine::NetlistError);
}
```

- [ ] **Step 4: Run and see them fail**

Run: `cmake -S . -B build -G Ninja -DBUILD_PLUGIN=OFF && cmake --build build && ctest --test-dir build --output-on-failure`
Expected: the build fails because `engine::parseNetlist` is not defined.

- [ ] **Step 5: Implement `parseValue` and `parseNetlist`**

`BUILD_PLUGIN` (default ON) controls whether `plugin/` is built, so engine work needs no window libraries. Catch2 comes from `FetchContent` at tag `v3.16.1`. Skip the `.subckt … .ends` block in `models.lib`; the engine has its own `vca`.

- [ ] **Step 6: Run the tests.** Same command. Expected: all pass.

- [ ] **Step 7: Commit** `add overdrive circuits and the circuit reader`

---

### Task 2: The stand-in unit

**Files:**
- Create: `tools/make_reference.py`, `tests/reference/overdrive.csv`

**Interfaces:**
- Consumes: the circuit files.
- Produces: `overdrive.csv` with header `turbo,tone,drive,freq_hz,input_vpeak,h1,h2,h3,h4,h5`. Harmonics are dB relative to 1 V peak at SEND. Harmonics above 20 kHz are written as `nan`.

- [ ] **Step 1: Write the script with two commands**

`--check` runs the full chain in ngspice and fails unless all of these hold. `--write` regenerates the CSV.

| Check | Expected from ngspice |
|---|---|
| Turbo ON, 1 kHz, 1.0954 mV peak, TONE 50, DRIVE 100 | -20.0 dBm ± 0.3 |
| Turbo OFF, same | -25.0 dBm ± 0.3 |
| Turbo ON, 200 Hz square, ±60 mV, TONE 50, DRIVE 100 | +0.50 V and -0.47 V, each ± 0.03 |

The chain is `input_amp`, then `overdrive_turbo_on` or `_off`, then `overdrive_tone`, then `send`, joined by ideal followers (`E`, gain 1). That is exact, because each join is an op-amp output. Prefix each circuit's node names so they do not collide. Turn knobs into `drive_ohms` and `treble_vc` with the formulas in Task 5. Measure after 0.2 s of settling, over 10 whole cycles, with at least 100 points per cycle and `reltol=1e-4`. ngspice 42's `wrdata` writes to the exact filename given, with no extension added.

The CSV covers both circuits; (TONE, DRIVE) of (0, 0), (50, 50) and (100, 100); 40, 82, 200, 1000, 3000, 6000 and 12000 Hz; and 1.0954 mV, 30 mV and 300 mV peak. That is 126 rows. Run one ngspice process per core, so it finishes in about a minute.

- [ ] **Step 2: Run** `python3 tools/make_reference.py --check`
Expected: three lines, each ending `ok`, and exit code 0.

- [ ] **Step 3: Prove the check can fail.** Change `R301` to `47k` in `overdrive_turbo_on.cir`, run `--check`, and see the Turbo ON line fail. Restore it.

- [ ] **Step 4: Run** `python3 tools/make_reference.py --write && wc -l tests/reference/overdrive.csv`. Expected: `127`.

- [ ] **Step 5: Commit** `add ngspice stand-in and Roland level checks`

---

### Task 3: Solver, capacitors and op-amps

**Files:**
- Create: `engine/Solver.h`, `engine/Solver.cpp`, `tests/Signals.h`
- Test: `tests/LinearSolverTests.cpp`

**Interfaces:**
- Consumes: `engine::Netlist`.
- Produces:
```cpp
namespace engine {
class Solver {
public:
    explicit Solver(Netlist netlist);
    void prepare(double sampleRate);                 // allocates here only; ends with reset()
    void reset() noexcept;                           // settled state for 0 V input
    int param(std::string_view name) const;          // throws std::out_of_range
    void setParam(int index, double value) noexcept; // cheap enough to call every 16 samples
    double process(double inputVolts) noexcept;      // returns the voltage at "out"
    double nodeVoltage(std::string_view name) const; // for tests
    struct Stats { std::uint64_t samples = 0, passes = 0, unsolved = 0; };
    Stats stats() const noexcept;
};
}
```
- Produces, in `tests/Signals.h`: `double gainDb(engine::Solver&, double sampleRate, double hz, double peak)`, measured over whole cycles after 0.3 s; `std::array<double,5> harmonicsDb(const std::vector<double>&, double sampleRate, double hz)`; `double rms(const std::vector<double>&)`, with any constant offset removed.

- [ ] **Step 1: Write the failing tests** (sample rate 192000)

```cpp
TEST_CASE("two capacitors that affect each other") {   // catches updating one before reading the other
    Solver s(parseNetlist("C1 in a 0.022u\nR1 a 0 100k\nR2 a out 10k\nC2 out 0 0.0068u\n", ""));
    s.prepare(192000);
    CHECK(gainDb(s, 192000, 100, 1.0)  == Approx(-3.54).margin(0.03));
    CHECK(gainDb(s, 192000, 1000, 1.0) == Approx(-2.84).margin(0.03));
    CHECK(gainDb(s, 192000, 5000, 1.0) == Approx(-7.99).margin(0.05));
}
TEST_CASE("input amp and SEND divider cancel out") {
    // input_amp: +14.77 dB at 100 Hz, +14.79 at 1 kHz. send: -14.95 at 100 Hz, -14.88 at 1 kHz.
    // Each within 0.05 dB. Their sum at 1 kHz is -0.09 dB, within 0.05.
}
```

- [ ] **Step 2: Run them.** Expected: build fails, `Solver` is not defined.

- [ ] **Step 3: Implement the linear half**

Build the node equations with each capacitor as conductance `2C/T` plus a history current. `V` nodes are known voltages. Split the remaining nodes into **kept** nodes (touching a `J`, `Q`, `D` or `X`, or a resistor whose value is a param) and **removed** nodes, and eliminate the removed ones once in `prepare`. Because both ends of every param resistor are kept, `setParam` only adds to a few matrix entries and never repeats the elimination. In `process`, work out every capacitor's new voltage before updating any capacitor's history. `reset` solves with capacitors open.

- [ ] **Step 4: Run them.** Expected: pass.

- [ ] **Step 5: Commit** `add solver for resistors, capacitors and op-amps`

---

### Task 4: Solver, transistors, zeners and the tone chip

**Files:**
- Create: `engine/Devices.h`
- Modify: `engine/Solver.cpp`
- Test: `tests/DeviceSolverTests.cpp`

**Interfaces:**
- Consumes: `Solver`, `Model::values`.
- Produces: no new public names. `Solver` now accepts all eight kinds.

- [ ] **Step 1: Write the failing tests** (sample rate 192000; expected values are from ngspice)

| Test | Circuit and settings | Expected |
|---|---|---|
| resting voltages, Turbo ON | `drive_ohms` 351k | `o1` 2.610, `o2` 2.610, `d28` 4.940, `s1` 3.045, each ± 0.005 V |
| resting voltages, Turbo OFF | `drive_ohms` 1265k | `o3` -0.024 ± 0.005, `d29` 14.305 ± 0.01, `s3` 0.440 ± 0.005 V |
| quiet gain, Turbo ON | 0.1 mV peak at 100, 1000, 5000 Hz | 21.54, 43.36, 30.35 dB, each ± 0.2 |
| quiet gain, Turbo OFF | same | 26.61, 38.39, 25.23 dB, each ± 0.2 |
| tone chip, middle | `treble_vc` -0.0523 | -0.69, -3.22, -9.01 dB, each ± 0.1 |
| tone chip, full | `treble_vc` 0.0207 | -0.52, 3.19, 5.15 dB, each ± 0.1 |
| zener curve | `D1 0 in RD47` with 1k in series, driven to give 10 µA, 100 µA, 1 mA | 2.59, 3.44, 4.29 V, each ± 0.03 |
| never gives up | both circuits, 10 V peak at 110 Hz for 3 s | `stats().unsolved == 0`, every output finite and under 20 V |

- [ ] **Step 2: Run them.** Expected: fail with `NetlistError` or "unsupported part".

- [ ] **Step 3: Implement**

Equations, matching ngspice level 1:
- **JFET:** with `o = Vgs - VTO`: off when `o <= 0`; `BETA·o²·(1 + LAMBDA·Vds)` when `Vds >= o`; otherwise `BETA·Vds·(2o - Vds)·(1 + LAMBDA·Vds)`. Swap drain and source when `Vds < 0`. Include both gate diodes, because they conduct on hard playing.
- **PNP:** Ebers-Moll with `IS`, `BF`, `BR`.
- **Diode:** forward `IS·(exp(V/(N·Vt)) - 1)`, plus breakdown `-IBV·exp((-V - BV)/(NBV·Vt))`. `Vt` is 25.85 mV.
- **M5241L:** `in` is 50 Ω to ground. Current `clamp(Vin/50, ±315 µA) / (1 + exp(-vc/0.02585))` flows into `out`.

Newton rules: start from the previous sample. Continue each exponential as a straight line above 34 slope-voltages, so it cannot overflow. Move no node more than 0.3 V per pass. Stop when the largest move is under 10 µV, or after 60 passes; if it stops at 60, keep the previous sample's voltages and add one to `unsolved`. For `reset`, find the resting state by adding a conductance to ground on every kept node and lowering it from 10 mS to zero in decades.

- [ ] **Step 4: Run them.** Expected: pass.

- [ ] **Step 5: Commit** `add transistor, zener and M5241L models`

---

### Task 5: Knobs to control voltages

**Files:**
- Create: `unit/UnitSettings.h`, `unit/Controls.h`, `unit/Controls.cpp`
- Test: `tests/ControlsTests.cpp`

**Interfaces:**
- Produces:
```cpp
namespace unit {
double toneVolts(double tone0to100);                      // 0 -> 0 V, 100 -> 5 V
double driveVolts(double drive0to100);                    // 0 -> 5 V, 100 -> 0 V
double trebleControlVolts(double toneVolts);              // value for treble_vc
double driveOhms(double driveVolts, double trimAmps);     // value for drive_ohms
class KnobFilter { public: void prepare(double updatesPerSecond, double seconds);
                   void snapTo(double volts); double next(double targetVolts); };
}
```
- Produces, in `UnitSettings.h`, one commented constant per line stating its source and whether it is measured, published or an estimate: `kTurboOnTrimAmps = 14.7e-6`, `kTurboOffTrimAmps = 3.55e-6`, `kOptoOhms = 20e3`, `kOptoAtAmps = 355e-6`, `kOptoSlope = 0.9`, `kOptoMaxOhms = 5e6`, `kToneKnobSeconds = 0.0221`, `kDriveKnobSeconds = 0.0074`, `kSwitchSeconds = 0.010`, `kVoltsAtFullScale = 4.36`, `kMasterUnity = 70.0`, `kCeiling = 0.891`.

- [ ] **Step 1: Write the failing tests**

```cpp
CHECK(trebleControlVolts(toneVolts(0))   == Approx(-0.1253).margin(2e-4));
CHECK(trebleControlVolts(toneVolts(50))  == Approx(-0.0523).margin(2e-4));
CHECK(trebleControlVolts(toneVolts(100)) == Approx( 0.0207).margin(2e-4));
CHECK(driveOhms(driveVolts(100), kTurboOnTrimAmps)  == Approx(351e3).epsilon(0.01));
CHECK(driveOhms(driveVolts(100), kTurboOffTrimAmps) == Approx(1265e3).epsilon(0.01));
CHECK(driveOhms(driveVolts(0), kTurboOnTrimAmps)    == Approx(19.3e3).epsilon(0.01));
// More DRIVE always means more resistance, checked at every whole number from 0 to 100.
// KnobFilter reaches 63.2% (within 1%) of a step after its time constant.
```

- [ ] **Step 2: Run them.** Expected: build fails, functions not defined.

- [ ] **Step 3: Implement**

`trebleControlVolts` is pin 6 minus pin 3 of IC52: `(15/470k + V/154.7k) / (1/470k + 1/154.7k + 1/4.7k) - 15·1.5/83.5`. The 154.7K is R171 plus the 4.7K in the control line. LED current is `trimAmps + driveVolts / 7050 / 2`, because the 4.7K line feeds R314 and R317 in parallel. `driveOhms` is `kOptoOhms · (amps / kOptoAtAmps)^-kOptoSlope`, capped at `kOptoMaxOhms`.

- [ ] **Step 4: Run them.** Expected: pass.

- [ ] **Step 5: Commit** `add knob control voltages and settings file`

---

### Task 6: The overdrive unit

**Files:**
- Create: `unit/OverdriveUnit.h`, `unit/OverdriveUnit.cpp`
- Test: `tests/RolandTests.cpp`, `tests/ReferenceTests.cpp`, `tests/PlayingTests.cpp`

**Interfaces:**
- Consumes: `engine::Solver`, `circuits::*`, everything from Task 5, `tests/reference/overdrive.csv`.
- Produces:
```cpp
namespace unit {
struct OverdriveKnobs { bool on = true; double tone = 50, drive = 50; bool turbo = false; };
class OverdriveUnit {
public:
    void prepare(double sampleRate, int maxBlock);
    void reset() noexcept;
    void setKnobs(const OverdriveKnobs&) noexcept;       // glides; the first call after prepare/reset snaps
    void process(float* volts, int count) noexcept;      // input-jack volts in, SEND volts out, in place
    int latencySamples() const noexcept;
};
}
```

- [ ] **Step 1: Write Roland's tests** (48 kHz)

```cpp
// dBm of a 1 kHz, 1.0954 mV peak sine, TONE 50, DRIVE 100, after 0.5 s
CHECK(level({true, 50, 100, true})  == Approx(-20.0).margin(2.0));   // Roland
CHECK(level({true, 50, 100, false}) == Approx(-25.0).margin(2.0));   // Roland
CHECK(level({true, 50, 100, true})  == Approx(-20.0).margin(0.5));   // our trimmer setting
CHECK(level({true, 50, 100, false}) == Approx(-25.0).margin(0.5));
CHECK(level({false, 50, 100, true}) == Approx(-60.0).margin(0.15));  // off = as loud as the guitar

// 200 Hz square, +/-60 mV, TONE 50, DRIVE 100, Turbo ON, one settled cycle:
CHECK(top - bottom == Approx(1.0).margin(0.15));                     // height on Roland's drawing
CHECK(std::abs(top + bottom) < 0.08);                                // "balanced"
CHECK(endOfTop < 0.95 * top);                                        // tops sag, as drawn
```

- [ ] **Step 2: Write the reference test**

For all 126 CSV rows: `h1` within 1 dB. Harmonics 2 to 5 within 2 dB when they are at or below 12 kHz and within 60 dB of the fundamental; skip the others. On failure, print the row and both numbers.

- [ ] **Step 3: Write the playing tests**

| Test | Assertion |
|---|---|
| no clicks (Review Focus 1) | During a 200 Hz, 0.1 V sine, change `turbo`, then `on`, then DRIVE 0 to 100, then TONE 0 to 100. In the 100 ms after each change, the largest step between neighbouring samples is at most 1.5 times the largest step in the steady sound before or after |
| any sample rate (2) | At 44100, 48000, 88200, 96000, 176400 and 192000 Hz, the Turbo ON level is -20 ± 0.5 dBm |
| any buffer size (2) | After `prepare(48000, 128)`, processing the same second of signal in blocks of 1, 37, 128 and 1000 gives identical output within 1e-6 V |
| recovers from bad input (3) | After 10 ms of NaN, then of infinity, then of ±50 V square wave, output is always finite, and within 0.5 s of normal playing the level is back within 0.5 dB |
| false tones | 3517 Hz at 0.15 V, DRIVE 100, Turbo ON: total energy between harmonics, 30 Hz to 20 kHz, is at least 40 dB below the fundamental |
| delay | `latencySamples() / 48000.0 < 0.003` |

- [ ] **Step 4: Run them.** Expected: build fails, `OverdriveUnit` not defined.

- [ ] **Step 5: Implement**

- Signal path: `input_amp`, 4x up, Turbo ON or OFF circuit, `overdrive_tone`, 4x down, `send`. Use 4x up to 50 kHz, 2x up to 100 kHz, 1x above.
- Use `juce::dsp::Oversampling` with the polyphase IIR half-band filter, maximum quality, whole-sample latency. `juce_dsp` needs no window libraries, so tests stay light.
- Solve only the selected overdrive circuit. On a TURBO change, `reset()` the other one, start it, and crossfade over `kSwitchSeconds`; then stop the old one. Effect on or off crossfades the same way against the input-amp signal, which passes through the same oversampling so the timing lines up.
- Update knobs every 16 host samples through `KnobFilter`, counted across calls so buffer size cannot change the sound.
- Replace non-finite input with 0 and limit input to ±10 V. If a solver ever returns a non-finite value, `reset()` it and output 0 for that sample.

- [ ] **Step 6: Run them.** Expected: all pass. If a reference row fails, find the cause. Do not widen the tolerances.

- [ ] **Step 7: Commit** `add overdrive unit checked against Roland and ngspice`

---

### Task 7: Computer load

**Files:**
- Create: `tools/bench.cpp`
- Modify: `engine/Solver.cpp` if needed

**Interfaces:**
- Consumes: `OverdriveUnit`.
- Produces: `bench` prints one line per case, `name  percent-of-one-core`, at 48 kHz in 128-sample blocks. It exits 1 with `--max P` if any case exceeds P.

- [ ] **Step 1: Write the bench.** Cases, 10 s of audio each, best of 3 runs: Turbo ON loud (0.3 V, 110 Hz, DRIVE 100), Turbo OFF loud, effect off, and **silence after a loud note** (Review Focus 5).

- [ ] **Step 2: Run** `./build/bench`. Record the four numbers in the commit message.

- [ ] **Step 3: Bring it down if needed**

Target: **8% or less** for Turbo ON loud on GitHub's Apple-silicon runner, the nearest thing available to a current laptop. In this development container, use 15% as a guide. Silence must cost no more than 1.2 times the loud case. Apply in order and re-measure after each: solve the two overdrive stages as linked 5x5 blocks instead of one 10x10; skip matrix entries that are always zero; skip gate-diode exponentials while reverse-biased; flush denormals during `process`. After each change, rerun all tests. Do not change oversampling or part models to save time. If the target is still missed, stop optimizing and report the number to the owner in Task 10.

- [ ] **Step 4: Commit** `measure and reduce solver load`

---

### Task 8: App and plugin

**Files:**
- Create: `plugin/Branding.h`, `plugin/PluginProcessor.h`, `plugin/PluginProcessor.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/ProcessorTests.cpp`

**Interfaces:**
- Consumes: `OverdriveUnit`, `UnitSettings.h`.
- Produces: `class RackProcessor : public juce::AudioProcessor` with public `juce::AudioProcessorValueTreeState params;` and `float inputPeakDb() const noexcept;` (0 dB is full scale, falls 20 dB per second). `Branding.h` holds `kProductName "Rack Eight"`, `kSubtitle "GUITAR EFFECTS PROCESSOR"` and the identifiers; CMake reads the name from the same file.

| Parameter ID | Label | Range | Start |
|---|---|---|---|
| `power` | POWER | off, on | on |
| `input_level` | INPUT LEVEL | -24 to +24 dB | 0 |
| `od_on` | OVERDRIVE | off, on | on |
| `od_tone` | TONE | 0 to 100, whole numbers | 50 |
| `od_drive` | DRIVE | 0 to 100, whole numbers | 50 |
| `od_turbo` | TURBO | OFF, ON | OFF |
| `master_volume` | MASTER VOLUME | 0 to 100, whole numbers | 70 |

- [ ] **Step 1: Write the failing tests**

| Test | Assertion |
|---|---|
| both speakers (Review Focus 4) | Mono in to stereo out, and stereo in to stereo out with signal on the left only: both outputs are equal and not silent. Mono to mono works. Any other layout is refused |
| as loud as the guitar | `od_on` off, master 70: 1 kHz at -20 dBFS comes out at -20 ± 0.2 dBFS |
| POWER off is a true bypass | Output equals input delayed by `getLatencySamples()`, within 1e-4, and no click on switching (same rule as Task 6) |
| safe ceiling | With `input_level` +24, master 100 and full-scale noise, no output sample exceeds 0.891 |
| project reopens the same | Set all seven to non-default values, save state, load into a new processor: all seven match. Loading 100 bytes of garbage changes nothing and does not crash |
| delay is reported | `getLatencySamples()` equals the unit's |

- [ ] **Step 2: Run them.** Expected: build fails, `RackProcessor` not defined.

- [ ] **Step 3: Implement**

- `juce_add_plugin` with `FORMATS Standalone VST3 AU`, category effect, `MICROPHONE_PERMISSION_ENABLED TRUE` with text `Rack Eight needs your guitar input.`, manufacturer code `Rk8a`, plugin code `Rk8p`, bundle ID `com.rackeight.app`. Define `JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`, `JUCE_JACK=0`. JUCE comes from `FetchContent` pinned to commit `ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a` (9.0.7).
- Stereo input uses the left channel. The app asks for a mono input, so the player picks the socket in Audio Settings.
- Volts are `sample × kVoltsAtFullScale × input level`. Output is `volts × (master / kMasterUnity) / kVoltsAtFullScale`, on both channels, then clamped to `kCeiling`. Comment that master volume is a plain gain until stage 3 builds its circuit.

- [ ] **Step 4: Run them.** Expected: pass.

- [ ] **Step 5: Commit** `add app and plugin around the overdrive unit`

---

### Task 9: The simple panel

**Files:**
- Create: `plugin/RackEditor.h`, `plugin/RackEditor.cpp`, `plugin/DotMatrix.h`, `plugin/DotMatrix.cpp`
- Modify: `plugin/PluginProcessor.cpp` (`createEditor`)
- Test: `tests/PanelTests.cpp` (run under `xvfb-run` on Linux)

**Interfaces:**
- Consumes: `RackProcessor`, `Branding.h`.
- Produces: `std::array<std::string, 2> displayLines(bool power, bool overdriveOn);`, `class DotMatrix : public juce::Component { void setLines(std::array<std::string, 2>); }`, `class RackEditor : public juce::AudioProcessorEditor`.

```
+--------------------------------------------------------------------------------+
| o  RACK EIGHT               +------------------+                            o  |
|    GUITAR EFFECTS PROCESSOR | Overdrive        |   [ 3 ]          [POWER]      |
| o                           | * * 3 * * * * *  |   OVER DRIVE                o  |
+--------------------------------------------------------------------------------+
|  INPUT LEVEL --o--  [meter]                                  [ MUTED ]         |
+--------------------------------------------------------------------------------+
|       (TONE)        (DRIVE)        [TURBO off/on]        (MASTER VOLUME)       |
+--------------------------------------------------------------------------------+
```

- [ ] **Step 1: Write the failing tests**

```cpp
CHECK(displayLines(true, true)   == std::array<std::string, 2>{"Overdrive       ", "* * 3 * * * * * "});
CHECK(displayLines(true, false)  == std::array<std::string, 2>{"Overdrive       ", "* * * * * * * * "});
CHECK(displayLines(false, true)  == std::array<std::string, 2>{"                ", "                "});
// Clicking the component with ID "effect3" flips od_on; "power" flips power; "turbo" flips od_turbo.
// Components "tone", "drive", "master" and "input_level" follow their parameters both ways.
// Searching every visible label and tooltip finds no "Roland" and no "GP-8".
// In a plugin host there is no "mute" component.
```

- [ ] **Step 2: Run them.** Expected: build fails, `displayLines` not defined.

- [ ] **Step 3: Implement**

- Window 1100 x 330, scaling from 75% to 200% with fixed proportions.
- Colours: panel `#141414` with fine horizontal brushing, lettering `#E8E6E0`, display background `#1A0505`, lit dots `#FF3B1F`, unlit dots `#3A0C08`, yellow button lights `#FFC400`. Rack screws at the corners. No coloured stripe.
- `DotMatrix` draws 16 x 2 characters of 5 x 7 round dots from a glyph table covering space, `*`, `.`, `-`, 0–9, A–Z and a–z.
- Knobs show their value while turning, accept a typed number on double-click, and return to the start value on alt-click.
- MUTE exists only in the app. It drives `juce::StandalonePluginHolder::getInstance()->getMuteInputValue()`, which is set to true at every launch. It reads `MUTED` in red or `LIVE`. Audio Settings stays reachable from JUCE's own Options button.
- The meter shows `inputPeakDb()` from -60 to 0 dB, and turns red above -3.

- [ ] **Step 4: Run them.** Expected: pass.

- [ ] **Step 5: Look at it.** Run the app under `xvfb`, take a screenshot at 2x, compare it with the sketch and the owner's photos, fix what looks wrong, and send the screenshot to the owner.

- [ ] **Step 6: Commit** `add simple rack panel`

---

### Task 10: Mac and Windows builds, and handing it over

**Files:**
- Create: `.github/workflows/checks.yml`, `.github/workflows/apps.yml`, `docs/TRYING-STAGE-1.md`
- Modify: `README.md`

**Interfaces:**
- Consumes: everything.
- Produces: downloadable `RackEight-mac.zip` and `RackEight-windows.zip` on the run page.

- [ ] **Step 1: `checks.yml`**, on every push, Ubuntu 24.04: install ngspice, ninja, xvfb and JUCE's Linux packages; `python3 tools/make_reference.py --check`; build everything; `xvfb-run ctest`; pluginval 1.0.4 at strictness 5 on the VST3.

- [ ] **Step 2: `apps.yml`**, on pushes that change `VERSION` only, because Mac minutes cost several times more than Linux ones on a private repository. Mac on Apple silicon, universal build for macOS 11 and later, signed ad hoc; Windows x64. On both: `ctest`, `bench` with the numbers in the run summary, and pluginval at strictness 5. On Mac also run `auval -v aufx Rk8p Rk8a`. Upload the zips.

- [ ] **Step 3: Set `VERSION` to `0.1.1`, push, and wait for both workflows.** Expected: all green, two zips attached, load numbers visible. Fix whatever fails.

- [ ] **Step 4: Write `docs/TRYING-STAGE-1.md`** in plain language: where to download it; getting past the unsigned-app warning on Mac (`xattr -dr com.apple.quarantine` on the app and plugins) and Windows (More info, Run anyway); where plugin files go; choosing the audio interface and input socket; a 128-sample buffer; pressing MUTED to go LIVE; using headphones first; setting INPUT LEVEL so hard strums reach about -12 dB. Then three things to listen for: Turbo OFF against ON, DRIVE low against high, and whether TONE's range feels right. State what is an estimate: how DRIVE behaves between 0 and 100, and MASTER VOLUME.

- [ ] **Step 5: Update `README.md`:** what this is, its status, how to build and test. Say it is an independent project, not affiliated with or endorsed by Roland.

- [ ] **Step 6: Commit and push** `build stage 1 for Mac and Windows`

- [ ] **Step 7: Stop.** Give the owner the links, the screenshot, and the measured load on Mac and Windows with what it implies for all eight effects. Do not start stage 2 until they have played it.
