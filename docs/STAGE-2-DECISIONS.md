# Decisions made while building stage 2

The plan did not settle these, or turned out wrong. Any of them can be changed. Part values, chip formulas and what ngspice said are in `STAGE-2-CIRCUITS.md`.

## The computer load

Version 0.2.0 took two to three times what the design allows, and on GitHub's Mac the slowest moment passed 100%, which means a dropout at 128 samples. Version 0.2.1 does the same calculation in half the time or less. No measured moment passes 56% any more:

| | Build machine, 0.2.0 | 0.2.1 | GitHub's Mac, 0.2.0 | 0.2.1 | GitHub's Windows, 0.2.0 | 0.2.1 |
|---|---|---|---|---|---|---|
| Every effect off | 3.6 / 4.0 | 2.2 / 2.4 | 4.3 / 11.5 | 2.2 / 5.6 | 5.8 / 6.7 | 2.0 / 2.0 |
| Dynamic Filter alone | 5.9 / 7.4 | 3.6 / 4.7 | 7.3 / 16.6 | 3.2 / 7.1 | 9.5 / 11.8 | 3.2 / 4.1 |
| Compressor alone | 7.4 / 9.0 | 4.8 / 6.5 | 8.9 / 20.3 | 4.7 / 11.2 | 13.2 / 15.8 | 4.4 / 5.8 |
| Overdrive alone, Turbo ON | 15.2 / 18.6 | 8.6 / 12.1 | 18.3 / 42.1 | 9.3 / 25.7 | 23.6 / 28.4 | 8.8 / 12.2 |
| Overdrive alone, Turbo OFF | 13.2 / 17.2 | 8.9 / 13.4 | 15.4 / 37.6 | 9.1 / 27.2 | 21.2 / 28.0 | 8.8 / 13.4 |
| Distortion alone | 8.4 / 9.6 | 4.3 / 5.0 | 10.1 / 26.3 | 4.3 / 12.0 | 13.7 / 15.5 | 3.8 / 4.0 |
| Phaser alone | 23.7 / 25.7 | 9.4 / 13.8 | 33.2 / 69.0 | 7.8 / 13.4 | 33.5 / 34.8 | 8.6 / 11.9 |
| Equalizer alone | 6.0 / 6.6 | 3.2 / 3.4 | 7.4 / 17.6 | 3.0 / 3.3 | 9.4 / 10.2 | 2.8 / 2.9 |
| Factory sound A-2-2, clean | 9.7 / 12.2 | 5.5 / 7.0 | 11.9 / 30.2 | 5.2 / 6.6 | 16.5 / 19.4 | 5.1 / 6.3 |
| Factory sound A-1-5, lead | 20.9 / 24.4 | 11.9 / 15.9 | 26.1 / 52.6 | 11.4 / 17.3 | 35.0 / 40.4 | 11.6 / 15.9 |
| Factory sound A-1-4, phased | 28.2 / 30.2 | 12.2 / 15.9 | 41.8 / 79.0 | 10.2 / 13.2 | 44.5 / 47.8 | 11.5 / 14.7 |
| All six, Turbo ON | 51.8 / 57.8 | 25.3 / 32.7 | 70.5 / **133.4** | 22.7 / 34.6 | 80.5 / 86.4 | 28.4 / 34.9 |
| All six, Turbo OFF | 49.2 / 56.5 | 23.5 / 30.0 | 66.5 / **105.6** | 23.7 / 55.3 | 78.0 / 86.4 | 26.0 / 33.2 |
| All six, INPUT LEVEL +24 | 45.6 / 51.5 | 24.0 / 30.3 | 65.5 / 92.1 | 23.5 / 35.2 | 77.7 / 86.3 | 26.2 / 32.7 |
| All six, silence after playing | 33.6 / 51.8 | 16.5 / 25.2 | 43.2 / 98.2 | 16.2 / 37.4 | 53.2 / 79.6 | 18.9 / 27.4 |

Percent of one core, 48 kHz, 128 samples, strumming hard. Average / slowest moment. The build machine's figures are the calmest of four runs of each version, taken in turns, so they show the gain best: about half. GitHub's were measured once per version, on whichever shared machine was free. Even "every effect off" fell by two thirds on Windows, so part of the gain there is probably a faster machine.

**What changed:**

- **Every circuit has program code of its own.** One general solver used to follow lists that say which numbers to combine, for every circuit alike. Now the build writes those steps out in full for each circuit, clipping chips included (`tools/write_code.cpp`). The general solver is still there: it finds each circuit's resting state, takes over in the rare sample the new code cannot settle, and checks the new code in the tests.
- **One pass per sample is usually enough, not two.** The solver now guesses better where the voltages are heading, and it stops as soon as every curved part passes what the last pass assumed. The old rule asked for a second pass just to confirm the first.

**What it does to the sound:** nothing you could hear, and it is closer to the exact answer. Measured against a version that works every sample out to a billionth of a volt, all six effects together are now off by -105 dB, against -72 dB in 0.2.0. The phaser alone moved the other way, from -157 to -112 dB, which is still far below any noise. Along the way a small fault came to light: in 0.2.0 a tone chip that was just coming out of overload could be caught halfway for one sample, up to 0.02 V off.

**What is left.** The goal is 25% for all eight effects, and the six take 23 to 28% already. Factory sounds take 5 to 12%. Stage 3 adds two that are mostly digital, and should cost less than the phaser does. If it gets tight after all, the next thing to try is running the simple circuits several at a time.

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
| The guide inside the 0.2.1 downloads says all six effects take "between a quarter and a half" of a core | It was written before the Mac and Windows figures came in. Rebuilding for one sentence costs Mac time | The guide here is right |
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
