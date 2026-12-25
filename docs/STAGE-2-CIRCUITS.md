# The circuits of the other five analog effects

What the stage 2 circuit files are built from: every part, how the special chips behave, and what a separate circuit
simulator (ngspice) said about each effect before any of it was built. The plan is
[2026-12-25-stage-2-analog-effects.md](superpowers/plans/2026-12-25-stage-2-analog-effects.md).

Read from the [GP-8 Service Notes](https://www.synfo.nl/servicemanuals/Roland/GP-8_SERVICE_NOTES.pdf) (April 1987),
pages 12 and 15. **Every part was read twice, separately, and the two readings do not differ anywhere.** Once a part is
in a circuit file, `circuits/READING.md` is its record and the file is the only place the value is used.

How to read the lists: "→" means in series, "∥" in parallel, `(−)` and `(+)` are op-amp inputs, "gnd" is ground.
Op-amps are µPC4570HA, limited to ±13.5 V. Switches are 2SK184GR transistors, 60 ohm when on. "Conn." is the number of
the control voltage on the board connector. Every control voltage also passes 4.7K and 4.7 µF first (page 10).

## Dynamic Filter (page 12)

**Filter.** In → C58 1u → a. a → R243 4.7K → 45b(−). a → C59 0.0015u → R244 22K → 45b(−). Feedback R109 22K. 45b(+)
gnd. Out is **F**.

- F → C60 10u → R108 10K → 45a(−). R107 10K from LP, R105 22K from q1, feedback R104 10K. Out is **HP**.
- HP → R106 10K → IC46 (M5207L) pin 4. Pin 2 → 47a(−), feedback C61 0.0047u. Out is **BP**.
- BP → R115 10K → IC46 pin 7. Pin 9 → 47b(−), feedback C63 0.0047u. Out is **LP**.
- IC46 control: pins 3 and 8 joined. Pin 1 gnd, 5 −15 V, 10 +15 V, 6 open.
- Q: BP → R252 82K → q1. BP → R253 33K → IC60 (M5241L) pin 2, pin 1 → q1. Bias: R259 120K to +15 V and R255 100K to
  −15 V, then R254 100K → pin 2 and R258 100K → pin 8. Pin 3: R251 82K to +15 V, R246 1.5K gnd, C129 10u. Pin 5:
  R256 1.5K. Pin 6 is **Q** (conn. 6): R267 47K in, R247 4.7K gnd. Pin 7 is **SENS** (conn. 5): R266 47K in, R248 4.7K gnd.

**Envelope.** F → C127 1u → (R250 47K ∥ (C128 0.022u + R249 10K)) → IC60 pin 8. Pin 9 → node with R110 100K gnd,
R245 1M from F, C130 0.1u → R257 150K gnd → 61b follower.

- Full-wave rectifier around 61a and 62a: R262 20K, R263 10K, R111 10K, R260 10K, R261 100K, D22 and D23 1SS133,
  C132 10p. It works out as 62a out = +5 × |61b|.
- 62a → R265 10K → (C131 2.2u gnd) → R264 10K → s → R273 10K → 62b(+), C133 0.22u gnd. C135 10u from s to 62b out.
  62b is a follower. Out is **ENV**.

**Sweep.** DOWN: ENV → R268 2.2K → (D24 1SS188FM, cathode here, anode gnd) → IC64b. UP: ENV → R270 100K → 63a(−),
feedback R269 100K ∥ C134 0.1u, R271 330K from −15 V; out → R275 2.2K → (D25 1SS188FM likewise) → IC64a. IC64 is a 4066
switch, about 100 ohm. The switches' common side → R120 47K → 48a(−).

- **CUTOFF** (conn. 7) → R119 33K → 48a(−). Feedback R118 47K ∥ back-to-back zeners D9, D10 RD2.0ESB2. 48a(+): R124
  120K to +15 V, R122 22K gnd. Out → R117 47K → IC46 pins 3 and 8, R103 22K gnd.
- **UP/DOWN** (conn. 8): 5 V (DOWN) turns on IC64b, 0 V (UP) turns on IC64a.

**Output.** LP → C64 1u → R113 47K → node (C62 0.0047u + R114 10K gnd; R112 1M gnd) → Q10 → common (R123 1M gnd) →
C65 1u → R121 470K gnd → 48b follower. Dry: C66 1u, R116 1M, Q11.

## Compressor (page 12)

**Signal.** In → C69 1u → R125 33K → IC49 (µPC1252H2) pin 1. Pin 8 → 50b(−), feedback R135 4.7K ∥ C73 33p. Out is **CO**.
Pin 2: R129 33K from Q12's source, R126 1K gnd, R127 47 ohm to pin 4. Pins 3 and 6 gnd, pin 5 R128 5.6K to −15 V.

- CO → C137 1u → 65a(+), R617 47K gnd. 65a(−): R281 47K + C138 1u gnd, feedback R282 100K. Out → R289 2.2K →
  back-to-back zeners D30, D28 MTZJ10B gnd → C141 0.047u → R290 1M gnd → Q25 → common (R279 1M gnd) → C140 1u →
  R284 470K gnd → 65b follower. Dry: C139 1u, R283 1M, Q24.

**Level control.** Q12 2SK184GR follower: drain +15 V, source R134 10K to −15 V. Its gate node **G**: R130 1M to
+15 V, C70 2.2u to −15 V, collectors of Q13 and Q14, IC68 pin 1, and D31 1SS133 (anode at G, cathode at 67a out).

- Detector: CO → C72 1u → R133 100K → 50a(−), feedback R132 100K. Out → R131 47K → C71 0.01u → base of Q13 2SC2458GR
  (emitter −15 V; D13 1SS133 with anode at −15 V; R136 1M to −15 V). CO → R138 47K → C74 0.01u → base of Q14 (D14, R137
  likewise).
- **ATTACK** (conn. 13): IC68 (M5241L) pin 2 R294 100K to +15 V; pin 3 R293 82K, R295 1.5K, C144 10u; pin 5 R296 1.5K;
  pin 6 R297 47K in, R298 4.7K gnd; pins 7 and 8 gnd.
- **SUSTAIN** (conn. 12): 67a(−) R286 82K in, R288 220K from −15 V, feedback R287 150K. 67a(+) gnd.

## Distortion (page 12)

**Clipping.** In → C96 1u → R177 1M gnd → Q21 → R176 1M gnd → C95 0.1u → R175 2.2K → IC53 (µPC1252H2) pin 1. Pin 8 →
54b(−), feedback R187 47K ∥ C98 0.0022u. Pin 5 R185 2.7K to −15 V. Pins 3 and 6 gnd.

- **DIST** (conn. 14): 54a(−) R188 47K in, R189 180K from −15 V, feedback R190 100K, 54a(+) gnd. Out → R183 33K → pin 2,
  with C97 0.01u, R182 1K gnd and R184 47 ohm to pin 4. Pin 4 also has R178 100K from the wiper of VR6 (47K, between
  R180 47K to +15 V and R179 47K to −15 V).
- 54b → C99 1u → R192 10K → node (C101 0.012u gnd; back-to-back zeners D19, D18 RD2.4ESB2 gnd) → C100 0.022u → R191 1M
  gnd → 55b follower.

**Tone.** 55b → C103 0.0068u → R196 10K → IC56 (M5241L) pin 2. 55b → C104 10u → R198 6.8K → (C105 0.1u gnd) → R199 6.8K
→ x, which is pin 8. Pin 1 → R201 10K → x. Bias: R205 120K to +15 V, R204 100K to −15 V, then R202 100K → pin 2 and
R203 100K → x. Pin 3: R207 82K, R208 1.5K, C106 10u. Pin 5 R197 1.5K. Pin 6 is **TONE** (conn. 15): R329 120K in,
R200 470K to +15 V, R210 4.7K gnd. Pin 7: R206 100K to +15 V, R209 2.2K gnd.

- Pin 9 → R327 10K gnd, C163 0.047u → R193 1M gnd → Q36 → common (R194 1M gnd) → C102 1u → R195 470K gnd → 55a
  follower. Dry: C158 1u, R181 1M, Q35.

## Phaser (page 15)

**Input and noise reduction.** In → C107 0.047u → R212 100K → 57a(−), feedback R218 10K, resonance return through
C173 0.047u → R217 10K. 57a → C111 1u → (R219 100K ∥ (C113 0.0022u + R220 22K)) → 57b(−). Feedback R213 47K + R214 47K
with C109 47u gnd from the middle, ∥ back-to-back zeners D20, D21 RD4.3JB2. 57b(+): C112 2.2u gnd, R223 1K to pin 6 of
IC58 (NE572).

- Compressor half: pin 5 → 57b(−). 57b out → C116 10u → R222 22K → pin 3. → C117 10u → R224 22K → pin 7. Pin 2 C114 10u,
  pin 4 C115 1u.
- Expander half: 57b out → C118 10u → R226 22K → pin 13. Pin 14 C119 10u, pin 12 C120 1u. Pin 9 from C121 10u → R228 22K.
  Pin 11 → 74a(−). Pin 10 → R357 1K → 74a(+), C177 2.2u gnd. 74a feedback R356 100K ∥ (C176 0.0022u + R229 22K). R227
  100K from 74a(−) to R225 12K (+15 V) and R230 3.3K gnd.

**Eight all-pass stages.** 57b out → C122 1u → four moving stages in IC59 (IR3109), each: input → 470p (C123 to C126) →
stage pin; input → 68K → control input, 560 ohm gnd; buffer out → 68K → the same control input. Then C179 1u → four
fixed stages, each: input → 10K → (−), 10K feedback, input → 0.01u → (+), resistor from (+) to gnd: 74b (R360, R359,
C178, **R358 10K**), 73b (R355, R354, C175, **R353 10K**), 71b (R340, R339, C170, **R338 5.6K**), 70b (R334, R333, C166,
**R332 5.6K**). Every stage is (s − ω)/(s + ω). 70b out feeds C121.

**Mix and output.** 74a → C174 1u → R350 47K → 73a(−), feedback R349 47K ∥ C326 10p. In → C167 1u → R351 100K → 73a(+),
R352 4.7K gnd. 73a → C169 10u → 71a(+), R337 100K gnd. 71a(−): R335 39K + C168 1u gnd, feedback R336 100K. Out → C164 1u
→ R328 1M gnd → Q37 → common (R330 1M gnd) → C165 1u → R331 470K gnd → 70a follower. Dry: C110 1u, R215 1M, Q38.

**RESONANCE** (conn. 26). 73a → C171 0.047u → R341 33K → IC72 (M5241L) pin 2, bias R345 120K, R343 100K through R342
100K. Pin 1 → R221 33K gnd and the base of Q39 (2SC3378GR follower, R348 10K to −15 V), whose emitter feeds C173. Pin 3
R347 82K, R346 1.5K, C172 10u. Pin 5 R344 1.5K. Pins 6 and 7: R326 47K in, R325 4.7K gnd. Pin 8 gnd.

**Sweep.** 75a is a Schmitt trigger: (−) gnd, (+) R366 47K from its own output and R365 39K from 75b. 75a → R363 4.7M →
75b(−), and → R364 47K → IC76 (M5241L) pin 2, pin 1 → 75b(−). C180 1u around 75b. 75b → R369 47K → pin 8. Pin 9 → R377
47K gnd, R378 270K → IC59 pin 9. That node also has R372 2.2K gnd, C182 10u, and R376 47K from the wiper of VR7 (10K,
between R361 27K to +15 V and R362 22K to −15 V). Pin 3 R374 82K, R373 1.5K, C181 10u. Pin 5 R375 1.5K. **RATE** (conn. 24)
pin 6 R371 47K, R367 4.7K. **DEPTH** (conn. 25) pin 7 R370 47K, R368 4.7K.

## Equalizer (page 15)

**Three bands.** In → C218 10u → a. a → R474 10K → 86b(−). a → C327 0.022u + R624 2.2K → 86b(−). R478 10K from 87a,
R473 10K from 86a, feedback R475 10K. Out is **HP**. HP → R479 150K → 87b(−), C221 0.001u: **BP**. BP → R476 150K →
87a(−), C220 0.001u: **LP**. BP → R471 8.2K → 86a(−), feedback R470 10K.

**Levels.** Bias node R493 150K to +15 V, R491 100K to −15 V, through 100K each (R488, R492, R496, R499).

| Band | From | Into | Always-on path |
|---|---|---|---|
| MID | 86a → C222 10u + R481 22K | IC88 pin 2, out pin 1 | R480 3.3M |
| HI | HP → C224 10u + R484 22K | IC88 pin 8, out pin 9 | R485 3.3M |
| LO | LP → C225 10u + R487 22K | IC89 pin 2, out pin 1 | R486 3.3M |

- All → 90a(−), feedback R495 100K ∥ (R625 22K + C328 0.0022u) ∥ C329 10p. Out → C227 10u → R498 22K → IC89 pin 8. Pin 9
  → R494 56K gnd, C228 0.1u → R500 1M gnd → Q62 → common (R502 1M gnd) → C230 1u → R501 470K gnd → 90b follower → SEND.
  Dry: C219 1u, R472 1M, Q61.
- Pin 3 of both chips joined: R477 47K, R483 1K, C223 and C226 10u. Pin 5: R482, R489 1K.
- Controls: **MID** (17) R451 150K in, R452 560K to +15 V, R453 4.7K gnd → IC88 pin 6. **HI** (16) R454, R455, R456 the
  same → IC88 pin 7. **LO** (18) R448, R449, R450 the same → IC89 pin 6. **OUT LEVEL** (19) R446 47K, R447 4.7K → IC89 pin 7.

## An effect that is off is still in the way

The rack has no true bypass. With an effect off, the sound still passes 1 µF into 1M, 1M, and 1 µF into 470K (1M in the
overdrive) and a follower. Stage 1 left these out.

## Control voltages

| Control | 0 | 100 | How it was settled |
|---|---|---|---|
| SENS, ATTACK, DS TONE, RATE, DEPTH, RESONANCE, OUT LEVEL | 0 V | 5 V | More voltage gives more of it in the circuit |
| HI, MID, LO (−50 to +50) | 0 V | 5 V | The same |
| CUTOFF FREQ, Q, DIST | 5 V | 0 V | 48a, the Q cell and 54a all invert |
| **SUSTAIN** | **5 V** | **0 V** | 67a inverts, and only a higher ceiling gives more gain. The design's table had this backwards |

## How the chips behave

**M5241L** (gain on current, does not invert). `gain = 1 / (1 + exp(−Vc / 25.85 mV))`, where Vc is the control pin minus
pin 3. Stage 1 missed two things that its datasheet does give:

- Each chip has **two 30K resistors inside**, from +15 V to pin 3. With 82K and 1.5K outside, pin 3 is 0.2454 V before the
  next point, not 0.2695 V. In the equalizer two chips share a pin 3 (47K and 1K outside, four times 30K inside): 0.2764 V.
- The control pins and pin 3 **draw current**: 2I/β, with β = 100 (**estimate**) and 2I = 340 µA × (1.8K + 1.527K) /
  (Rc + 1.527K), Rc being the resistor at pin 5. A control pin takes its share × gain, pin 3 takes its share × (1 − gain).
- It overloads at 315 µA with Rc 1.5K and at 380 µA with Rc 1K.
- It **adds a small current to its own input**: 8 µA with Rc 1.5K, 14.4 µA with Rc 1K (the datasheet's chart shows 4.0 and
  7.2 µA at the output, at half gain). That is what the resistors from ±15 V are for: they take away 6.5 µA (two halves on
  one bias point), 8.8 µA (RESONANCE, and the equalizer). What is left makes a knob or switch thump a little. Found while
  building the equalizer. Without it, the model thumped more than the rack.

**M5207L**, the "1 V" type (inverts). Output current = −0.5 × max(0, (Vc − 0.04) / 0.96) × input current. Overloads at
about ±1.15 mA.

**A chip's output pin** cannot go more than about 0.7 V past the ±15 V that feeds it (**estimate**, a general rule for
chips). In the circuit files two diodes to the supplies do that, on the pins where a clipping op-amp would otherwise let
the current push on: both halves of IC46. Without them the filter growled for up to 5 seconds after a loud chord was
muted. ngspice did the same with the same file, so only a limit in the file cures it. IC53 in the distortion passes its
supply too, at the peak of a very loud note, but it comes back at once. Holding it changes the sound by 0.2 dB at most and
raises the false tones by 14 dB, so it is left alone. The other chips never get that far.

**µPC1252H2** (inverts; the op-amp after it inverts back). Gain in dB = (pin 2 − pin 3) / 5.9 mV. Overloads when input ×
(1 + gain) passes 2.25 mA in the compressor and 4.67 mA in the distortion.

**NE572** (noise reduction). Its gain cell passes 2 × input × IR / 140 µA. IR is the rectified level, the average of
|V| / 22.27K, with 0.1 µA as its least (**estimate**) and 300 µA as its most. It rises over 10 ms and falls over 100 ms.
Its gain input has 6.8K inside, in series with the 22K outside, and takes at most 140 µA.

**IR3109** (moving all-pass stages). Corner = 128 Hz × 2^(−V / 19 mV) with 470 pF, V being pin 9. Each stage follows
tanh(V / 51.7 mV). Buffers reach ±10 V.

**Diodes, zeners and transistors**, as `.model` lines:

| Part | Model | Source |
|---|---|---|
| 1SS133 | `D(IS=4n N=1.9)` | Typical for a small silicon diode |
| 1SS188FM (germanium type) | `D(IS=1u N=1.3)`, 20 ohm in series | Typical for the type |
| RD2.0ESB2, breakdown | `D(IS=15n N=5.0)`, 300 ohm in series | NEC's curve: 0.55 V at 1 µA, 1.13 V at 100 µA, 1.62 V at 1 mA |
| RD2.4ESB2, breakdown | `D(IS=3.6n N=5.0)`, 300 ohm in series | NEC's curve: 0.73 V, 1.47 V, 2.06 V |
| RD4.3JB2, breakdown | `D(IS=1.7e-14 N=5.0)`, 50 ohm in series | **Estimate** |
| MTZJ10B, breakdown | `D(IS=1e-30 N=5.6)`, 10 ohm in series | Hard 10 V type |
| Any zener, forwards | `D(IS=1e-14 N=1)` | |
| 2SC2458GR, 2SC3378GR | `NPN(IS=1e-14 BF=300 BR=1)` | Middle of the GR grade |

## What ngspice said

Run `python3 tools/make_reference.py --check` to see all of these again.

| Effect | Result | Against |
|---|---|---|
| Equalizer | HI +16.2 / −14.1 dB, MID +16.2 / −14.7, LO +16.2 / −15.5 at ±50. Flat within 0.2 dB, 20 Hz to 20 kHz, with the bands at 0 | Roland: ±15 dB |
| Compressor | At SUSTAIN 100 the output stays at +3.2 to +3.4 dBm for −40 to 0 dBm in | Roland: 35 dB of compression |
| Compressor, ATTACK | Gain comes back in 163, 33 and 7 ms at ATTACK 0, 50 and 100. It comes down in 3 to 6 ms at any setting | |
| Distortion | 16, 40 and 64 dB of gain near 1 kHz at DIST 0, 50 and 100 | |
| Dynamic Filter | Sweeps 210 Hz to 2.2 kHz over all settings, and 268 Hz to 1.67 kHz with CUTOFF alone and UP. Peak +9.6, +16.5, +20.3 dB at Q 0, 50, 100. Opens in 40 ms | |
| Phaser | Peaks (ms, mV) .061 +36, .138 −13, .233 +19, .378 −21, .573 +16, .851 −24 | Roland's drawing: .068 +38, .148 −8, .246 +22, .394 −26, .583 +20, .856 −34 |

Roland's "equal heights" test for the phaser fixes trimmer VR7: pin 9 of IC59 rests at −73 mV. The triangle runs ±11.2 V,
from 0.064 Hz at RATE 0 to 6.4 Hz at RATE 100, and moves pin 9 by ±73 mV at DEPTH 100.

With the bands flat, the equalizer is quieter than the bypass: −4.7 dB at OUT LEVEL 100, −8.1 dB at 70. That is the
rack's own design.

## Traps already hit in ngspice

- A zener's breakdown diode points from its cathode to its anode. Drawn the other way, nothing clips.
- `ac dec` with less than one point per decade never ends and eats all memory. Use `ac lin 1 f f` for one frequency.
- Fast ideal op-amps with diodes around them do not converge. Give those a slow pole. The phaser needs plain linear op-amps
  and `method=gear`.
