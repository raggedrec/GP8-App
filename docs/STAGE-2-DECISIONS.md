# Decisions made while building stage 2

The plan did not settle these, or turned out wrong. Any of them can be changed. Part values, chip formulas and what ngspice said are in `STAGE-2-CIRCUITS.md`.

## The computer load is over the design's goal

The design asked for all eight effects within 25% of one processor core. The six analog ones already take about twice that with everything on. Nothing breaks up: the slowest moment stays below 100%. Percent of one core, 48 kHz, 128 samples, strumming hard. The build machine is shared and its speed swings, so each row is the calmest of four runs:

| | Build machine, average | Slowest moment | Mac | Windows |
|---|---|---|---|---|
| Every effect off | 3.4 | 3.7 | | |
| Dynamic Filter alone | 5.5 | 7.0 | | |
| Compressor alone | 7.3 | 8.8 | | |
| Overdrive alone, Turbo ON / OFF | 12.9 / 11.1 | 15.8 / 14.8 | | |
| Distortion alone | 8.8 | 11.5 | | |
| Phaser alone | 23.7 | 31.3 | | |
| Equalizer alone | 6.1 | 6.7 | | |
| Factory sound A-2-2, clean | 9.2 | 10.5 | | |
| Factory sound A-1-5, lead | 20.6 | 32.7 | | |
| Factory sound A-1-4, phased (goal: 25) | 28.7 | 32.0 | | |
| All six, Turbo ON / OFF | 44.3 / 45.9 | 57.4 / 54.5 | | |
| All six, INPUT LEVEL +24 | 49.5 | 59.6 | | |
| All six, silence after playing | 32.1 | 52.3 | | |

The phaser is the dearest because its eight stages all depend on each other, so 28 voltages are solved together, about twice per sample. Three ways to speed up the solver were built and measured, and none of them helped. Running the phaser at half its rate would halve its load, but puts its treble up to 2 dB off. What is left is a simplified phaser, and that is the owner's decision, not the builder's.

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

## Settled from stage 1's open list

- The input amplifier now distorts by itself above about -5 on the meter, as the real one does.
- Screen readers now get a readable name for every control.
