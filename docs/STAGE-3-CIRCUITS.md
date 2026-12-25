# Stage 3: parts list for the delay, the chorus and the outputs

Read twice from the scan of GP-8 Service Notes page 15 (analog side), page 10 (digital side) and page 14 (a second drawing
of the output board). The second reading used fresh cut-outs, and every part agreed. Not stored here: Roland's documents.

Notation: `→` is a wire or the next part, `∥` in parallel, "gnd" is 0 V. Op-amps are µPC4570HA and followers are
2SC3378GR (NPN) or 2SA1335GR (PNP). Gates are 2SK184GR.

## Return amp

RETURN (or SEND, with nothing plugged in) → R1 10K → C5 0.047u → 1a(+), R2 1M gnd. 1a(−): R3 22K → C6 1u gnd, feedback
R4 100K ∥ C7 10p. Gain ×5.55, the reverse of SEND.

## Digital Delay

**Dry path and treble boost (77a).** Return amp → R380 220K ∥ (C183 330p → R381 100K) → 77a(−), (+) gnd, feedback R379 220K.
Out is **DRY**, upside down.

**Input filter.** Three followers with two poles each. "a" and "b" are each stage's own nodes, and every resistor is 10K:

| Follower | Into a, a to b | Emitter to a | b to gnd | Emitter resistor |
|---|---|---|---|---|
| Q40 NPN | R382, R383 | C184 0.0022u | C185 0.0012u | R384 to −15 V |
| Q43 PNP | R503, R504 | C238 0.0033u | C232 220p | R512 to +15 V |
| Q44 NPN | R513, R514 | C239 0.0082u | C240 100p | R515 to −15 V |

**Squeeze (77b with half of IC78, NE572).** Q44 → C243 0.1u → R519 1M gnd → Q46 → R518 1M gnd → C242 0.1u → R386 100K →
77b(−).

- 77b(−) also gets: IC78 pin 5; R390 100K from the feedback; R388 100K from trimmer VR8 (47K, top through R391 100K to
  +15 V); feedback R389 47K → C191 47u gnd → R393 47K; D45 and D46 RD4.3JB2 back to back; C190 33p.
- 77b(+): R387 1K from pin 6 (2.5 V), C186 2.2u. C187 270p with R385 2.2K joins the op-amp's two inputs: no effect on sound.
- Out is **DELAY IN**. → C247 10u → R392 22K → pin 3 (level). → C248 10u → R394 22K → pin 7 (gain input).
- Pin 2: C188 6.8u. Pin 4: C189 0.1u.

**Output filter.** DELAY OUT → C237 1u → R511 330K gnd → two followers, every resistor 10K:

| Follower | Into a, a to b | Emitter to a | b to gnd | Emitter resistor |
|---|---|---|---|---|
| Q42 NPN | R510, R509 | C236 0.0018u | C235 0.001u | R508 to −15 V |
| Q41 NPN | R507, R506 | C234 0.0047u | C233 150p | R505 to −15 V |

**Stretch (79a with the other half of IC78).** Q41 → C245 10u → R395 22K → pin 13 (level). Q41 → C246 10u → R396 **12K** →
pin 9 (gain input). 79a(−) = pin 11, R526 100K from (R528 12K to +15 V, R527 3.3K gnd), feedback R525 100K. 79a(+): 2.5 V.
Pin 14: C193 6.8u. Pin 12: C192 0.1u. Out is **WET**.

**Feedback and level (IC91, M5241L).**

- WET → C255 1u → R533 33K → pin 2. Pin 1 → R517 15K gnd, Q45 NPN follower (R516 10K to −15 V) → C244 1u → R520 1M gnd →
  Q47 → R523 1M gnd → C250 0.047u → R390.
- WET → C254 1u → R540 33K → pin 8. Pin 9 → R524 33K gnd → C258 0.1u → R544 1M gnd, R531 220K → Q48 → 79b(−).
- Bias point: R541 120K to +15 V, R536 100K to −15 V → R534 100K → pin 2, R539 100K → pin 8.
- Pin 3: R535 82K to +15 V, R532 1.5K gnd, C241 10u. Pin 5: R521 1.5K.
- **F.BACK** (21) R543 47K, R537 4.7K gnd → pin 6. **E.LEVEL** (20) R542 47K, R538 4.7K gnd → pin 7.

**Mixer (79b).** DRY → C249 1u → R522 220K → 79b(−). Feedback R529 220K. (+) gnd.

**Gates.** Q46, Q47 and Q48 open when the delay is off. Q47 and Q48 also open while MUTE OUT is on. 1M × 0.01u each: 10 ms.

**Digital side (page 10).** DELAY IN → sample and hold (C31 0.001u) → Q9 follower → comparator against a 12-bit ladder, 0 to
5 V. Out: the same ladder → sample and hold → DELAY OUT. IC20 RDD63H101 on 2 MHz, with six 4164: 32,768 words of 12 bits.
A one-shot (IC8, 47K × 1u) silences the echo and the feedback for 33 ms whenever the processor changes D.TIME.

## Digital Chorus

The same shapes with other numbers. **The input filter, the squeeze and the output filters have the same values as the
delay's**, except that the second follower of each output filter is a PNP.

- Buffer: delay's mixer → C197 1u → R412 220K → 92a(−), feedback R568 220K. Out is **CDRY**.
- Input filter Q51 (C203, C205), Q53 (C291, C292), Q52 (C294, C293). Then C296 0.1u, R589, Q55, R587, C297 0.1u, R574 100K.
- Squeeze 92b with half of IC93: trimmer VR9 with R575 and R572, feedback R578 100K, R570, R571, C283, D56, D57, C286 33p.
- **CHO OUT B** → C311 1u, R600 330K → Q59, Q57 → stretch 84b with half of IC85 (R593 12K, R463, R462 12K, R461 3.3K,
  feedback R469 100K ∥ C216 100p) → **WET B**.
- **CHO OUT A** → C318 1u, R609 330K → Q60, Q58 → stretch 84a with the other half (R602 12K, R459, R458, R460, R466 ∥ C214)
  → **WET A**.
- **Feedback** comes from WET B alone: C211 1u → R437 **33K** → IC83 pin 2. Pin 1 → R584 15K + trimmer VR10 22K to gnd, Q54
  follower (R583 10K) → C295 1u → R590 1M → Q56 → R591 1M → C298 0.047u → R578.
- **Level, left:** WET B → C210 1u → R444 33K → IC83 pin 8. Pin 9 → R445 33K gnd → C200 0.1u → R418 1M, R420 220K → Q49 →
  81a(−). **Level, right:** WET A → C209 1u → R435 33K → IC82 pin 8. Pin 9 → R424 33K → C204 → R425, R421 → Q50 → 81b(−).
- One bias point for all three halves: R436 120K to +15 V, R427 100K to −15 V; R438, R443, R434 100K each.
- IC83 pin 3: R430 **82K** and R439 1.5K. IC82 pin 3: R429 82K and R428 1.5K. Pin 5 of both: 1.5K. IC82 pin 6 is at gnd.
- **F.BACK** (23) R432 47K, R441 4.7K → IC83 pin 6. **E.LEVEL** (22) R433 47K, R442 4.7K → pin 7 of **both** chips.
- **Mixers with treble cut:** CDRY → C201 0.1u → R415 220K → 81a(−), feedback R414 220K ∥ (R413 100K → C198 330p). The right
  side is the same: C202, R419, 81b, R417, R416, C199. This takes off what 77a added.
- Gates Q49, Q50, Q55, Q56 open when the chorus is off.

**Digital side (page 10).** CHO IN → sample and hold → comparator against a 12-bit ladder. IC10 MB654119 with 16K × 4 of
memory. Two outputs, each with its own sample and hold. 50 kHz (Roland's specification).

## Master volume and outputs

- **IC80, M5207L.** 81a → C196 1u → R410 10K → pin 7, pin 9 → left. 81b → C195 1u → R409 10K → pin 4, pin 2 → right.
  **MASTER VOLUME** (4) R403 47K, R401 12K gnd → pins 3 and 8.
- **3a** (left): pin 9 → R38 22K → 3a(−), feedback R36 5.6K, (+) gnd. **3b** (right): pin 2 → R41, R39. The chip puts out a
  current, so R38 changes nothing until its pin runs out of room.
- **OUTPUT**: 3a → R37 1K → C32 10u → C31 10u → R46 100K gnd → R35 1K → jack. The right side is the same.
- **LINE OUT**: 3a → R18 27K → R19 27K → 2a(+), C19 0.0015u across both, their middle → R17 5.6K → C20 0.068u gnd.
  2a(−): feedback R11 47K ∥ C12 0.001u; R8 22K → C11 0.1u gnd; R7 22K → C10 0.0047u gnd. Out → R16 1K → C21 10u → C24 10u →
  R15 100K gnd → R14 1K → jack. The right side is the same.
- **With only one of the two jacks used, both sides arrive in it**, joined through their two 1K resistors: half of each.

## Misprints in the drawing

| Part | Printed | Used | Why |
|---|---|---|---|
| R437, chorus feedback | 3.3K | **33K** | With 33K the feedback reaches its edge with VR10 a third of the way round, as Roland's adjustment needs. With 3.3K the loop would be 7 to 17 times too strong at any setting. R435, R444, R533 and R540 in the same place are all 33K |
| R430, chorus gain chip | 22K | **82K** | With 22K, pin 3 sits at 0.96 V and the controls reach at most 0.42 V, so the left chorus and the feedback would never be heard. The other four chips have 82K |
| C303 | 6.3u | **6.8u** | "6.3/16T" next to seven of 6.8u |

## How the chips behave

**NE572, M5241L, M5207L:** as in `STAGE-2-CIRCUITS.md`. Here the NE572's level rises over 1 ms (10K × 0.1u) and falls over
68 ms (10K × 6.8u). In the phaser it is 10 and 100 ms.

**Two chip pins on one control line** (E.LEVEL of the chorus) load it twice. Each acts like a pin of its own on a line of
twice the ohms.

**Two half-chips and a third on one bias point** (chorus): each brings its own 8 µA.

**The delay chip, RDD63H101.** No data sheet exists. Settled from the schematic and its little brother:

| What | Value | How sure |
|---|---|---|
| Steps | 12 bits over 0 to 5 V, 1.22 mV each | Certain: the schematic |
| Rate | 2 MHz / 64 = 31.25 kHz | Likely. 32,768 words then last 1049 ms, just over the 1000 ms Roland states. Boss's RDD-10 has the same chip and half the words, and gives 400 ms at 40 kHz |
| D.TIME | Whole words, at least one | Likely |
| Changing D.TIME | Echo and feedback go silent for 33 ms with 10 ms fades. The reading place jumps once the echo has faded out, with no slide in pitch | Certain for the silence, likely for the jump, a guess for its moment |
| Delay switched off | The echo stops at once. The memory goes on recording silence, so an echo that was in it can still be heard if the delay comes back within D.TIME | Likely |

**The chorus chip, MB654119.** No data sheet exists. Boss's RCE-10 has the same chip on the same 4 MHz, and Roland published
its figures: [owner's manual](http://cdn.roland.com/assets/media/pdf/RCE-10_OM.pdf),
[service notes](https://www.synfo.nl/servicemanuals/Boss/RCE-10_SERVICE_NOTES.pdf).

| What | Value | How sure |
|---|---|---|
| Rate and steps | 50 kHz, 12 bits | Certain: Roland |
| Output A against output B | The same movement upside down | Certain: the RCE-10's specification |
| PRE DELAY 0 to 100 | 0.5 to 35 ms, in a straight line | The ends are Roland's for the RCE-10. The line is a guess |
| RATE 0 to 100 | 0.1 to 14 Hz, equal ratios | The ends are Roland's for the RCE-10. The curve is a guess, see below |
| Shape of the movement | Triangle | Guess: a steady pitch shift either way, usual at Boss |
| DEPTH 0 to 100 | 0 to 5 ms from end to end, in a straight line, on top of PRE DELAY | **Guess** |
| Between two words, while it moves | A straight line, then 12 bits again | Likely: the memory bus has 4 more bits than the ladder |
| PRE DELAY | Whole words | Likely: halfway between two words a straight line costs 7 dB at 15 kHz, and Roland gives 40 Hz to 15 kHz, +0 / −3 dB |
| Turning PRE DELAY or DEPTH | Glides there in 30 ms | Ours |

**Why equal ratios for RATE.** The owner's manual lists Roland's factory sounds:

| Factory sound | RATE, DEPTH | Equal ratios | Straight line |
|---|---|---|---|
| A-8-5 Digital Chorus | 38, 58 | 0.65 Hz | 5.4 Hz |
| A-8-6 Vibrato | 78, 100 | 4.7 Hz | 10.9 Hz |
| A-8-7 Flange | 14, 7 | 0.20 Hz | 2.0 Hz |

The first column is what those names mean on any other box. The second is not. DEPTH 100 at 5 ms then gives the chorus a pitch
shift of 7 cents and the vibrato one of 80.

**A converter's output stands still between two readings.** That makes high notes quieter: 2.2 dB at 12 kHz in the delay. The
stretch after it turns every decibel into two, so the echo loses 4.4 dB there, which the peaks of the steep filters mostly
make up for.

## What ngspice said

| Check | Result | Against |
|---|---|---|
| Everything off, MASTER VOLUME 70, 1 kHz | −0.3 dB | Roland: −20 dBm in gives −20 dBm out |
| The same, 40 Hz | −1.8 dB, and flat within 0.4 dB from 100 Hz to 18 kHz | |
| Echo, 40 Hz to 12 kHz | −2.5 dB at 40 Hz, +0.4 dB at 6 kHz, −1.8 dB at 12 kHz | Roland: +0 / −3 dB |
| Chorus, 40 Hz to 15 kHz | −2.5 dB at 40 Hz, +0.4 dB at 6 kHz, −0.6 dB at 15 kHz | Roland: +0 / −3 dB |
| Echo at E.LEVEL 100 | +1.7 dB against the direct sound | Roland: equal |
| Chorus at E.LEVEL 70 | −0.8 dB | Roland: equal |
| 1 kHz at +6 dBm into RETURN | Clips at both ends, evenly around 2.50 V, with VR8 and VR9 at 24.5K | Roland: symmetrical, service notes page 9 |
| Chorus F.BACK 100, once round the loop | −0.2 dB at most, near 800 Hz, with VR10 at 7.2K. 300 ohm more add 0.12 dB | Roland: just before it howls |
| Delay F.BACK 42, 50, 60, 100 | Each repeat 27, 17.6, 9.7 and 3.6 dB quieter | |
| LINE OUT against OUTPUT | +3.9 dB at 40 Hz, −2.0 at 300, +1.0 at 1 kHz, +8.1 at 3 kHz, +5.4 at 10 kHz | Hand calculation of the same parts |
| Followers that never bend the sound, instead of transistors | 0.2 dB apart at most from 40 Hz to 15 kHz, with 18.1 ohm and the base current counted. Overtones that differ are 58 dB or more under the note | |
