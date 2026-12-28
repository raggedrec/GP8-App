# Digital GP-8: design

Status: approved by the owner on 2026-12-24. Stages 1 to 4 are built. What stage 4 settled is in `docs/STAGE-4-DECISIONS.md`.

Each decision is marked **[asked]** (the owner said it) or **[my call]** (proposed here, open to correction).

## What this is and why

A digital version of the 1987 Roland GP-8 guitar effects rack. You plug a guitar into your computer, the software processes the sound the way the rack did, and you play and record through it. It is the unit itself, in software. **[asked]**

It runs as a desktop app, and as a plugin inside recording software. **[asked]**

The owner has no GP-8, so Roland's circuit diagrams set the target and the owner's ears make the final call.

### Goals

- Guitar in, processed sound out, live, with all eight effects in the original order.
- The analog effects simulated from the real circuits, part by part. **[asked: approach 1]**
- It looks and operates like the rack in the owner's photos. **[my reading of the photos]**
- The 128 factory patches from the manual, plus the player's own.

### Not included

- Amp or speaker-cabinet simulation, and reverb. The rack had none. **[my call]**
- Send/Return and the two External Control outputs, which only drive physical jacks. **[my call]**

### Working with a real rack

**[asked 2026-12-28]** At first the owner had left out everything that talks to a real GP-8. Now the app should also back up, fill and edit one. It comes in three versions, and a friend of the owner tries each one on a real unit:

| Version | What it adds | What it sends to the rack |
|---|---|---|
| 0.5.0 | Backs up all 128 patches to a file | Only questions |
| 0.6.0 | The rack's patches in the app, and patches from the app to the rack, one or all | Patches, after a backup |
| 0.7.0 | Live editing: a knob in the app changes the rack at once. Changing patches on one side changes the other | The sound of the moment |

Only the app does this, not the plugins. The front panel stays as it was, without the rack's BULK DUMP page. The rack's messages are in `docs/superpowers/plans/2026-12-28-real-rack-1-backup.md`.

### What would make this a failure even if it works

- It feels like a settings screen instead of a piece of gear.
- The overdrive and distortion sound like any generic plugin.
- It is too heavy or too laggy to play through live.

## What you see

One window: the front of the rack. Every button and the dial work as they do on the hardware.

```
+----------------------------------------------------------------------------------------+
| o  [name]          GROUP  BANK NUM  1 DYNAMIC FILTER   +------------------+            |
|    GUITAR EFFECTS  A  B    _   _    2 COMPRESSOR       | Vocoder Guitar   |            |
|    PROCESSOR       #  .    _| |_    3 OVER DRIVE ...   | * 2 * * * 6 7 8  |            |
|  (o) INPUT                |_  |_|   8 DIGITAL CHORUS   +------------------+            |
|       [ EDIT  ][ VALUE  ][ MIDI ][ GROUP ][ 1 ][ 2 ][ 3  ][ 4  ]    ( dial )   [POWER] |
| o     [ WRITE ][ ESCAPE ][ COPY ][ BANK  ][ 5 ][ 6 ][ 7< ][ 8> ]                       |
+----------------------------------------------------------------------------------------+
|  Input level ----o----  [meter]     Output: (Normal) (Line Out)          All knobs v   |
+----------------------------------------------------------------------------------------+
```

- **Appearance**, from the photos: black brushed metal, white lettering, red WRITE label, green seven-segment bank and number, yellow group lights, and a dark two-line, 16-character display with red dot-matrix text.
- **Branding [my call]:** no Roland name, logo or stripe, and "GP-8" is not used as the product name. Name and logo live in one place so they can be changed. Until the owner picks a name, the panel uses a plain working title.
- **Strip below the panel [my call]:** an INPUT switch (socket 1 or 2 of the audio interface, or the left or right side of a stereo track), input level with a meter, and Normal or Line Out. The rack had no input control, but audio interfaces vary widely, and how hard the guitar hits the circuits changes the distortion.
- **"All knobs" [my call]:** a drawer, closed by default, showing every control at once. It is a convenience. The rack panel is the instrument.
- **Power** bypasses the whole unit. **[my call]**

### How the panel works

From the manual, pages 8 to 13 and 24 to 27, and the diagram printed on the lid.

| Mode | How you get there | What happens |
|---|---|---|
| Play | Default. Opens on A-1-1 in the app | Top line shows the patch name. Bottom line shows each effect's number if on, `*` if off |
| Choose a patch | GROUP toggles A/B. BANK then 1–8 sets the bank, with the bank digit flashing while it waits. 1–8 sets the number | The patch loads |
| Edit | EDIT. One decimal point lights | The dial steps through EFFECT ON/OFF, the controls of the effects that are on, MASTER VOLUME, EV-5 PARAMETER and NAME EDIT |
| Value | VALUE while in Edit. Both decimal points light and the value flashes | The dial changes the value and you hear it live. On EFFECT ON/OFF, 1–8 toggle effects. On NAME EDIT, the dial picks a letter and 7/8 move the cursor. EDIT keeps the change, ESCAPE restores the old value |
| Save | WRITE from Edit | Shows `WRITING....` and stores the patch in its slot |
| Copy | COPY, choose a destination, WRITE | Shows `DESTINATION GP-A BK-1 NB-1`, then `COPYING....` |
| MIDI | MIDI, then VALUE, dial, and MIDI to keep | Sets MIDI CHANNEL (1–16) and OMNI ON/OFF. Two pages are added, EXPRESSION PEDAL and MUTE PEDAL: in Value, moving a pedal assigns it. The rack's BULK DUMP page is left out |

- ESCAPE from Edit drops unsaved changes and reloads the patch. Choosing another patch also drops them, as on the rack.
- GROUP and BANK changes load the new patch at once and keep the current number. The manual does not say when the rack switches. **[my call]**
- In a plugin, the project reopens with exactly the sound it was saved with, including edits not stored to a slot. **[my call]**
- Touching a control in the drawer opens its page in Edit, so WRITE stores it and ESCAPE drops it. **[my call]**

### Foot control

Follows the manual's MIDI chart: Program Change 0–127 selects a patch, controller 16 is the expression pedal, controller 80 is the mute pedal. Each patch chooses which one of the 27 controls the pedal moves, or none. The app also lets you assign any other pedal by moving it. **[my call]** Pedals reach the app and the VST3. Logic most likely keeps them from an AU of this kind, and the kind stays, because older songs would not find the plugin otherwise.

## What you hear

Fixed order, confirmed by the lid diagram and the schematics:

```
Input amp > Dynamic Filter > Compressor > Overdrive > Distortion > Phaser > Equalizer
          > Digital Delay > Digital Chorus (mono in, stereo out) > Master Volume
          > Normal output
          > filter > Line Out
```

### Controls

The number is the one the rack uses for pedal assignment. "Voltage" is what the rack's processor sent to the circuit across the control's range (service notes page 7, Table B). The worked example drawn in the table steps evenly, so values between the ends are treated as a straight line.

**Corrected while planning stage 1.** Table B contradicts itself: its printed legend has the two symbols for the 0–100 controls swapped compared with its own drawing. The drawing is right. In the overdrive circuit, 0 V on DRIVE gives the most gain and 5 V on TONE gives the most treble, and page 10 shows nothing that inverts the signals in between. The column below follows the drawing. Each later effect is checked against its own circuit in its own stage.

**Corrected while planning stage 2.** SUSTAIN was listed as 0 V to 5 V. Its circuit inverts (IC67a), so 5 V gives the least sustain and 0 V the most. The others in the analog effects were right.

| # | Effect | Control | Range | Voltage |
|---|---|---|---|---|
| 1 | Dynamic Filter | SENS | 0–100 | 0 V to 5 V |
| 2 | | CUTOFF FREQ | 0–100 | 5 V to 0 V |
| 3 | | Q | 0–100 | 5 V to 0 V |
| 4 | | UP/DOWN | DOWN, UP | 5 V, 0 V |
| 5 | Compressor | ATTACK | 0–100 | 0 V to 5 V |
| 6 | | SUSTAIN | 0–100 | 5 V to 0 V |
| 7 | Overdrive | TONE | 0–100 | 0 V to 5 V |
| 8 | | DRIVE | 0–100 | 5 V to 0 V |
| 9 | | TURBO | OFF, ON | 0 V, 5 V |
| 10 | Distortion | TONE | 0–100 | 0 V to 5 V |
| 11 | | DIST | 0–100 | 5 V to 0 V |
| 12 | Phaser | RATE | 0–100 | 0 V to 5 V |
| 13 | | DEPTH | 0–100 | 0 V to 5 V |
| 14 | | RESONANCE | 0–100 | 0 V to 5 V |
| 15 | Equalizer | HI.LEVEL | -50 to +50 | 0 V to 5 V |
| 16 | | MID.LEVEL | -50 to +50 | 0 V to 5 V |
| 17 | | LO.LEVEL | -50 to +50 | 0 V to 5 V |
| 18 | | OUT LEVEL | 0–100 | 0 V to 5 V |
| 19 | Delay | E.LEVEL | 0–100 | 0 V to 5 V |
| 20 | | D.TIME | 0–1000 ms, 1 ms steps | digital |
| 21 | | F.BACK | 0–100 | 0 V to 5 V |
| 22 | Chorus | RATE | 0–100 | digital, not documented |
| 23 | | DEPTH | 0–100 | digital, not documented |
| 24 | | E.LEVEL | 0–100 | 0 V to 5 V |
| 25 | | PRE DELAY | 0–100 | digital, not documented |
| 26 | | F.BACK | 0–100 | 0 V to 5 V |
| 27 | Master | VOLUME | 0–100 | 0 V to 5 V |

### How each part is built

- **The six analog effects, the input amp, the master volume and the Line Out filter** are simulated from the schematics on service notes pages 12 and 15: every resistor, capacitor, diode and transistor in the signal path, and the control circuits that move them. Purely linear sections may be solved ahead of time as long as the result is the same.
- **Overdrive is two circuits.** TURBO switches between them; it is not a gain boost.
- **Delay and chorus [my call]:** the analog filters and companders around the digital chips are simulated from the schematic too. The chips' insides are not published, so they are rebuilt from the published figures: 12-bit conversion for both, a 50 kHz sample rate for chorus. The 12 transistor followers in the filters next to the converters are treated as perfect ones, at most 0.2 dB off. Accepted by the owner with the stage 3 plan.
- **Effect switching** is free of clicks.

### A known error in Roland's schematic

The schematic labels VR2 "Turbo Off gain" and VR4 "Turbo On gain". The adjustment page says the opposite. The circuit settles it in favour of the adjustment page: with TURBO at 5 V, IC66a goes low and IC66b goes high, which turns on Q19 and selects the two-stage path whose gain VR2 sets. **Two-stage path = Turbo ON. Single-stage path with the zener diodes = Turbo OFF.**

### Three misprints in the chorus

R437 is 33K, not 3.3K. R430 is 82K, not 22K. C303 is 6.8u, not 6.3u. With the printed values, the chorus's feedback would run away at every setting and its left side would never be heard. The sums are in `docs/STAGE-3-CIRCUITS.md`.

### A known error in Roland's voltage table

See the note under Controls. Following the printed legend would have made DRIVE and TONE work backwards.

## How we know it is right

Two checks run automatically on every change.

**1. Roland's own numbers.** Published test levels and specs, which come from outside this project.

| Check | Setup | Must give |
|---|---|---|
| Overdrive, Turbo ON | 1 kHz sine at -60 dBm, TONE 50, DRIVE 100 | -20 dBm ± 2 dB after the equalizer |
| Overdrive, Turbo OFF | same | -25 dBm ± 2 dB |
| Overdrive waveform | 200 Hz, 120 mVpp square, TONE 50, DRIVE 100, Turbo ON | the balanced shape on service notes page 9 |
| Distortion offset | no input, TONE 50, DIST 0 and 100 | -25 mV ± 10 mV at IC54 pin 8, both settings |
| Phaser waveform | 400 Hz, 200 mVpp square, all controls 0 | peaks of equal height, as on page 9 |
| Equalizer | each band at ±50 | ±15 dB |
| Compressor | full range | 35 dB of compression |
| Delay response | | 40 Hz to 12 kHz, +0/-3 dB |
| Delay level | E.LEVEL 100 | equal to the direct sound |
| Chorus response | | 40 Hz to 15 kHz, +0/-3 dB |
| Chorus level | E.LEVEL 70 | equal to the direct sound |
| Chorus feedback | F.BACK 100, no input | just at the edge of self-oscillation |
| Overall level | -20 dBm in, Master Volume 70, effects off | -20 dBm out |

The adjustment page prints TONE = 500 for the Turbo ON test. The range stops at 100 and the matching test uses 50, so it is read as 50.

**2. A stand-in unit.** Each circuit is also typed into a separate, established circuit simulator (ngspice). The plugin must match it within 1 dB from 40 Hz to 12 kHz, and within 2 dB on the first five harmonics, at low, middle and high settings. **[my call on the tolerances]**

**The limit of check 2:** both sides use the same reading of the schematic, so a misread part value would pass. To reduce that, every value is read twice, separately, and differences are resolved against the scan. Check 1 is the only truly independent one.

Neither check judges feel. The owner plays each stage and decides.

## What stays an estimate

All of these sit in one settings file, so recordings from a real unit could correct them later without a redesign.

| Unknown | What we do |
|---|---|
| DRIVE between 0 and 100. A light-controlled resistor (P1501) sets it, and no response curve has been found | Fix 100 with Roland's test levels. Use a typical curve for that kind of part below it |
| Chorus RATE, DEPTH and PRE DELAY in real units | The ends of RATE (0.1 to 14 Hz) and PRE DELAY (0.5 to 35 ms) are Roland's for the RCE-10, which has the same chip. What lies between, and DEPTH, are guesses to tune by ear |
| Delay sample rate | 31,250 Hz, from the schematic: 2 MHz / 64 fills its memory in 1.05 seconds |
| Gain-control chips | M5241L, M5207L and µPC1252H2: settled in stages 1 and 2 |
| Capacitance of the overdrive's zener diodes | 150 pF, typical for the type. NEC does not publish it. It only affects quiet notes above about 6 kHz |
| Hiss | Not simulated |
| Variation between individual transistors | Mid-range values, adjusted as Roland's page 9 does |

## Factory patches

- Copied from the two charts at the back of the manual. Most patches appear in both groups, so the two copies are used to catch misreadings. Where they really differ, each slot keeps what its own chart says.
- A dash means the effect is off, and the chart gives no settings for it. Those start at 50, or 0 for the equalizer bands. **[my call]**
- One of the owner's photos shows A-2-6 "Vocoder Guitar" with overdrive on. The chart has it off. The chart wins, since that unit was probably edited.
- Factory patches can be overwritten like on the rack. A "restore factory patches" command brings them back after a confirmation. **[my call]**
- Patches are shared between the app and the plugin on the same computer. **[my call]**

## Approaches considered

1. **Full circuit model (chosen by the owner).** All six analog effects simulated part by part. Most faithful, longest to build, heaviest on the computer.
2. **Voiced by ear.** Standard effects tuned to the circuit's frequencies and gains. Fastest, but generic where character matters most.
3. **Mixed.** Circuit simulation for the filter, compressor, overdrive and distortion, simpler math for the rest. This was the recommendation, because the extra work on the equalizer and phaser should be hard to hear.

AI capture was ruled out because it needs a real unit.

**The cost of 1:** the phaser and equalizer take longer than their audible benefit probably justifies, and the full chain may strain older computers. Stage 1 measures the cost before the rest is committed.

## Constraints

- **Formats:** Mac (app, AU, VST3) and Windows (app, VST3), built from one project so the app and the plugin always sound the same. **[my call]**
- **Toolkit:** C++ with JUCE 9. Its licence is free for closed-source products up to $20,000 yearly revenue; the alternative is open-sourcing under AGPLv3. **[my call]**
- **Playability targets [my call]:** all eight effects on at 48 kHz with a 128-sample buffer uses under 25% of one core on a current laptop, and adds under 3 ms of delay. Stage 3 misses it: about 37% on average, 45% at the slowest moment. If it misses, tune the most expensive circuit first. Do not swap in a simplified effect without asking the owner.
- **Safety:** the app starts muted so an open microphone and speakers cannot howl. Output is limited to a safe ceiling. **[my call]**
- **Roland's documents** are linked, not stored in this repository, because they are copyrighted.
- **Building:** Mac and Windows versions are built on GitHub's machines, since the development environment is Linux. Before public release, a Mac version needs a paid Apple developer account, or users will see security warnings.

## Order of work

Each stage ends with something to play. Each gets its own plan, so later stages can use what earlier ones teach.

1. **Overdrive, playable.** App and plugin open, guitar in, both overdrive circuits, sound out, simple version of the panel. Checked against Roland's three overdrive tests. **Stop here:** the owner plays it, and we look at the measured computer load before going on.
2. **The other five analog effects**, one at a time, in chain order.
3. **Delay, chorus, master volume and both outputs.** The full chain runs.
4. **The complete panel, 128 patches, saving, naming, copying and pedals.**
5. **Installers for Mac and Windows.**

## Left to the builder

The method for solving the circuits in real time, oversampling amounts, code layout, test tooling, how the panel is drawn, and the patch file format.

## Sources

- GP-8 Owner's Manual (supplied by the owner; also at <https://static.roland.com/assets/media/pdf/GP-8_OM.pdf>)
- GP-8 Service Notes, April 1987: <https://www.synfo.nl/servicemanuals/Roland/GP-8_SERVICE_NOTES.pdf>. Page 6 block diagram, page 7 control voltages, page 9 adjustments, pages 12 and 15 analog schematics
- Period review confirming the effect order and the related Boss pedals: <https://www.muzines.co.uk/articles/roland-gp8-multi-effects/11426>
- JUCE licence: <https://juce.com/get-juce/>
