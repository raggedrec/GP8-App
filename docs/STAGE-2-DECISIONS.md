# Decisions made while building stage 2

The plan did not settle these, or turned out wrong. Any of them can be changed. Part values, chip formulas and what ngspice said are in `STAGE-2-CIRCUITS.md`.

## The computer load is over the design's goal

The design asked for all eight effects within 25% of one processor core. The six analog ones already take two to three times that with everything on. **On GitHub's Mac the slowest moment passed 100%, which means a dropout at 128 samples.** Factory sounds stay below 100% everywhere, but the phased one takes 42 to 45% on GitHub's Mac and Windows machines, not 25%.

Percent of one core, 48 kHz, 128 samples, strumming hard. All three are shared, virtual machines whose speed swings, so an ordinary computer may well do better. The build machine's rows are the calmest of four runs, the other two were measured once, with version 0.2.0. Average / slowest moment:

| | Build machine | GitHub's Mac | GitHub's Windows |
|---|---|---|---|
| Every effect off | 3.4 / 3.7 | 4.3 / 11.5 | 5.8 / 6.7 |
| Dynamic Filter alone | 5.5 / 7.0 | 7.3 / 16.6 | 9.5 / 11.8 |
| Compressor alone | 7.3 / 8.8 | 8.9 / 20.3 | 13.2 / 15.8 |
| Overdrive alone, Turbo ON | 12.9 / 15.8 | 18.3 / 42.1 | 23.6 / 28.4 |
| Overdrive alone, Turbo OFF | 11.1 / 14.8 | 15.4 / 37.6 | 21.2 / 28.0 |
| Distortion alone | 8.8 / 11.5 | 10.1 / 26.3 | 13.7 / 15.5 |
| Phaser alone | 23.7 / 31.3 | 33.2 / 69.0 | 33.5 / 34.8 |
| Equalizer alone | 6.1 / 6.7 | 7.4 / 17.6 | 9.4 / 10.2 |
| Factory sound A-2-2, clean | 9.2 / 10.5 | 11.9 / 30.2 | 16.5 / 19.4 |
| Factory sound A-1-5, lead | 20.6 / 32.7 | 26.1 / 52.6 | 35.0 / 40.4 |
| Factory sound A-1-4, phased (goal: 25) | 28.7 / 32.0 | 41.8 / 79.0 | 44.5 / 47.8 |
| All six, Turbo ON | 44.3 / 57.4 | 70.5 / **133.4** | 80.5 / 86.4 |
| All six, Turbo OFF | 45.9 / 54.5 | 66.5 / **105.6** | 78.0 / 86.4 |
| All six, INPUT LEVEL +24 | 49.5 / 59.6 | 65.5 / 92.1 | 77.7 / 86.3 |
| All six, silence after playing | 32.1 / 52.3 | 43.2 / 98.2 | 53.2 / 79.6 |

The phaser is the dearest because its eight stages all depend on each other, so 28 voltages are solved together, about twice per sample. Three ways to speed up the solver were built and measured, and none of them helped. Running the phaser at half its rate would halve its load, but puts its treble up to 2 dB off. Two things are left:

1. **Have the build turn each circuit file into its own program code.** Today one general solver follows lists that say which numbers to combine, for every circuit alike. Code written for one circuit skips the lists. It would be the same calculation with the same sound. How much it gains is not known until it is tried on the phaser.
2. **A simplified phaser.** That gives up part of the full circuit model, so it is the owner's decision, not the builder's.

Stage 3 adds two more effects, so this has to be settled before it.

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
| The calculation may take 25 passes a sample, not 12, and stops at 0.3 mV | The filter's sweep needs up to 14 after a switch. 1 mV moved a quiet overtone 0.8 dB | Nothing |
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
| The guide inside the 0.2.0 downloads still says "about half of one core" | Rebuilding only to correct that text costs Mac time | The guide here is right |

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
