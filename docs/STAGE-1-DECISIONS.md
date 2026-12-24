# Decisions made while building stage 1

The plan did not settle these, so they were decided along the way. Any of them can be changed.

## Decisions you might want to change

| Decision | Why | If it is wrong |
|---|---|---|
| The panel has an **INPUT 1 / 2** switch, which the real rack did not have | A guitar in an audio interface's second socket was silent. It also picks the left or right side of a stereo track | One extra control, in the strip that is not part of the rack |
| On Windows the app uses Windows' own low-latency sound, not ASIO | ASIO needs you to accept a licence from Steinberg | Some interfaces feel later under the fingers than they could |
| POWER off plays the guitar without the -1 dB safety limit | A true bypass must not change the sound, and it is never louder than what came in | A full-strength input comes out 1 dB louder than the limit |
| POWER off on a stereo track plays the chosen side on both speakers | The rack has one input. The music program's own bypass keeps both sides | A stereo recording sounds narrow with POWER off |
| The -1 dB limit stays, though that is still loud in headphones | The app starts muted, and the guide says how to set the level | A loud surprise |
| The lettering is Inter, a free font that comes with the app | Each computer's own font has different widths | 0.6 MB, and a font swap |
| JUCE's yellow "input is muted" bar is hidden | The MUTED button says the same, and the bar made the window jump | A newcomer has to find Audio Settings under Options. The guide says so |

## Left for you to judge, or not proven yet

| What | Why it stands | If it is wrong |
|---|---|---|
| How it feels, DRIVE's curve, and how far TONE goes | This is what stage 1 is for | Numbers in `unit/UnitSettings.h` change |
| Part values read from the service notes | Read twice, and Roland's published levels come out within 0.02 dB | Part of the tone is off until it is compared with a real unit |
| Real use on a Mac and on Windows | Both build, and pass the tests and plugin checks on real machines. Nobody has clicked through the permission boxes | One more build |
| Speed on a current laptop | Measured on GitHub's machines only | The forecast for all eight effects shifts |

## Technical decisions

| Decision | Why | If it is wrong |
|---|---|---|
| Every part whose value can change keeps its own place in the equations | The plan named resistors only | A little more work in circuits that do not need it. None today |
| The circuit reader refuses more kinds of mistake than planned | A typo should fail at once, not change the sound | Nothing |
| The zener passes no current at 0 V | The plan's formula made 9 nA from nothing | 9 nA, inaudible |
| The zener is two ordinary diodes back to back, not ngspice's own model | ngspice's jumps at 77 mV, which no real diode does | Overtones more than 50 dB below very quiet notes, Turbo OFF only |
| The ngspice comparison uses finer steps than planned | ngspice's own error was up to 10 dB on the quietest overtones | Redoing the reference takes about 75 seconds |
| JUCE is downloaded as an archive, not a git clone | The same code, much smaller | Nothing |
| The calculation stops at 0.1 mV instead of 0.01 mV | The difference is at least 157 dB below the note | Nothing audible |
| Computer load is judged on hard strumming, and on the slowest moment | The planned single note understated it, and averages hid a fault | Nothing |
| Zero entries are skipped by a general list instead of fixed 5x5 blocks | Stage 2's circuits get the same saving for free | Nothing |
| Each transistor and diode limits its own step, and a hard sample is solved in smaller steps | The planned limit failed in 49 of 180 loud cases. This fails in none | None found |
| A music program's own bypass keeps the timing and both sides, and fades | The plan did not cover it | Nothing |
| Extra tests: knobs glide, and the app starts muted (Linux only) | The planned tests missed both | Nothing |
| The Mac and Windows builds can also be started by hand | Useful after a failure | Nothing |
| The version is in `VERSION.txt`, not `VERSION` | Mac and Windows confuse that name with a part of C++ | Nothing |
| TURBO on a very quiet low E steps 1.65 times the note's own steps, against a limit of 1.5 | It is 0.0003 of full scale | A very faint tick |
| Full-strength noise takes 41 to 57% of one core | It is not a guitar, and stays below 100% | Nothing |
| Untrue lines in the guide and README were corrected with the review's fixes | They would have cost you time | Nothing |

## Small things not fixed yet

- The input amplifier does not distort by itself above about -5 on the meter, as the real one would. Stage 2 should build this.
- The meter stops at 0 and cannot show how far over it is.
- The MUTED button makes a very soft pop.
- Screen readers get internal names such as "effect3".
- The build script: two quick version changes both use paid Mac time. A failed load measurement goes unnoticed on Mac, and could stop a good build on Windows. Nothing fails when the load rises.
