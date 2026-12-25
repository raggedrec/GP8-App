# Trying Rack Eight

Version 0.2.0 plays six of the original's eight effects: Dynamic Filter, Compressor, Overdrive, Distortion, Phaser and Equalizer. Digital Delay and Digital Chorus come in stage 3, and their keys, **7** and **8**, are dark until then. "Rack Eight" is a placeholder name.

**If you tried 0.1.2:** the overdrive's TONE is brighter now. The old version was wrong. It left out two resistors inside the tone chip, so at TONE 50 it had 5 to 7 dB too little treble. Songs you made with the old plugin open with the same settings, and the new effects off.

**Use headphones the first time.** The app starts MUTED every time you open it, so nothing can howl before you are ready.

## 1. Download

1. Open <https://github.com/raggedrec/GP8-App/actions/workflows/apps.yml> while signed in to GitHub.
2. Click the newest line with a green tick.
3. At the bottom, under **Artifacts**, click `RackEight-mac.zip` or `RackEight-windows.zip`. GitHub deletes these after 90 days.
4. Unzip it.

## 2. Install

The app is not signed with a paid Apple or Microsoft certificate yet, so your computer will warn you once.

### Mac (macOS 11 or later, Apple silicon or Intel)

1. Drag **Rack Eight.app** into Applications.
2. Open **Terminal**, paste this line and press return:

   ```bash
   xattr -dr com.apple.quarantine "/Applications/Rack Eight.app"
   ```

3. Open Rack Eight. When it asks for the microphone, choose Allow. Macs call every sound input a microphone, including your guitar's.

To use it inside a music program as well, open Finder, press Shift-Command-G and paste each folder path, then copy the file in:

| File | Folder |
|---|---|
| Rack Eight.component (Logic, GarageBand) | `~/Library/Audio/Plug-Ins/Components` |
| Rack Eight.vst3 (most others) | `~/Library/Audio/Plug-Ins/VST3` |

Then paste these in Terminal, one at a time. If you installed only one of them, the other line gives a harmless "No such file" message.

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Rack Eight.component"
```

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Rack Eight.vst3"
```

### Windows (10 or 11, 64-bit)

1. Double-click **Rack Eight.exe**. If a blue "Windows protected your PC" box appears, click **More info**, then **Run anyway**.
2. To use it inside a music program, copy the **Rack Eight.vst3** folder into `C:\Program Files\Common Files\VST3`.

## 3. Set it up

1. Click **Options**, top left, then **Audio/MIDI Settings**.
2. Choose your audio interface for both input and output. On Windows, choose the device type **Windows Audio (Low Latency Mode)** if it is offered.
3. Inputs come in pairs, such as **Input 1 + 2**, and the first pair is already ticked. If your guitar is in a later one, tick that pair instead.
4. Set the buffer to **128 samples**. If you hear crackling, try 256.
5. Close the settings. On the front panel, set **INPUT** to the socket your guitar is in: **1** or **2**. In a later pair, such as 3 + 4, 1 means the first of them and 2 the second.
6. On the interface itself, turn on its instrument (Hi-Z) switch if it has one, and set its gain so that its clip light stays off when you strum hard.
7. Click **MUTED**, so that it says **LIVE**.
8. Strum hard and move **INPUT LEVEL** until the meter reaches about **-12**. This matters: how hard the guitar hits the circuit changes how it distorts.

If the meter does not move when you play, try the other **INPUT** number first.

In a music program, INPUT 1 is the left side of a stereo track and 2 is the right. On a mono track it makes no difference.

Keys **1** to **6** switch the effects on and off. The bottom line of the display shows the number of each one that is on, and the top line names the one you touched last. The sound always runs through them in that order, as in the original. Double-click a knob to type a number. Alt-click a knob (Option-click on a Mac) to put it back where it started.

## 4. Sounds to try

These are the original's own factory sounds, from the charts in its manual, without the delay and chorus they also use. Switch off every effect that is not listed.

| Sound | Dynamic Filter | Compressor | Overdrive or Distortion | Phaser | Equalizer |
|---|---|---|---|---|---|
| **Funky** (the filter) | SENS 93, CUTOFF 41, Q 44, UP | ATTACK 100, SUSTAIN 30 | | | HI 20, MID 13, LO 0, OUT LEVEL 70 |
| **Country Pickin** (the compressor) | | ATTACK 0, SUSTAIN 13 | | | HI 20, MID 4, LO -13, OUT LEVEL 100 |
| **Lead Guitar 2** (the overdrive) | | ATTACK 87, SUSTAIN 36 | Overdrive: TONE 53, DRIVE 61, TURBO ON | | HI 21, MID 13, LO 20, OUT LEVEL 60 |
| **Rock Out** (the distortion) | | ATTACK 71, SUSTAIN 20 | Distortion: TONE 51, DIST 85 | | HI -6, MID 20, LO 17, OUT LEVEL 70 |
| **Passing Phase** (the phaser) | | ATTACK 100, SUSTAIN 27 | | RATE 38, DEPTH 52, RESONANCE 64 | HI 20, MID 20, LO -4, OUT LEVEL 68 |

Most of them are quieter than the plain guitar. Set MASTER VOLUME by ear, and turn it down again before you switch the effects off.

What I most need your ears for:

1. **Dynamic Filter.** Play softly, then hard. Does it open and close with your picking the way you expect? This is the one effect the original's maker published no figures for.
2. **Compressor.** With SUSTAIN high, does a held note fade slowly and evenly?
3. **Overdrive against Distortion.** They should sound like two different pedals.
4. **DRIVE and DIST low against high.** Do they build up evenly as you turn them, or does it all happen at one end?
5. **Everything on at once.** Does the sound ever break up or crackle?

Please also note anything that crackles, clicks or feels late under your fingers, and which computer and interface you used.

## 5. How much of the computer it uses

More than it should, for now. With all six effects on it takes between half and four fifths of one processor core, and on the slowest machine it was tested on, the sound would break up at 128 samples. Most sounds use two to four effects and take between a tenth and a half. The phaser is the heaviest, at a quarter to a third. An effect that is off takes little.

Set your interface to 44.1 or 48 kHz. At 96 kHz the calculation has more to do, and with everything on it can fall behind.

If you hear crackling, choose a 256-sample buffer first. If that does not help, tell me which computer you use and which effects were on.

## 6. What is measured and what is a guess

- All six circuits come from the original's schematics, part by part. Wherever its maker published a figure, ours was checked against it: both overdrive levels, the compressor's 35 dB, the equalizer's 15 dB either way, the shape of a wave through the phaser, and how fast the phaser sweeps.
- **The Dynamic Filter has no published figure.** A second, separate simulator agrees with our calculation, but both read the same parts list. A part read wrongly from the schematic would not show up there.
- **How DRIVE behaves between 0 and 100 is an estimate.** It depends on a light-sensitive part whose exact curve nobody has published.
- **The -12 on the meter is an estimate** of how hard a guitar with strong pickups hits the real rack. If the distorting effects feel too heavy all the time, try -18.
- **Above about -5 on the meter, the input itself starts to distort,** as the real one would. This is new in 0.2.0.
- **The equalizer makes the sound a little quieter,** about 5 dB, even with every band at 0 and OUT LEVEL at 100. The original's circuit does the same.
- **Jumping OUT LEVEL from one end to the other gives a soft thump,** again as in the original's circuit. Turning it by hand does not.
- **MASTER VOLUME is a plain volume control for now.** Its real circuit comes in stage 3.
- Nobody has compared this with a real unit by ear yet. A few recordings from one would settle the estimates.
