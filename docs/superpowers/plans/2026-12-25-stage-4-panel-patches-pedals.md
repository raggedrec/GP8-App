# Stage 4: The Complete Panel, 128 Patches and Pedals, Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The app and plugin work like the rack: pick one of 128 patches, edit it with the buttons and the dial, name it, store it, copy it, and change patches and controls with your feet.

**Architecture:** A `Patch` is eight switches, 27 values, a pedal target and a name. One table of controls feeds the factory patches, the patch file, the pedal and the panel's pages. The processor loads patches into the settings it already has, so sound, automation and old songs keep working. The rack's buttons are a small state machine without any drawing, and the panel only draws it.

**Tech Stack:** C++20, CMake 3.22+, JUCE 9.0.7, Catch2 3.16.1, pluginval 1.0.4, GitHub Actions. Nothing new.

**Spec:** `docs/superpowers/specs/2026-12-24-gp8-digital-unit-design.md`. **Every factory patch:** `plugin/factory-patches.csv`, copied and checked while planning.

## Global Constraints

- All Global Constraints of stages 1 to 3 still hold: formats, starts muted, safe ceiling, no Roland names in view, no allocation, locks or files on the audio thread.
- The effects themselves do not change. `tests/reference/` and everything in `unit/` stay as they are.
- No new parameters, and no parameter changes its ID, range or default. Songs from every earlier version open unchanged.
- The display is 2 lines of 16 characters. Patch names have up to 16, from the rack's own 96: ASCII 32 to 125 with `¥` at 92, then `→` at 126 and `←` at 127.
- No test may ever read or write the player's own patch file.
- Nothing is sent out over MIDI, and there is no BULK DUMP page.

## Choices for the owner

The spec leaves these open. Each is this plan's pick and easy to change now.

1. **The app opens on A-1-1 every time,** as the spec says, so edits you did not WRITE are gone when you quit, as on the rack. INPUT, INPUT LEVEL, OUTPUT and the MIDI settings are remembered. In a music program the song keeps your edits.
2. **A new plugin starts on A-1-1 too,** instead of a bare overdrive.
3. **Logic and GarageBand will probably not pass pedals on.** They use the AU version, and Logic only sends MIDI to a different kind of AU. Changing the kind would stop older songs from finding the plugin. Logic can still list the 128 patches and automate every control. Pedals work in the app and in the VST3.
4. **Two pages are added under MIDI,** EXPRESSION PEDAL and MUTE PEDAL. Open one with VALUE and move a pedal to assign it.
5. **Touching a knob in the "All knobs" drawer opens that control's Edit page,** so WRITE stores it and ESCAPE drops it.
6. **"Restore factory patches" asks by turning into SURE?** and needs a second click. It keeps a copy of your own patches next to the file.

## Review Focus

Things a player will hit that the spec implies but does not spell out, most likely first. Each has a test in the task named.

1. A song saved with edits that were never written, reopened in a program that sends the patch number again: the edits are still there. (Task 3)
2. Two programs storing patches at the same moment, a damaged patch file, or one that cannot be written: nothing is lost, and the panel never says it stored something it did not. (Tasks 2 and 5)
3. A song from 0.3.0 or earlier: opens with its own sound, not with A-1-1's. (Task 3)
4. Changing patches while a note rings, or exporting a song with a pedal sweep: no click, and the export sounds like the live take. (Tasks 3 and 4)
5. Names with all 16 places used, only spaces, or `"`, `&`, `<`, `¥`, `→`, `←`: come back exactly after storing, reopening and copying. (Tasks 2 and 6)

## What planning already settled

Do not reopen without new evidence.

- **The charts are copied and checked.** Both were read from the scan, compared by script, and compared again with the scan by eye. The same sound has the same settings in both groups except in seven sounds, where Roland's charts really differ. Task 1 lists them and a test keeps them.
- **Changing patches needs no fade.** 128 jumps between factory patches were played through the finished engine in the middle of a 200 Hz note. Compared with the biggest step that either sound makes by itself, 118 stayed under 1.5 times and the worst was 2.4. Muting for 10 to 40 ms around the change barely helped, because the rest is the new sound settling and old echoes coming round, not a switch clicking.
- **How a program change arrives.** The app gets it as MIDI. A VST3 host turns it into JUCE's "Program" parameter, which exists once `getNumPrograms()` is above 1, and JUCE calls `setCurrentProgram` only when the number differs from `getCurrentProgram()`. So a song reopens safely if `getCurrentProgram()` is right as soon as `setStateInformation` returns. JUCE does this on the window's side, so a program change drawn as automation may not reach an export. Controllers do: JUCE turns them into MIDI for the audio thread.
- **An AU keeps its type** (`aufx`) with MIDI input on, because `AU_MAIN_TYPE` is set in `CMakeLists.txt`.
- **The manual's displays:** `2.COMPRESSOR` over `ATTACK      = 50`, `MIDI CHANNEL` over `CHANNEL     =  1`, `OMNI ON/OFF` over `OMNI        = ON`. The first decimal point lights in Edit, Copy and MIDI, both in Value. BANK pressed again cancels the wait.

## File Structure

| Path | Responsibility |
|---|---|
| `plugin/factory-patches.csv` | The 128 patches. Done |
| `plugin/Patch.h/.cpp` | The table of controls and effects, one patch, the factory's 128 |
| `plugin/PatchBank.h/.cpp` | The player's own patches in one file, shared by every copy of Rack Eight on the computer |
| `plugin/PluginProcessor.*` | Loads, remembers and stores patches; pedals; the host's list of programs |
| `plugin/FrontPanel.h/.cpp` | What the buttons and the dial do, and what the display says. No drawing |
| `plugin/DotMatrix.*` | All 96 characters, and flashing |
| `plugin/RackEditor.*` | Draws the rack, the strip and the drawer |
| `tests/PatchTests.cpp`, `tests/PatchBankTests.cpp`, `tests/FrontPanelTests.cpp` | One for each new part |

**Before Task 1:** the working tree holds a finished change that is not committed: single inputs in the settings window (`cmake/Dependencies.cmake`, `docs/TRYING-IT.md`, `tests/PanelTests.cpp`). Commit it by itself first, as `feat: single inputs in the settings window`, because later tasks touch two of those files. Then commit this plan and the CSV.

---

### Task 1: One patch, and the factory's 128

**Files:**
- Create: `plugin/Patch.h`, `plugin/Patch.cpp`, `tests/PatchTests.cpp`
- Modify: `CMakeLists.txt`: the new sources and test; the CSV joins the font in `juce_add_binary_data`, whose target becomes `PanelData`

**Interfaces, all in `plugin/Patch.h`:**

```cpp
struct Control { const char *id, *label; int effect; };         // effect 0 to 7, or 8 for MASTER VOLUME
extern const std::array<Control, 27> kControls;                 // pedal number = index + 1, in the spec's order
struct EffectInfo { const char *on, *title, *shortName; };      // "cs_on", "2.COMPRESSOR", "COMP"
extern const std::array<EffectInfo, 8> kEffects;

struct Patch {
    std::array<bool, 8> on{};
    std::array<float, 27> values;                               // in the settings' own units. Switches are 0 or 1
    int pedal = 0;                                              // 1 to 27, or 0 for none
    std::string name;                                           // no spaces at the end
    Patch();                                                    // every effect off, every value where a dash starts it
    bool operator==(const Patch&) const = default;
};
constexpr int kPatches = 128;
const std::array<Patch, kPatches>& factoryPatches();
std::string slotName(int slot);                                 // 0 is "A-1-1", 127 is "B-8-8"
std::string tidyName(std::string name);                         // other characters become spaces, 16 at most, no spaces at the end
std::string pedalName(int pedal);                               // "OFF", "FILT CUTOFF FREQ", "MASTER VOLUME"
unit::Knobs knobsFor(const std::array<bool, 8>& on, const std::array<float, 27>& values);  // the socket stays OUTPUT
```

- Titles are the lid's names with their number: `1.DYNAMIC FILTER 2.COMPRESSOR 3.OVER DRIVE 4.DISTORTION 5.PHASER 6.EQUALIZER 7.DIGITAL DELAY 8.DIGITAL CHORUS`. Short names: `FILT COMP OD DIST PHASER EQ DELAY CHORUS`.
- Labels: `SENS`, `CUTOFF FREQ`, `Q`, `UP/DOWN`, `ATTACK`, `SUSTAIN`, `TONE`, `DRIVE`, `TURBO`, `TONE`, `DIST`, `RATE`, `DEPTH`, `RESONANCE`, `HI.LEVEL`, `MID.LEVEL`, `LO.LEVEL`, `OUT LEVEL`, `E.LEVEL`, `D.TIME`, `F.BACK`, `RATE`, `DEPTH`, `E.LEVEL`, `PRE DELAY`, `F.BACK`, `LEVEL`.
- A dash in the chart is 50, also for D.TIME, 0 for the three equalizer bands, UP, and TURBO OFF.

- [ ] **Step 1: Write the failing tests:**
  - `"there are 128 factory patches, each with a name that fits the display"`: 1 to 16 characters each, equal to its own `tidyName`; every value inside the range of its setting in `RackProcessor::params`; every title, label and `pedalName(0…27)` at most 16 long.
  - `"factory patches are what the charts say"`: A-1-1 is `Tune Up?`, effects 2, 6, 7 and 8 on, compressor 100 100, equalizer 20 10 −3 73, delay 74 251 57, chorus 52 40 75 100 62, volume 19, filter 50 50 50 UP, overdrive 50 50 OFF; A-2-6 `Vocoder Guitar` has the overdrive off; B-8-8 is `BYPASS` with everything off and volume 70; A-4-1 to A-4-8 have pedals 2, 12, 18, 27, 11, 20, 21, 18, and only those and B-2-5 to B-3-4 have one.
  - `"the two charts agree, except where Roland's really differ"`: for each name in group A, compare with the same name in B. All 64 names are in both, and exactly these values differ:

| Sound | Slots | Group A | Group B |
|---|---|---|---|
| Rock Out! | A-1-2, B-4-8 | DIST TONE 51; HI −6; delay 62 300 55; chorus 26 15 100 65 27 | 53; −1; 59 300 54; 23 17 100 88 27 |
| Passing Phase | A-1-4, B-6-3 | OUT LEVEL 68 | 70 |
| Doubled Strat | A-2-7, B-7-6 | delay E.LEVEL 74 | 82 |
| Chorus Overtone | A-3-5, B-5-4 | D.TIME 272; chorus DEPTH 53; volume 21 | 0; 45; 24 |
| Tubular Rock | A-5-7, B-8-5 | OUT LEVEL 65 | 60 |
| Jazz Standard | A-6-3, B-8-7 | compressor 0 27, equalizer −10 −1 20 100, delay 50 40 60 on; filter off | only the filter on, 0 0 0 DOWN |
| Flange | A-8-7, B-2-4 | PRE DELAY 1 | 2 |

  - `"a patch reaches the right knobs"`: `knobsFor` on 27 different values gives each one to its own field of `unit::Knobs`.
- [ ] **Step 2: Run** `cmake --build build --parallel && build/plugin_tests`. Expected: it does not compile, `Patch.h` is missing.
- [ ] **Step 3: Implement.** Read the CSV once into a static array. A line that does not have 12 fields stops a debug build (`jassert`); the tests cover the rest.
- [ ] **Step 4: Run** `build/plugin_tests`. Expected: pass.
- [ ] **Step 5: Commit** `feat: the 128 factory patches`

### Task 2: The patch file

**Files:** Create `plugin/PatchBank.h`, `plugin/PatchBank.cpp`, `tests/PatchBankTests.cpp`. Modify `CMakeLists.txt`.

**Interfaces:**

```cpp
class PatchBank {                                      // from any thread but the audio thread
public:
    Patch read(int slot);                              // the player's own, or the factory's
    juce::Result write(int slot, const Patch& patch);  // a failure's text fits the display: 16 letters at most
    int written();                                     // how many slots the player has stored
    juce::Result restoreFactory();
    bool damaged();                                    // the file is there but makes no sense
    static juce::File file();
    static void useFile(juce::File other);             // for the tests
};
```

Used through `juce::SharedResourcePointer<PatchBank>`, so all plugins in one program share one, with a `CriticalSection` inside. An `InterProcessLock` keeps other programs out. Inside one program every write comes from the message thread.

- **Where:** `Rack Eight/patches.xml` in `userApplicationDataDirectory`, under `Application Support` on a Mac.
- **What:** `<PATCHES version="1">` with one `<PATCH slot="A-1-1" name="…" pedal="0" on="2 6 7 8" cs_attack="100" …/>` for each slot the player stored, all 27 values by ID. The factory's patches are not in it. Reading clamps values to their range, tidies names, and starts a missing value where a dash would.
- **Writing:** take the lock (2 s at most, else `FILE IS BUSY`), read the file again, change the one slot, write through `juce::TemporaryFile`. Any other failure is `CAN'T WRITE FILE`.
- **A damaged file** reads as the factory's patches and is left alone until the next write, which first renames it `patches-damaged-<date and time>.xml`. If that rename fails, the write fails.
- **A file with a higher version** is read as far as it makes sense and never written: `NEEDS NEWER APP`.
- **`restoreFactory`** renames the file `patches-before-restore-<date and time>.xml`.
- Keep what was read until the file's time or size changes. File times count in whole seconds, so mark it: `// shortcut: misses another program's second write within one second, watch the file if that ever matters`.

- [ ] **Step 1: Keep tests away from the player's file.** A Catch2 listener in `tests/PatchBankTests.cpp` calls `PatchBank::useFile` with a file in a fresh temporary folder in `testRunStarting`, for the whole of `plugin_tests`, and deletes the folder at the end. `ctest` runs each test as its own program, so the folder's name must be unique. Test `"the tests never touch the player's own patches"`: `file()` is not inside `userApplicationDataDirectory`.
- [ ] **Step 2: Write the failing tests:**
  - `"a stored patch comes back exactly, and the others stay the factory's"`, also through a second `PatchBank`.
  - `"every name comes back exactly"`: all 96 characters in names of 16, `"&<>'¥→← x"`, and one of only spaces, which comes back empty.
  - `"two programs storing at once lose nothing"`: the test starts two copies of `plugin_tests` with `juce::ChildProcess`, each running the hidden test `[.child]`, which stores 32 slots of its own in the file named by the environment variable `RACK_EIGHT_TEST_PATCHES`. Then this one reads all 64. Two threads would prove nothing: on a Mac and on Linux, JUCE's lock only keeps other programs out.
  - `"a damaged file is kept, not overwritten"`: for an empty file, half a file, and plain text: `damaged()`, factory patches, then one write leaves the old bytes in `patches-damaged-*.xml` and the new patch readable.
  - `"a file that cannot be written says so"`: a folder in the file's place gives `CAN'T WRITE FILE`, and the slot still reads as the factory's patch.
  - `"a newer file is read but never written"`: `version="2"`.
  - `"values out of range are pulled in"`: 500, −3, `nan` and `abc` for `cs_attack`.
  - `"restoring keeps a copy"`: `written()` goes from 3 to 0, the copy holds the three.
- [ ] **Step 3: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 4: Implement, and run** again. Expected: pass.
- [ ] **Step 5: Commit** `feat: your own patches, shared by the app and the plugins`

### Task 3: Loading, storing, and the song

**Files:** Modify `plugin/PluginProcessor.h`, `plugin/PluginProcessor.cpp`, `tests/ProcessorTests.cpp`, `tests/PanelTests.cpp`.

**Interfaces, public in `RackProcessor`:**

```cpp
int slot() const noexcept;
Patch current() const;                       // what you hear now, edits included
void loadPatch(int slot);                    // drops edits. Message thread
juce::Result writePatch(int slot);           // stores current() there. Changes nothing you hear
void rename(const std::string& name);
void setPedal(int pedal);                    // 0 to 27
int loads() const noexcept;                  // counts up with every patch or song loaded
PatchBank& patches();
```

- The eight arrays of settings become `std::array<Setting, 8> on` and `std::array<Setting, 27> values`, filled from Task 1's tables. `knobs()` goes through `knobsFor`.
- `loadPatch` sets the 35 settings with `setValueNotifyingHost`, then name and pedal target, then tells the host with `updateHostDisplay(ChangeDetails().withProgramChanged(true))`. It leaves POWER, INPUT, INPUT LEVEL, OUTPUT and the MIDI settings alone. An atomic `loading` is set around it and around `setStateInformation`; while it is set, the audio thread keeps the knobs it has, so no block plays half a patch.
- The constructor calls `loadPatch(0)`.
- Programs: 128, named `A-1-1 Tune Up?`, with 92, 126 and 127 shown as `¥ → ←`. `setCurrentProgram` with the current slot does nothing.
- The song: `getStateInformation` adds `slot`, `name` and `pedal` as properties of the saved tree. `setStateInformation` reads them back with the same limits as the patch file. A song without them is older: slot A-1-1, name `No Name`, no pedal. Missing settings still go to their defaults, as now.
- `Host` in `ProcessorTests.cpp` and `Panel` in `PanelTests.cpp` put every setting back to its default after making their processor, so all existing tests keep their starting point.

- [ ] **Step 1: Write the failing tests:**
  - `"a new song starts on A-1-1"`, on a fresh `RackProcessor`: `current() == patches().read(0)`, slot 0. It replaces `"a new song starts with only the overdrive on"`; that list of defaults stays, as `"no setting has changed its default"`.
  - `"each of the 128 patches loads as it is stored"`: for every slot, `current() == factoryPatches()[slot]`.
  - `"loading a patch leaves the inputs, the output and POWER alone"`.
  - `"a stored patch is there for every other copy"`: change three settings, `writePatch(5)`, and a second `RackProcessor` loads slot 5 with the same `current()`.
  - `"a song reopens with edits that were never stored"`: load 9, change `cs_attack`, `rename("Mine")`, `setPedal(27)`, save, reopen in a new processor, then call `setCurrentProgram(9)`: `current()` is the edited one. Then store something else in slot 9 and reopen the song: still the edited one.
  - `"a song made with 0.3.0 opens unchanged"`: a saved state with every setting moved and no `slot`: settings as saved, name `No Name`. The two older tests of this kind also check the name.
  - `"a song with nonsense in it still opens"`: `slot="900"`, `pedal="-4"`, a name of 40 letters.
  - `"the host's list has all 128"`: 128 names, the first `A-1-1 Tune Up?`, the last `B-8-8 BYPASS`; `setCurrentProgram(127)` loads it.
  - `"changing patches while a note rings makes no click"`: six jumps, the worst from planning: A-6-2 to A-3-1, A-2-3 to A-5-5, A-6-7 to A-7-2, A-3-5 to A-1-7, A-3-6 to A-8-5, A-6-4 to A-7-6. A 200 Hz sine for 0.7 s, then the change, then 0.9 s. The biggest step is at most 3 times the biggest that either sound makes alone from the start of the note.
  - `"patches can be loaded while another thread plays"`, tagged `[threads]`: one thread plays a chord while this one loads all 128: every sample finite and under the ceiling.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement, and run** again. Expected: pass, with no other test changed.
- [ ] **Step 4: Commit** `feat: patches load, store and travel with the song`

### Task 4: Pedals

**Files:** Modify `CMakeLists.txt` (`NEEDS_MIDI_INPUT TRUE`), `plugin/PluginProcessor.h`, `plugin/PluginProcessor.cpp`, `tests/ProcessorTests.cpp`.

**Interfaces, public in `RackProcessor`:**

```cpp
struct Midi { int channel = 1; bool omni = true; int expression = 16, mute = 80; bool operator==(const Midi&) const = default; };
Midi midi() const noexcept;
void setMidi(Midi midi) noexcept;
int takeController() noexcept;               // the number of the last controller that moved, once, or -1
bool muted() const noexcept;
void followMidi();                           // what the 60 Hz timer calls, and the tests
```

- `acceptsMidi()` is true. With OMNI ON every channel counts, otherwise only `channel`.
- `play()` works through the block in pieces: up to each message, then the message, then on. So a sweep sounds the same at any buffer size.
- **Program Change** 0 to 127 leaves the slot in an atomic, ends a mute and forgets the pedal's position. The timer loads the slot. It works with POWER off too.
- **Expression pedal:** its position goes into an atomic and moves the patch's control at once, in `knobs()`. 0 is the control's lowest value and 127 its highest, over the setting's own range; UP/DOWN and TURBO flip at 64. The timer then moves the setting itself to match, inside a change gesture so a host can record it, and clears the atomic if it has not moved again. After that the last thing moved wins.
- **Mute pedal:** 64 and up silences the rack's sound with a 10 ms fade like `powerFade`, below 64 brings it back. Not saved. `loadPatch` from the panel or the host ends it too. With POWER off, or bypassed by the host, the guitar still passes.
- `getStateInformation` adds `channel`, `omni`, `expression` and `mute_pedal`. Missing ones are 1, ON, 16 and 80.

- [ ] **Step 1: Write the failing tests.** `Host::play` gets an optional function that adds messages for each block.
  - `"program changes 0 to 127 are A-1-1 to B-8-8"`: 0, 63, 64 and 127 on channel 5 with OMNI ON; the same with OMNI OFF and channel 1 do nothing; on channel 1 they load.
  - `"the pedal moves the control the patch chose"`: A-4-6 (D.TIME): positions 0, 64 and 127 give 0, 504 and 1000 ms; A-4-4 (volume); A-1-1 (none) changes nothing. Another controller number does nothing.
  - `"a pedal sweep sounds the same at any buffer size"`: A-4-1, a sweep over one second, in blocks of 32 and of 1024 without calling `followMidi`: at most 1e-3 of full scale apart.
  - `"the last thing moved wins"`: pedal, `followMidi`, then the setting by hand: the hand's value stays through ten more blocks.
  - `"a pedal moved right after a program change moves the new patch"`, both in the same block.
  - `"the mute pedal silences both outputs without a click"`: 127 then 0, `largestStep` at most 1.5 times the note's own; a patch change ends it; POWER off lets the guitar through.
  - `"the song remembers the MIDI settings"`.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement, and run** again. Expected: pass.
- [ ] **Step 4: Check the AU kept its type:** `plutil -p "build/RackEight_artefacts/Release/AU/Rack Eight.component/Contents/Info.plist" | grep '"type"'`. Expected: `aufx`.
- [ ] **Step 5: Commit** `feat: patches, expression and mute by pedal`

### Task 5: The buttons and the dial: play, choose, edit, store

**Files:** Create `plugin/FrontPanel.h`, `plugin/FrontPanel.cpp`, `tests/FrontPanelTests.cpp`. Modify `CMakeLists.txt`.

**Interfaces:**

```cpp
class FrontPanel {
public:
    enum class Key { edit, value, midi, group, write, escape, copy, bank, n1, n2, n3, n4, n5, n6, n7, n8 };
    explicit FrontPanel(RackProcessor& rack);
    void press(Key key);
    void turn(int steps, bool fast = false);  // to the right is more. Fast moves D.TIME by 10 ms a step
    void open(int control);                   // the drawer touched control 0 to 26: Edit, on its page
    void openEffects();                       // or an effect's switch: Edit, on EFFECT ON/OFF
    void tick();                              // 30 times a second
    struct View {
        std::array<std::string, 2> lines;     // 16 characters each
        char group; int bank, number;         // 'A' or 'B', 1 to 8
        bool firstPoint, secondPoint, bankFlashes;
        int flashFrom, flashLength;           // the part of the bottom line that flashes, or length 0
        bool operator==(const View&) const = default;
    };
    View view() const;                        // with POWER off: spaces, group ' ', bank and number 0
};
```

- **Bottom line in Play:** `* 2 * * * 6 7 8 `, or `     MUTED      ` while the mute pedal is down. Every change with POWER off is ignored.
- **A value's line:** the label, spaces, `=`, and the value right-aligned to column 16. The value's field is 3 wide, 4 for UP/DOWN, and 6 for D.TIME, which ends in `ms`.
- **Pages in Edit:** EFFECT ON/OFF, the controls of the effects that are on in the rack's order, MASTER VOLUME, EV-5 PARAMETER, NAME EDIT. The dial stops at both ends. EDIT opens the first page.
- **Value:** EDIT or VALUE keeps the change and goes back to the page. ESCAPE puts back what was there when VALUE was pressed. WRITE keeps it and stores. GROUP, BANK, COPY and MIDI do nothing, nor do 1–8 except on EFFECT ON/OFF.
- **Edit:** ESCAPE reloads the patch and returns to Play. GROUP, BANK and 1–8 choose a patch as in Play, which drops the edits. EDIT, COPY and MIDI do nothing.
- **WRITE** in Play does nothing. From Edit it stores in the patch's own slot at once, shows `WRITING....` for 20 ticks, then Play. If it fails: `NOT SAVED!` over the reason for 90 ticks, then back to Edit with the edits still there. The same goes for COPY, back to choosing a destination.
- **BANK** in Play or Edit: the bank digit flashes. 1–8 loads that bank with the same number, BANK or ESCAPE cancels, GROUP switches group and cancels.
- `tick()` notices from `loads()` that a patch or song came from outside, and returns to Play. A key pressed during a message ends the message first.
- With a damaged patch file it starts with `PATCH FILE BAD` over `FACTORY PATCHES` for 90 ticks.

- [ ] **Step 1: Write the failing tests** as tables of keys and what the display then says, starting from A-1-1:

```cpp
TEST_CASE("the panel edits and stores as on the rack") {
    Rig r;  // a RackProcessor and its FrontPanel
    CHECK(r.lines() == Lines{"Tune Up?        ", "* 2 * * * 6 7 8 "});
    r.press(Key::edit);
    CHECK(r.lines() == Lines{"EFFECT ON/OFF   ", "* 2 * * * 6 7 8 "});
    CHECK(r.points() == std::pair{true, false});
    r.turn(1);
    CHECK(r.lines() == Lines{"2.COMPRESSOR    ", "ATTACK      =100"});
    r.press(Key::value);
    CHECK(r.points() == std::pair{true, true});
    r.turn(-30);
    CHECK(r.lines()[1] == "ATTACK      = 70");
    CHECK(r.get("cs_attack") == 70.0f);  // heard at once
    r.press(Key::escape);
    CHECK(r.lines()[1] == "ATTACK      =100");
    r.press(Key::value);
    r.turn(-30);
    r.press(Key::edit);
    r.press(Key::write);
    CHECK(r.lines()[0] == "WRITING....     ");
    r.wait(20);
    CHECK(r.lines()[0] == "Tune Up?        ");
    CHECK(r.points() == std::pair{false, false});
    CHECK(r.rack.patches().read(0).values[4] == 70.0f);
}
```

  - `"every kind of value has its own line"`: `D.TIME   = 251ms`, `D.TIME   =1000ms`, `UP/DOWN    =DOWN`, `UP/DOWN    =  UP`, `TURBO       = ON`, `LO.LEVEL    = -3`, `MASTER VOLUME` over `LEVEL       = 19`, `EV-5 PARAMETER` over `OFF`, `FILT CUTOFF FREQ` and `MASTER VOLUME`.
  - `"1 to 8 switch effects on the EFFECT ON/OFF page"`, and an effect switched off loses its pages.
  - `"EV-5 PARAMETER offers what is on"`: with A-1-1: OFF, the 14 controls of its four effects and MASTER VOLUME, 16 in all, and `current().pedal` follows.
  - `"GROUP, BANK and 1 to 8 choose a patch"`: from A-1-1, `6` gives A-1-6, GROUP B-1-6, BANK then `3` B-3-6; BANK twice and BANK then ESCAPE change nothing.
  - `"ESCAPE and another patch both drop edits"`.
  - `"a store that fails says so and keeps your edits"`: with a folder in the patch file's place.
  - `"a patch chosen by pedal or by the host closes Edit"`.
  - `"the drawer opens a control's page"`: `open(4)` gives ATTACK; `open(0)`, whose effect is off, gives EFFECT ON/OFF.
  - `"any keys in any order do no harm"`: 20,000 random presses and turns with a fixed seed: both lines stay 16 long, and every value in `current()` stays in its range.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement, and run** again. Expected: pass.
- [ ] **Step 4: Commit** `feat: the rack's buttons and dial`

### Task 6: Copying, naming and the MIDI pages

**Files:** Modify `plugin/FrontPanel.h`, `plugin/FrontPanel.cpp`, `tests/FrontPanelTests.cpp`.

- **COPY,** from Play only: `DESTINATION` over `GP-A BK-1 NB-1`, starting at the patch's own place. GROUP, BANK and 1–8 move the destination, and the group light and digits show it; nothing loads. WRITE stores what you hear there, shows `COPYING....` for 20 ticks and returns to the patch you copied from. ESCAPE and COPY leave. Pedals cannot choose a destination: a program change leaves Copy and loads.
- **NAME EDIT:** the page shows the name. In Value the letter at the cursor flashes, starting at the first. The dial steps through the 96 characters without going round. 7 and 8 move the cursor and stop at the ends.
- **MIDI,** from Play only, with the dial, VALUE, MIDI to keep and ESCAPE to restore. MIDI or ESCAPE on a page returns to Play. Pages: `MIDI CHANNEL` over `CHANNEL     =  1`; `OMNI ON/OFF` over `OMNI        = ON`; `EXPRESSION PEDAL` over `CONTROLLER  = 16`; `MUTE PEDAL` over `CONTROLLER  = 80`.
- **Assigning:** in Value on the last two pages, `tick()` takes the number from `takeController()`. What moved before VALUE was pressed does not count. The dial sets it too, 0 to 119. Both skip the number the other pedal has.

- [ ] **Step 1: Write the failing tests:**
  - `"COPY stores a patch in another place"`: from A-1-1: COPY, GROUP, BANK, 4, 2, WRITE; the display says `GP-B BK-4 NB-2` before WRITE and `COPYING....` after; B-4-2 equals A-1-1, and A-1-1 is still loaded.
  - `"leaving COPY changes nothing"`: with ESCAPE, with COPY and with a program change.
  - `"NAME EDIT writes any of the 96 letters"`: with keys and dial only, write `A&<"`, `¥`, `→`, `←` and nine more letters to fill all 16 places, store, load another patch, load it back.
  - `"a name of spaces shows as an empty line"`.
  - `"the MIDI pages set channel and OMNI"`, and ESCAPE in Value restores.
  - `"moving a pedal assigns it"`: controller 11 on the EXPRESSION page, 80 there is refused, and a pedal moved before VALUE is ignored.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement, and run** again. Expected: pass, the 20,000 random presses included.
- [ ] **Step 4: Commit** `feat: copy, name and MIDI pages`

### Task 7: The panel as the rack

**Files:** Modify `plugin/RackEditor.h`, `plugin/RackEditor.cpp`, `plugin/DotMatrix.h`, `plugin/DotMatrix.cpp`, `tests/PanelTests.cpp`.

**Interfaces:**
- `DotMatrix::setLines(lines, int flashFrom = 0, int flashLength = 0)`; the flashing part goes dark twice a second. Glyphs for characters 32 to 127. `displayLines` goes; its test moved to Task 5.
- Part IDs: `edit value midi group write escape copy bank key1`…`key8 dial group_a group_b digits display power`; on the strip `input_socket input_level meter output_socket mute all_knobs`; in the drawer the IDs of the settings, `df_on`…`dc_on`, `master_volume` and `restore`.

```
RACK EIGHT        GROUP  BANK NUM   1 DYNAMIC FILTER    [ Tune Up?         ]            POWER
GUITAR EFFECTS    A  B    1.   1.   ...                 [ * 2 * * * 6 7 8  ]
(o) INPUT
        EDIT  VALUE  MIDI  GROUP   1  2  3  4                      ( dial )
        WRITE ESCAPE COPY  BANK    5  6  7< 8>
---------------------------------------------------------------------------------------------
INPUT 1|2   INPUT LEVEL --|--  meter    OUTPUT NORMAL | LINE OUT    MUTED     ALL KNOBS v
---------------------------------------------------------------------------------------------
 the drawer: today's three rows, each effect with an ON switch by its title,
 MASTER VOLUME and RESTORE FACTORY PATCHES on the right
```

- 1100 wide. The rack is 228 high and the strip 50, so 278 closed. The drawer adds 402, today's rows as they are: 680 open. It is closed whenever a window opens. Opening it changes the window's height and its fixed shape, and keeps the width.
- Looks from the spec: black brushed metal, white lettering, WRITE in red, green seven-segment digits with their points, yellow group lights, red dot matrix. Compare with the owner's photos.
- The dial turns without end. Drag it up, down or round, use the wheel, or the arrow keys when it has focus: one step for 4 pixels, one notch or one press. Faster than 20 steps a second is `fast`.
- Touching a control in the drawer calls `FrontPanel::open` or `openEffects`. The 30 Hz timer calls `tick()` and draws `view()` when it changed.
- RESTORE FACTORY PATCHES turns into `SURE? 5 WILL GO` with the real number for 5 s. A second click restores, then loads the current slot again. With nothing stored it says `NOTHING TO DO`, and after a failure the reason.
- In the app, where the panel already sets MUTED at launch, it also calls `loadPatch(0)`.
- The display tells screen readers its two lines through `setDescription`.

- [ ] **Step 1: Write the failing tests:**
  - `"the keys on the panel are the rack's"`: clicks for A-1-1, GROUP, BANK, 3, EDIT, the dial by one step, VALUE, ESCAPE: the display shows what `FrontPanel` says.
  - `"the drawer is closed at first and shows every control when open"`: 278 high, then 680; all 27 controls and eight switches there, each clickable at 0.75, 1 and 2 times the size. It joins `"every control stays in view and clickable at any size"`, which runs closed and open.
  - `"each effect's switch in the drawer switches it"` replaces `"each key switches its own effect"`.
  - `"touching a knob opens its page"` replaces `"the display names the effect touched last"`.
  - `"the digits and lights show the patch"`: each of 1 to 8 looks different, and so do A and B.
  - `"all 96 letters can be told apart"`: every glyph but the space has dots, and no two are the same.
  - `"the dial works by drag, wheel and arrow keys"`.
  - `"restoring asks first"`: one click changes nothing; after 5 s a click asks again; two clicks restore.
  - `"the app opens on A-1-1"`: beside the test for MUTED, with a saved state of slot 9 and INPUT LEVEL −6; the level stays.
  - `"with POWER off the rack is dark and its keys do nothing"`.
  - The tests for screen reader names and Roland's names run with the drawer open, too.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** the whole suite. Expected: pass. Render the panel closed and open at 1x and 2x, in Play, Value, Copy and with POWER off, and look at each.
- [ ] **Step 5: Commit** `feat: the front of the rack`

### Task 8: Checks in real programs, builds and handover

**Files:** Modify `tools/bench.cpp`, `VERSION.txt` (0.4.0), `README.md`, `docs/TRYING-IT.md`, the spec (status, and what this stage settled). Create `docs/STAGE-4-DECISIONS.md`.

- [ ] **Step 1: Bench row** `Changing patches four times a second`, between `kTuneUp` and `kChorusOvertone`. Expected from `build/bench`: no unsolved samples, worst block under 100%, the other rows as in stage 3 within 2 points.
- [ ] **Step 2: Memory-checked build:** the whole suite with `-fsanitize=address,undefined`, and the tests tagged `[threads]` with `-fsanitize=thread`, in the background. Expected: all pass.
- [ ] **Step 3: pluginval** at strictness 7, which walks through all 128 programs. Expected: `SUCCESS`.
- [ ] **Step 4: On the owner's Mac,** after `bash tools/build_on_mac.sh` has installed it, with their yes: `auval -v aufx Rk8p Rk8a`. Expected: `AU VALIDATION SUCCEEDED`. If it complains that a new plugin does not start at its settings' defaults, stop and ask; do not change defaults, because old songs lean on them.
- [ ] **Step 5: By hand,** each written down with what happened: the app with a MIDI pedal or a virtual one from another program, ticked under Audio/MIDI Settings; Ableton Live with the VST3: program change, controller 16, a song saved with edits and reopened; Logic with the AU: the 128 patches in its list, whether a pedal arrives, and a song made with 0.3.0. What cannot be tried here goes in the guide as untested.
- [ ] **Step 6: Guide,** in plain words: choosing, editing, storing, naming, copying; the drawer; pedals, and which programs pass them on; where the patch file is and that copying it is the backup; what each display message means; that quitting the app drops what was not stored; that some programs keep plugins in a box of their own, where the patches are then separate.
- [ ] **Step 7: Commit** `docs: how to use patches and pedals`
- [ ] **Step 8: Ask the owner before pushing.** The new `VERSION.txt` starts the paid Mac and Windows builds. After a yes: push, wait for the checks on Linux, Mac and Windows. Expected: green.

## Final checks

Run: `ctest --test-dir build -j4` Expected: 100% passed.
Run: `git diff --stat 4c16d79 -- unit tests/reference` (the end of stage 3). Expected: nothing.
Run: `git grep -il "roland\|gp-8" -- plugin` Expected: only comments and tests, nothing a user can see.

Then one fresh reviewer reads the whole branch, with the Review Focus list above.
