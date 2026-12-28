# Trying Rack Eight

Version 0.5.0 is the whole rack: all eight effects, the front panel with its keys and dial, the 128 factory patches, your own patches, and pedals. "Rack Eight" is a placeholder name.

**New since 0.4.1:**

- **Do you own the original rack?** The app can now copy its 128 patches to your computer. It changes nothing on the rack. See section 9.
- In a music program, a switch such as an effect's ON/OFF is always fully on or off after a song opens. The sound was right before, but the value was not always.

**New since 0.4.0:** the app's window with ALL KNOBS open also fits a narrow screen.

**New since 0.3.0:**

- **The front panel works like the original's.** Keys **1** to **8** now choose patches. They no longer switch effects on and off in one press: see section 4.
- **128 patches,** each with a name. You can change them, name them, copy them and store your own.
- **Pedals:** change patches, move a control or mute the rack with your foot. See section 6.
- **ALL KNOBS** opens a drawer with every control at once, as in the earlier versions.

Songs you made with an earlier version open with the sound they had. Their patch is called "No Name" and stands on A-1-1. It replaces nothing until you press WRITE. If you come from 0.2.1 or earlier, MASTER VOLUME below 50 is quieter than there, as on the original.

**Use headphones the first time.** The app starts MUTED every time you open it, so nothing can howl before you are ready.

## 1. What is in this folder

| | |
|---|---|
| Mac | **Rack Eight.app** is the app. **Rack Eight.component** and **Rack Eight.vst3** are the plugin, for music programs |
| Windows | **Rack Eight.exe** is the app. **Rack Eight.vst3** is the plugin, for music programs |

You need only the app to play. If you have an older version, quit it and put these files in place of the old ones. Your own patches stay.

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
3. Inputs are listed one by one, and the first two are already ticked. Tick the one your guitar is in and untick the other.
4. Set the buffer to **128 samples**. If you hear crackling, try 256.
5. Close the settings. With one input ticked, **INPUT** on the front panel makes no difference. With two ticked, **1** means the first of them and **2** the second.
6. On the interface itself, turn on its instrument (Hi-Z) switch if it has one, and set its gain so that its clip light stays off when you strum hard.
7. Click **MUTED**, so that it says **LIVE**.
8. Strum hard and move **INPUT LEVEL** until the meter reaches about **-12**. This matters: how hard the guitar hits the circuit changes how it distorts.

If the meter does not move when you play, check which input is ticked, then try the other **INPUT** number.

In a music program, INPUT 1 is the left side of a stereo track and 2 is the right. On a mono track it makes no difference.

The effects always run in the order of the list on the panel, 1 to 8, as in the original.

**OUTPUT:** choose **LINE OUT** for headphones, studio speakers and recording: it is shaped like a guitar amplifier's speaker. Choose **NORMAL** if you play through a real guitar amplifier. Distorted sounds on NORMAL are harsh in headphones, and they are on the original too.

## 4. Patches

A patch is a whole sound: which effects are on, every control, the volume, a name, and what the pedal moves. There are 128, in groups A and B, each with 8 banks of 8. **A-1-1** means group A, bank 1, number 1.

The top line of the display is the patch's name. The bottom line shows the number of each effect that is on, and `*` for each one that is off.

**Choose one:**

- **1** to **8** choose the number.
- **BANK**, then **1** to **8**, chooses the bank. Its digit flashes while it waits. Press BANK again if you change your mind.
- **GROUP** goes from A to B and back.

**Change one with the keys and the dial:**

1. Press **EDIT**. A green point lights.
2. Turn the **dial** to go through the pages: EFFECT ON/OFF, the controls of the effects that are on, MASTER VOLUME, EV-5 PARAMETER (what the pedal moves) and NAME EDIT.
3. Press **VALUE**. A second point lights, and what the dial changes flashes. Turn the dial and listen. On EFFECT ON/OFF nothing flashes: press **1** to **8** instead.
4. Press **VALUE** again to keep it, or **ESCAPE** to put the old value back. Go on with step 2.
5. Press **WRITE** to store the patch in its place. Or press **ESCAPE** to drop all your changes since you chose the patch, opened the song or last pressed WRITE.

To turn the dial, drag it up or down, or drag its edge round. The mouse wheel works too, and so do the arrow keys after you have clicked it. For D.TIME, turning fast goes in bigger steps.

**Change one with the drawer:** click **ALL KNOBS**. Turn any knob, or click **ON/OFF** next to an effect's name. The rack opens that control's page by itself, so **WRITE** stores what you did and **ESCAPE** drops it. Double-click a knob to type a number. Alt-click a knob (Option-click on a Mac) to put it on its middle or usual setting.

**Name it:** EDIT, turn the dial to the last page, NAME EDIT, and press VALUE. The dial chooses the letter, **7** goes left and **8** goes right. Then WRITE.

**Copy it to another place:** press **COPY**, choose the place with GROUP, BANK and 1 to 8, and press **WRITE**. What was there before is replaced. ESCAPE leaves without copying. COPY does nothing while you are in Edit. So to keep the old patch and change a copy of it, copy first, then edit.

**What is not stored is lost:**

- Choosing another patch drops your changes, as on the original.
- **The app opens on A-1-1 every time.** Quitting it drops every change you did not WRITE. It remembers INPUT, INPUT LEVEL, OUTPUT and the MIDI pages.
- In a music program, the song keeps your sound, stored or not. WRITE only matters if you want to use it elsewhere.

**Your patches are in one file,** shared by the app and the plugin:

| | |
|---|---|
| Mac | `~/Library/Application Support/Rack Eight/patches.xml` |
| Windows | `%APPDATA%\Rack Eight\patches.xml` |

Copy that file and you have a backup. Put it back, and your patches are back. It appears the first time you press WRITE. Some music programs keep their plugins in a box of their own. In those, the plugin has a file, and patches, of its own.

**RESTORE FACTORY PATCHES,** in the drawer, puts back all 128. It asks first: it says how many of your own will go, and you have to click again within five seconds. Your patches stay on the computer next to the file, as `patches-before-restore-` and the date. To get them back, quit Rack Eight and your music program, and rename that file to `patches.xml`.

**What the display may tell you:**

| Display | Meaning |
|---|---|
| `WRITING....` or `COPYING....` | Stored |
| `NOT SAVED!` and `FILE IS BUSY` | Another program is storing a patch at this moment. Press WRITE again |
| `NOT SAVED!` and `CAN'T WRITE FILE` | The computer does not allow it, or the disk is full. Your sound is still there to try again |
| `NOT SAVED!` and `NEEDS NEWER APP` | A newer Rack Eight made your patch file. Update this one |
| `PATCH FILE BAD` and `FACTORY PATCHES` | Your patch file makes no sense, so you see the factory's. The next WRITE keeps the bad file as `patches-damaged-` and the date, and starts a new one |
| `MUTED` | The mute pedal is down |

## 5. Sounds to try

**One effect at a time:** Tight Double **A-8-2**, Long Delay **A-8-3**, Slapback Echo **A-8-4**, Digital Chorus **A-8-5**, Vibrato **A-8-6**, Flange **A-8-7**. **A-8-8** is your guitar with every effect off.

**Whole sounds:** Tune Up? **A-1-1**, Rock Out! **A-1-2**, Funky! **A-1-3**, Passing Phase **A-1-4**, Lead Guitar 2 **A-1-5**, Country Pickin **A-2-2**.

Many patches are quieter than the plain guitar when you play hard. That is how the original's makers set them.

**What I most need your ears for:**

1. **The chorus's RATE, DEPTH and PRE DELAY.** Nobody has published what these knobs do in seconds, so they are guesses. Do Digital Chorus, Vibrato and Flange sound like their names? Too fast, too slow, too deep, too shallow?
2. **Dynamic Filter.** Play softly, then hard. Does it open and close with your picking the way you expect? The original's maker published no figures for it.
3. **Compressor.** With SUSTAIN high, does a held note fade slowly and evenly?
4. **DRIVE and DIST low against high.** Do they build up evenly as you turn them, or does it all happen at one end?
5. **Changing patches while a note rings.** Do you ever hear a click?
6. **The panel.** Does it look and work like the rack in your photos? What is in the wrong place?

**These are not faults:** turning D.TIME silences the echo for a moment, and F.BACK at 100 repeats for a long time. Both are as in the original.

Please also note anything that crackles, clicks or feels late under your fingers, and which computer and interface you used.

## 6. Pedals

You need a MIDI foot controller, or an expression pedal connected to one.

**Which programs pass pedals on:**

| | |
|---|---|
| The app | Yes. Tick your controller under **Options**, **Audio/MIDI Settings**, **Active MIDI inputs** |
| VST3, for example in Ableton Live or Cubase | It should. Send the controller's MIDI to the track or plugin the way your program wants it. Not tried in a real program yet |
| Logic and GarageBand | Probably not: Logic sends MIDI only to another kind of plugin. Every control can still be automated |

**What they do:**

- **Patches:** MIDI program 0 is A-1-1, 7 is A-1-8, 8 is A-2-1, 64 is B-1-1 and 127 is B-8-8. Many controllers count from 1. Then 1 is A-1-1 and 128 is B-8-8.
- **The expression pedal** is controller 16. It moves one control, a different one in each patch if you like. Choose it with EDIT, the page **EV-5 PARAMETER**, VALUE, the dial, and WRITE. In most patches it is OFF. A-4-1 to A-4-8 have one from the factory. Try **A-4-1**.
- **The mute pedal** is controller 80. The rack is silent while it is down, also when you change patches by foot. Choosing a patch on the panel ends it.

A pedal's movement is a change like any other: it is stored only if you press EDIT and then WRITE.

**If your pedals send other numbers:** press **MIDI** and turn the dial to EXPRESSION PEDAL or MUTE PEDAL. Press **VALUE**, move the pedal, and press **MIDI** to keep it. The other two pages are MIDI CHANNEL, and OMNI ON/OFF. With OMNI on, Rack Eight listens to every channel.

The app remembers these pages, and so does each song. They are not part of a patch.

## 7. How much of the computer it uses

With all eight effects on it takes between a third and a half of one processor core. That is more than the quarter this project aims for, but well below the point where the sound breaks up. Most patches take 10 to 25%. The overdrive and the phaser are the heaviest. An effect that is off takes little.

Set your interface to 44.1 or 48 kHz. At 96 kHz the calculation has more to do, and with everything on it can fall behind.

If you hear crackling, choose a 256-sample buffer first. If that does not help, tell me which computer you use and which effects were on.

## 8. What is measured and what is a guess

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

## 9. Back up a real rack

Only for owners of the original rack. The app asks it for its 128 patches and saves them on your computer. **Nothing on the rack changes:** the app only sends questions. This has not been tried on a real one yet, so yours may be the first.

**Connect it:**

1. You need a MIDI interface with an IN and an OUT. Connect the rack's MIDI OUT to the interface's IN, and the rack's MIDI IN to the interface's OUT.
2. Set the switch on the back of the rack to **MIDI IN**. Its own foot controller does not work while the switch is there, so put it back afterwards.
3. Switch the rack on.

**Copy the patches:**

1. Open the app, not the plugin. Click **ALL KNOBS**, then **BACK UP A REAL RACK**.
2. Choose your interface in both lists. If it is the only one, it is chosen already.
3. Press **START**. The app finds the rack's MIDI channel by itself, and the copy takes about 15 seconds.
4. When it says `All 128 patches are saved.`, click **SHOW THE FILES**.

**If the rack does not answer,** check the cables: OUT goes to IN, both ways. Or leave the window open and send the patches from the rack: press MIDI, turn the dial to BULK DUMP, press VALUE, turn to ALL, press MIDI, then WRITE.

Each copy has a folder of its own, named after the date and time:

| | |
|---|---|
| `patches.syx` | All 128 patches. Any program for MIDI "SysEx" files can read it. It is only there if every patch arrived whole |
| `log.txt` | Everything the app and the rack said to each other |

Please send me both files, also if it did not work: the log shows why.

The app cannot send patches back to the rack yet. That comes next.
