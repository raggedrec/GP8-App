# Decisions made while building stage 3

The plan did not settle these, or turned out wrong. Any of them can be changed. Part values, chip behaviour and what ngspice said are in `STAGE-3-CIRCUITS.md`.

## The computer load

**All eight effects take about 30% of a core on the studio Mac, and 37% on the build machine. The design's goal is 25%.** The six analog effects had already used most of that up. Nothing comes near 100%, where the sound would break up, and on the Mac factory sounds take 6 to 18%. The plan expected 34%.

| | Build machine | Studio Mac (Apple M1) |
|---|---|---|
| Every effect off | 4.1 / 4.8 | 3.5 / 3.8 |
| Digital Delay alone | 7.2 / 9.5 | 6.2 / 6.8 |
| Digital Chorus alone | 8.1 / 11.9 | 6.6 / 7.9 |
| Factory sound A-1-1, clean | 15.7 / 17.8 | 12.9 / 14.9 |
| Factory sound A-1-4, phased | 17.5 / 22.9 | 13.7 / 16.6 |
| Factory sound A-1-5, lead | 21.9 / 25.8 | 18.2 / 21.4 |
| The first six on, Turbo OFF | 28.5 / 37.0 | 22.8 / 30.1 |
| All eight, Turbo ON | 36.2 / 43.8 | 28.8 / 35.3 |
| All eight, Turbo OFF | 37.3 / 45.1 | 29.7 / 36.2 |
| All eight, INPUT LEVEL +24 | 37.3 / 44.3 | 29.7 / 35.3 |
| All eight, silence after playing | 28.3 / 38.3 | 22.3 / 30.5 |

Percent of one core, 48 kHz, 128 samples, strumming hard. Average / slowest moment. The Mac's figures are one run on 25 December 2026, while it was busy with other work, so they may read a little high. The build machine's figures are the lowest of four runs. In other runs it was up to 1.7 times slower for minutes at a time, every effect alike, because it shares its processor with other machines.

If it gets tight, the next thing to try is running the simple circuits several at a time. That is a job of its own and does not change the sound.

## Decisions you might want to change

| Decision | Why | If it is wrong |
|---|---|---|
| **RATE runs from 0.1 to 14 Hz in equal ratios, PRE DELAY from 0.5 to 35 ms in a straight line, and DEPTH from 0 to 5 ms** | Roland published the ends of RATE and PRE DELAY for the RCE-10, a smaller unit with the same chip. The rest is a guess that fits the names of three factory sounds: Digital Chorus, Vibrato and Flange | The chorus moves too fast, too slowly, too much or too little. Four numbers in `unit/UnitSettings.h`. Your ears decide |
| The chorus's movement is a triangle | A steady shift in pitch either way, usual at Boss | The chorus sounds a little smoother or rougher |
| PRE DELAY sets whole steps of the chip, 1/50,000 s each | Halfway between two steps the sound loses 7 dB at 15 kHz. Roland's published range, 40 Hz to 15 kHz within 3 dB, rules that out while the chorus stands still | The chorus is a little brighter than the original's |
| Turning PRE DELAY or DEPTH glides there in 30 ms | A jump would click | One number |
| When D.TIME moves, the echo fades out, then the reading place jumps, then it fades back in | The silence is in the schematic. The exact moment of the jump is not known. Before the fade it would click | At most, the original has a small click that this does not |
| Turning the delay off and on again within D.TIME can bring back an old echo | As in the original: its memory goes on recording. POWER off empties it | One line |
| A mono track, or a sound device with a single output, gets half of each side | As the original does with only one jack used. One speaker on the left socket of a stereo device gets the left side only: the app cannot know | One line |
| OUTPUT starts on NORMAL | As loud and as bright as 0.2.1, so old songs do not change | One word |
| Both new effects start off, with their knobs on the factory sounds Slapback Echo and Digital Chorus | One press of a key gives a sound of the original's own | Eight numbers in `plugin/PluginProcessor.cpp` |
| Music programs are told how long the echoes last, for the chorus's F.BACK too, and 20 seconds at most | Otherwise an export cuts them off. The chorus at F.BACK 100 rings for up to 12 seconds | Nothing |

## Not proven, or an estimate

| What | Why it stands | If it is wrong |
|---|---|---|
| **The delay measures the sound 31,250 times a second** | The clock chip divided by 64. Then its memory holds 1.05 seconds, just over the 1 second it needs. The same chip with half the memory in Boss's RDD-10 fits the same sum | The echo loses a little more or less at the very top, above 12 kHz |
| Both chips draw a straight line between two steps while the chorus moves | Likely: the memory has 4 more bits than the converter | A slightly rougher or duller chorus |
| Three values in the drawing are misprints: R437, R430 and C303 | With the printed values the chorus's left side is never heard, or its feedback runs away at every setting | Written down in `STAGE-3-CIRCUITS.md`, with the sums |
| Trimmer VR10 is set so that the chorus's F.BACK at 100 loses 0.2 dB each time round | Roland's page 9 says to set it just before it howls | It rings longer or shorter at the top of the knob |
| **The -12 on the meter is likelier than before** | Roland's programmers set a MASTER VOLUME for every factory sound, presumably so that all are about as loud. With a made-up strummed chord, 17 of them come out most evenly at a meter reading of -16, and nearly as evenly from -10 to -22 | The distorting effects react a little too early or too late. INPUT LEVEL corrects it |

## Technical decisions

If the last column is empty, being wrong costs nothing you could hear or see.

| Decision | Why | If it is wrong |
|---|---|---|
| **The one shortcut:** 12 transistor followers in the filters next to the converters are treated as perfect ones, with their 18.1 ohm and base current counted | Solved with real transistors they would cost 13% of a core more, and still be up to 2 dB wrong at 15 kHz, because these filters are so steep. Solved exactly, they are within 0.2 dB up to 15 kHz | Their own overtones, 58 dB or more below the note, are missing |
| The level chips have circuit files of their own, and so has the feedback | The effect's switch sits between them and the mixer, so a knob turned while the effect is off must not be heard | |
| The chorus's dry path runs even with the chorus off | As in the rack. The delay's input amplifier adds treble that only the chorus's mixer takes off again | |
| Each chip writes a step two samples after the moment it belongs to, and reads as if it had not | The calculation knows the voltage only then. The echo still arrives on time at any sample rate | |
| A note through both converters comes back 3.1 to 3.2 dB louder than it went in, not 3.7 as the plan said | ngspice says 3.06 to 3.19, and so does the app | |
| The check on the chorus's F.BACK asks for -0.2 dB at any note | The plan had counted the input filter as part of the loop. It is not | |
| The loss from a converter's output standing still is taken off before the stretch, not after | The stretch doubles it. The plan's way was up to 2.2 dB wrong at 12 kHz | |
| The right side of the chorus is compared at 3 notes, the left at 63 | Same parts | A fault in the right side alone would show up less finely |
| `master.cir` ends where OUTPUT and LINE OUT part | Both start there | |
| Below 25 kHz the rack runs faster inside, four or eight times the computer's rate | A headset with its microphone in use runs at 16 or 24 kHz. Twice that is slower than the chorus's chip, which then made loud noise | |
| When a music program asks the plugin to start afresh, it does what POWER off and on does | Otherwise the last echoes of one take land at the start of the next | |
| SEND switches without a fade | Only tests can choose it | |
| The app rounds every knob to a whole number | JUCE keeps some a hair off, 58.999996 for 59, and a 12-bit converter can turn that into a step | |
| `bench` measures five factory sounds whole. Country Pickin is no longer one of them | They now include their delay and chorus | |
| The final review came before the Mac and Windows builds, not after | Mac time costs ten times as much, and the review usually changes something | |
| C244 and R520, and C295 and R590, are in the feedback's circuit files, not in those of the noise reduction | They belong to the feedback's path. The sum is the same | |
| `tools/converter_level.cir` measures a converter's level in ngspice only | It is a check, not part of the rack | |
| `tools/build_on_mac.sh` builds, tests and installs everything on a Mac | GitHub's free minutes can run out | |
| Version 0.3.0 did not start the Mac and Windows builds on GitHub by itself | GitHub had stopped all builds at a budget of $0 | Someone has to start them by hand once there are minutes again |
