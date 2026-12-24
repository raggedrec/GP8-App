# Trying Rack Eight, stage 1

This first version has one effect, the OVERDRIVE, with both of its circuits (Turbo OFF and Turbo ON). The other seven effects come later. "Rack Eight" is a placeholder name.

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

Click button **3** to switch the overdrive on and off. Double-click a knob to type a number. Alt-click a knob (Option-click on a Mac) to put it back where it started.

## 4. What to listen for

1. **Turbo OFF against ON.** These are two different circuits, not two amounts of the same thing. Is the difference as big as you would expect?
2. **DRIVE low against high.** Does it build up evenly as you turn it, or does it all happen at one end?
3. **TONE.** Do 0 and 100 go far enough? Too far?

Please also note anything that crackles, clicks or feels late under your fingers, and which computer and interface you used.

## 5. What is measured and what is a guess

- The circuits come from the original's schematics. With DRIVE at 100, both of them give the test levels its maker published. (The original has two small adjusters inside for exactly this, and ours are set the same way.)
- **How DRIVE behaves between 0 and 100 is an estimate.** It depends on a light-sensitive part whose exact curve nobody has published.
- **The -12 on the meter is an estimate** of how hard a guitar with strong pickups hits the real rack. If the overdrive feels too heavy all the time, try -18.
- **Very hot settings go further than the real rack.** Once the meter passes about -5, the real one's input amplifier would start distorting by itself. Ours does not do that yet.
- **MASTER VOLUME is a plain volume control for now.** Its real circuit comes in stage 3.
- Nobody has compared this with a real unit by ear yet. A few recordings from one would settle the estimates.
