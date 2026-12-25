# Trying Rack Eight

Version 0.3.0 plays all eight of the original's effects: Dynamic Filter, Compressor, Overdrive, Distortion, Phaser, Equalizer, Digital Delay and Digital Chorus. "Rack Eight" is a placeholder name.

**New since 0.2.1:**

- **Digital Delay** (key 7) and **Digital Chorus** (key 8).
- **Stereo.** The chorus moves the opposite way on the left and the right, so listen on headphones or two speakers.
- **OUTPUT** chooses which of the original's sockets you hear. See section 4.
- **MASTER VOLUME is the original's own circuit now,** no longer a plain volume control.

Songs you made with 0.2.1 open with both new effects off. From MASTER VOLUME 50 up they are as loud as before, within half a decibel. Below that they are quieter, as on the original: 1 decibel at 35, 2 at 19 and 5 at 10. If you come from 0.1.2, the overdrive's TONE is 5 to 7 dB brighter than there, because 0.1.2 was wrong.

**Use headphones the first time.** The app starts MUTED every time you open it, so nothing can howl before you are ready.

## 1. Download

1. Open <https://github.com/raggedrec/GP8-App/actions/workflows/apps.yml> while signed in to GitHub.
2. Click the newest line with a green tick.
3. At the bottom, under **Artifacts**, click `RackEight-mac.zip` or `RackEight-windows.zip`. GitHub deletes these after 90 days.
4. Unzip it.

**No new version there, or GitHub's free minutes used up? Build it on your own Mac.** It is free, and takes a while the first time.

1. Open **Terminal**, paste this and follow what it says:

   ```bash
   xcode-select --install
   ```

2. Get CMake from <https://cmake.org/download> (the macOS `.dmg`) and drag it into Applications.
3. On the project's GitHub page click **Code**, then **Download ZIP**, and unzip it.
4. Quit Rack Eight and your music program. In Terminal type `cd`, a space, drag the unzipped folder in and press return. Then paste this:

   ```bash
   bash tools/build_on_mac.sh
   ```

It tests everything first and installs nothing if a test fails. Then it puts the app and both plugins in place, instead of older ones, so go straight to section 3. It also prints how much of a core the rack needs on your Mac.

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

Keys **1** to **8** switch the effects on and off. The bottom line of the display shows the number of each one that is on, and the top line names the one you touched last. The sound always runs through them in that order, as in the original. Double-click a knob to type a number. Alt-click a knob (Option-click on a Mac) to put it back where it started.

## 4. Sounds to try

These are the original's own factory sounds, from the chart in its manual. Switch off every effect that is not listed.

**First, OUTPUT.** Choose **LINE OUT** for headphones, studio speakers and recording: it is shaped like a guitar amplifier's speaker. Choose **NORMAL** if you play through a real guitar amplifier. Distorted sounds on NORMAL are harsh in headphones, and they are on the original too.

**One effect at a time:**

| Sound | Settings | MASTER VOLUME |
|---|---|---|
| **Slapback Echo** | Delay: E.LEVEL 59, D.TIME 300, F.BACK 42 | 70 |
| **Long Delay** | Delay: E.LEVEL 82, D.TIME 815, F.BACK 50 | 70 |
| **Tight Double** | Delay: E.LEVEL 100, D.TIME 40, F.BACK 55 | 70 |
| **Digital Chorus** | Chorus: RATE 38, DEPTH 58, E.LEVEL 100, PRE DELAY 35, F.BACK 0 | 65 |
| **Vibrato** | Chorus: RATE 78, DEPTH 100, E.LEVEL 100, PRE DELAY 35, F.BACK 0 | 65 |
| **Flange** | Chorus: RATE 14, DEPTH 7, E.LEVEL 100, PRE DELAY 1, F.BACK 80 | 60 |

The knobs of both effects start on Slapback Echo and Digital Chorus, so for those two you only press the key.

**Whole sounds:**

| | Funky | Country Pickin | Lead Guitar 2 | Rock Out | Passing Phase | Tune Up? |
|---|---|---|---|---|---|---|
| **1 Dynamic Filter** | SENS 93, CUTOFF 41, Q 44, UP | | | | | |
| **2 Compressor** | ATTACK 100, SUSTAIN 30 | ATTACK 0, SUSTAIN 13 | ATTACK 87, SUSTAIN 36 | ATTACK 71, SUSTAIN 20 | ATTACK 100, SUSTAIN 27 | ATTACK 100, SUSTAIN 100 |
| **3 Overdrive** | | | TONE 53, DRIVE 61, TURBO ON | | | |
| **4 Distortion** | | | | TONE 51, DIST 85 | | |
| **5 Phaser** | | | | | RATE 38, DEPTH 52, RESONANCE 64 | |
| **6 Equalizer** | HI 20, MID 13, LO 0, OUT LEVEL 70 | HI 20, MID 4, LO -13, OUT LEVEL 100 | HI 21, MID 13, LO 20, OUT LEVEL 60 | HI -6, MID 20, LO 17, OUT LEVEL 70 | HI 20, MID 20, LO -4, OUT LEVEL 68 | HI 20, MID 10, LO -3, OUT LEVEL 73 |
| **7 Delay** | E.LEVEL 49, D.TIME 175, F.BACK 50 | E.LEVEL 43, D.TIME 206, F.BACK 48 | E.LEVEL 52, D.TIME 276, F.BACK 53 | E.LEVEL 62, D.TIME 300, F.BACK 55 | E.LEVEL 49, D.TIME 200, F.BACK 51 | E.LEVEL 74, D.TIME 251, F.BACK 57 |
| **8 Chorus** | | | RATE 7, DEPTH 38, E.LEVEL 100, PRE DELAY 78, F.BACK 0 | RATE 26, DEPTH 15, E.LEVEL 100, PRE DELAY 65, F.BACK 27 | | RATE 52, DEPTH 40, E.LEVEL 75, PRE DELAY 100, F.BACK 62 |
| **MASTER VOLUME** | 54 | 70 | 50 | 35 | 54 | 19 |

Most of them are quieter than the plain guitar when you play hard. If you turn MASTER VOLUME up for that, turn it down again before you switch the effects off.

**What I most need your ears for:**

1. **The chorus's RATE, DEPTH and PRE DELAY.** Nobody has published what these knobs do in seconds, so they are guesses. Do Digital Chorus, Vibrato and Flange sound like their names? Too fast, too slow, too deep, too shallow?
2. **Dynamic Filter.** Play softly, then hard. Does it open and close with your picking the way you expect? The original's maker published no figures for it.
3. **Compressor.** With SUSTAIN high, does a held note fade slowly and evenly?
4. **DRIVE and DIST low against high.** Do they build up evenly as you turn them, or does it all happen at one end?
5. **All eight on at once.** Does the sound ever break up or crackle?

**These are not faults:** turning D.TIME silences the echo for a moment, and F.BACK at 100 repeats for a long time. Both are as in the original.

Please also note anything that crackles, clicks or feels late under your fingers, and which computer and interface you used.

## 5. How much of the computer it uses

With all eight effects on it takes between a third and a half of one processor core. That is more than the quarter this project aims for, but well below the point where the sound breaks up. The factory sounds above take 10 to 25%. The overdrive and the phaser are the heaviest. An effect that is off takes little.

Set your interface to 44.1 or 48 kHz. At 96 kHz the calculation has more to do, and with everything on it can fall behind.

If you hear crackling, choose a 256-sample buffer first. If that does not help, tell me which computer you use and which effects were on.

## 6. What is measured and what is a guess

- All eight effects come from the original's schematics, part by part. Wherever its maker published a figure, ours was checked against it: both overdrive levels, the compressor's 35 dB, the equalizer's 15 dB either way, the shape of a wave through the phaser, how fast the phaser sweeps, how high the delay and chorus reach, and where the chorus's F.BACK is just about to howl.
- **The chorus's RATE, DEPTH and PRE DELAY are guesses.** The slowest and fastest RATE and the longest PRE DELAY come from a smaller unit with the same chip. Everything between is a guess that fits the names of the factory sounds. DEPTH is a guess altogether.
- **What goes on inside the two digital chips is not published.** How finely they measure the sound is certain. How often the delay does it, 31,250 times a second, is worked out from its memory and its longest delay.
- **One shortcut.** Twelve transistors in the filters around the digital chips are treated as perfect ones. In a separate simulator, that changes the sound by 0.2 dB at most.
- **The Dynamic Filter has no published figure.** A second, separate simulator agrees with our calculation, but both read the same parts list. A part read wrongly from the schematic would not show up there.
- **How DRIVE behaves between 0 and 100 is an estimate.** It depends on a light-sensitive part whose exact curve nobody has published.
- **The -12 on the meter is an estimate** of how hard a guitar with strong pickups hits the real rack. The factory sounds support it: they come out most evenly loud at about -16, and nearly as evenly anywhere from -10 to -22. If the distorting effects feel too heavy all the time, try -18.
- **Above about -5 on the meter, the input itself starts to distort,** as the real one would.
- **The equalizer makes the sound a little quieter,** about 5 dB, even with every band at 0 and OUT LEVEL at 100. The original's circuit does the same.
- **Jumping OUT LEVEL from one end to the other gives a soft thump,** again as in the original's circuit. Turning it by hand does not.
- Nobody has compared this with a real unit by ear yet. A few recordings from one would settle the estimates.
