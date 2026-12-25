# Decisions made while building stage 2

The plan did not settle these, or turned out wrong. Any of them can be changed. Part values, chip formulas and what ngspice said are in `STAGE-2-CIRCUITS.md`.

## The computer load

Version 0.2.0 took two to three times what the design allows, and on GitHub's Mac the slowest moment passed 100%, which means a dropout at 128 samples. Version 0.2.1 does the same calculation in about half the time:

| | Build machine, 0.2.0 | 0.2.1 |
|---|---|---|
| Every effect off | 3.6 / 4.0 | 2.4 / 2.7 |
| Dynamic Filter alone | 5.9 / 7.4 | 3.6 / 5.9 |
| Compressor alone | 7.7 / 9.3 | 4.8 / 6.5 |
| Overdrive alone, Turbo ON | 15.2 / 18.9 | 8.9 / 12.1 |
| Overdrive alone, Turbo OFF | 13.3 / 17.2 | 8.9 / 13.4 |
| Distortion alone | 8.6 / 9.6 | 4.3 / 5.2 |
| Phaser alone | 23.7 / 25.7 | 9.5 / 14.3 |
| Equalizer alone | 6.0 / 6.6 | 3.2 / 3.9 |
| Factory sound A-2-2, clean | 10.1 / 12.2 | 5.6 / 7.4 |
| Factory sound A-1-5, lead | 22.2 / 26.6 | 12.0 / 16.2 |
| Factory sound A-1-4, phased | 29.8 / 37.4 | 12.2 / 16.6 |
| All six, Turbo ON | 52.8 / 57.8 | 25.3 / 32.9 |
| All six, Turbo OFF | 50.6 / 56.5 | 26.3 / 34.1 |
| All six, INPUT LEVEL +24 | 50.3 / 56.1 | 32.8 / 49.2 |
| All six, silence after playing | 33.6 / 51.8 | 18.1 / 27.9 |

Percent of one core, 48 kHz, 128 samples, strumming hard. Average / slowest moment. Shared, virtual machines like this one swing in speed, so an ordinary computer may well do better. The build machine's figures are the calmest of three runs of each version, taken in turns.

**What changed:**

- **Every circuit has program code of its own.** One general solver used to follow lists that say which numbers to combine, for every circuit alike. Now the build writes those steps out in full for each circuit, clipping chips included (`tools/write_code.cpp`). The general solver is still there: it finds each circuit's resting state, takes over in the rare sample the new code cannot settle, and checks the new code in the tests.
- **One pass per sample is usually enough, not two.** The solver now guesses better where the voltages are heading, and it stops as soon as every curved part passes what the last pass assumed. The old rule asked for a second pass just to confirm the first.

**What it does to the sound:** nothing you could hear, and it is closer to the exact answer. Measured against a version that works every sample out to a billionth of a volt, all six effects together are now off by -105 dB, against -72 dB in 0.2.0. Along the way a small fault came to light: in 0.2.0 a tone chip that was just coming out of overload could be caught halfway for one sample, up to 0.02 V off.

**What is left.** The goal is 25% for all eight effects. Stage 3 adds two that are mostly digital, and should cost less than the phaser did. If it gets tight after all, the next thing to try is running the simple circuits several at a time.

## Decisions you might want to change

| Decision | Why | If it is wrong |
|---|---|---|
| The overdrive's TONE is 5 to 7 dB brighter above 3 kHz than in 0.1.2 | Stage 1 left out two resistors inside the tone chip, and the current its pins draw | Nothing. Roland's levels still come out within 0.02 dB |
| OUT LEVEL thumps softly (about 20 mV) when it jumps from 100 to 0 in one step | So does the original's circuit, from the chip's own input current. A hand on the knob is slow enough not to | Patch changes make it jump. The stage that adds patches must decide whether to mute |
| The phaser's sweep and the filter's level detector keep running while those effects are off | As in the original. The detector costs about 2% of a core | Nothing |
| The filter and compressor come in 20 ms after you switch them on, and the phaser 70 ms after | Each hears how loud you play before it is heard itself. Without that, the filter came in up to 24 dB too loud. The original listens all the time, but that would cost as much as leaving them on | Three numbers in `unit/UnitSettings.h`. With the filter at Q 100 and DOWN, a loud low note can still ring for a moment as it comes in |
| The display names the effect last touched by hand | A music program moving a setting would make it flicker | One line |
| Every new knob starts at 50, the bands at 0, OUT LEVEL at 100, UP | Middle settings, and the least change in loudness | Numbers in `plugin/PluginProcessor.cpp` |
| In a music program the overdrive's settings are now called "OVERDRIVE TONE" and so on | Three effects have a TONE. Old songs and their automation are not affected | A label |

## Not proven, or an estimate

| What | Why it stands | If it is wrong |
|---|---|---|
| **The Dynamic Filter has no published figure** | The service notes give none. ngspice agrees with the app, but both read the same parts list | A misread part would go unnoticed |
| Zeners D20 and D21 in the phaser (RD4.3JB2) | NEC's curve for this type could not be had | Very loud notes through the phaser clip a little earlier or later |
| The tone chips' pins draw 1/100 of the signal current | Typical for such a chip | All tone knobs shift a little |
| The filter's UP / DOWN switch has 100 ohm | Typical | Nothing audible |
| The phaser's noise reduction finds 0.1 uA in silence | Nobody publishes it | How fast hiss disappears |
| The phaser's trimmer VR7 rests at -73 mV | Fitted to the drawing on service notes page 9, read as "six humps and the end of the half-wave match". The spike at the edge depends on the oscilloscope | The notches of a still phaser sit up to 40% off. The sweep crosses that whole range anyway |
| The square wave through the overdrive sags 30% in ngspice, against 32% in Roland's drawing | It was 10% in stage 1. The TONE correction and the bypass wiring explain it | Nothing. This is evidence that the correction is right |

## Technical decisions

| Decision | Why | If it is wrong |
|---|---|---|
| The M5241L's own input current was added to every circuit with that chip, and every table was redone | Its data sheet shows it, and Roland's bias resistors exist to cancel it. Without it, knobs thumped up to four times too much | Thumps only. The tone is the same |
| It is left out of the phaser's sweep (IC76) | Nothing cancels it there. Rise and fall would differ by 3%, less than two chips differ | Nothing |
| The plan's figures for the filter's peaks and the distortion's gain were wrong and are corrected | The plan stepped over the peaks, or left out the parts around the chip. Worked out again by hand, and in ngspice | Nothing |
| One overtone test allows 5 dB instead of 2 | Hard clipping at 4 times 48 kHz, 56 dB below the note. At 16 times it is within 1 dB | An inaudible difference |
| In 2 of 69 filter rows some overtones are not compared | With every op-amp clipping, the wave never settles. 0.1% louder or 0.3 s longer moves them by up to 11 dB in ngspice too | They are unchecked there |
| The output pins of the filter's gain chip stop at their ±15 V supply. The distortion's do not | A real chip's do. The model let them reach 900 V, and then the filter growled after the strings had stopped. The distortion recovers at once, and holding its pin raised false tones by 14 dB | Only a filter loud enough to clip changes |
| The calculation may take 25 passes a sample, not 12, and stops at 0.3 mV, or once every curved part is within 2 microvolts of what the pass assumed | The filter's sweep needs up to 14 after a switch. 1 mV moved a quiet overtone 0.8 dB | Nothing |
| A circuit's code is matched to it by its lists, not its name. Without a match, the general solver plays it | Then a changed circuit can never run old code. A test makes sure every circuit has its own at every usual sample rate, also with the rounding of Apple's processors | The sound is the same, but slower |
| Zener pairs are written as one diode each way | The same curve, and both solvers stay stable | Nothing |
| The bypass wiring of the overdrive has its own file | A resistor that can change costs time in all six | Two short files that must stay alike |
| The filter's sweep circuit runs at the computer's own rate, the phaser's sweep 3000 times a second | Both move slowly | Nothing |
| Settings an old song does not mention go back to where they start | Otherwise the new effects would stay as they were before the song opened | Nothing |
| The final review came before the Mac and Windows builds, not after | Mac time costs ten times as much, and the review usually changes something | Nothing |

## Smaller decisions, in the order they were made

If the last column is empty, being wrong costs nothing you could hear or see.

| Decision | Why | If it is wrong |
|---|---|---|
| The tone chip went straight to its final form in the circuit files | The plan had a stopgap first | |
| The square wave through the overdrive is checked against Roland's drawing, not stage 1's ngspice figure | The TONE correction moved it | A looser check of that wave's shape |
| The safe-ceiling test plays pulses instead of noise | The input amplifier now clips noise before it reaches the ceiling | |
| ngspice's op-amp has the real part's speed limits | A perfectly fast one finds no answer. The two agree within 0.02 dB | |
| The overdrive's reference table was redone once, later than planned | The same 0.02 dB | |
| Every reference row has a readable name and its own settling time | The tests look rows up by name | |
| The check that the bypass wiring never sleeps compares two racks exactly | The plan's own check passed with the wiring asleep | |
| `bench` can time one row, and plays 2 seconds instead of 5 | Quicker while building | Noisier load figures |
| Level detectors get 0.6 s to settle before a reference note is measured | Both programs then measure at the same moment | |
| One compressor row starts a millionth of a second later in ngspice | It could not take the first step otherwise | |
| One level detector serves both halves of the phaser's noise reduction | Both listen to the same point | |
| The phaser's output section and the equalizer's output level have files of their own | An op-amp sits in between, so the sound is the same, and it is faster | |
| Where ngspice finds no overtone at all, the app must be below -130 dB | ngspice stops at -180 dB | |
| MASTER VOLUME sits centred on the right, and the list of effects left of the display | As on the rack's front and lid | Layout only |
| The guide suggests the original's factory sounds, without their delay and chorus | Better than settings made up here | |
| pluginval runs at level 5 on GitHub, and ran at level 7 here | As in stage 1 | |
| Several plan steps share one commit | They changed the same files | A bigger change to read |
| `bench` fails a build when silence costs twice what playing does, not 1.2 times | Noise on a shared machine tripped it, and would have stopped the Windows build | A small rise goes unnoticed |

## Known, and left as it is

| What happens | Why it stays |
|---|---|
| The sound steps when a music program jumps CUTOFF, SENS or UP / DOWN during a note | The resonance passes through the note, as in a real sweep. By hand it is smooth |
| RESONANCE jumping under a very quiet bass note steps by 0.4 mV | Far too small to hear |
| A song file damaged by hand, with "nan" as INPUT LEVEL, is silent until another song is opened | No program writes that |
| Sample rates above 192 kHz are not tested | Hardly any interface has them |
| The parts list was read twice against Roland's drawings, not three times | A part misread in the filter would go unnoticed, as the notes give no figure for it |
| The test that any buffer size sounds the same only covers the Overdrive | Small, for a later stage |
| A comment in `engine/Netlist.cpp` about ngspice and the M5241L is out of date | Small, for a later stage |

## Settled from stage 1's open list

- The input amplifier now distorts by itself above about -5 on the meter, as the real one does.
- Screen readers now get a readable name for every control.
