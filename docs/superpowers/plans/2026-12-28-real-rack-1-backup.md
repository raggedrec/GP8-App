# Working With a Real Rack, Part 1: The Read-Only Backup, Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The app finds a real GP-8 over MIDI, copies its 128 patches into a file, and changes nothing on it. The owner's friend, who has one, runs it. Then version 0.5.0 goes to the testers and the web page goes live.

**Architecture:** Three layers. `RackMessages` turns bytes into patches and back and knows nothing about time or cables. `RealRack` asks, waits and asks again, and gets its messages and its clock from outside, so tests can play a rack. `RealRackWindow` holds the MIDI ports, saves the files and says what is happening.

**Tech Stack:** C++20, JUCE 9.0.7, Catch2 3.16.1. Nothing new.

**Spec:** `docs/superpowers/specs/2026-12-24-gp8-digital-unit-design.md`, whose "Not included" list Task 1 changes. **The rack's messages:** [the owner's manual](https://static.roland.com/assets/media/pdf/GP-8_OM.pdf), PDF pages 25 to 27, 33, 34 and 35. It is a scan: render the pages to read them. Never put it in the repository.

## The whole idea, in three versions

| Version | What it adds | What it sends to the rack |
|---|---|---|
| **0.5.0, this plan** | Backs up all 128 patches to a file | Only questions |
| 0.6.0 | The rack's patches in the app, and patches from the app to the rack, one or all | Patches, after a backup |
| 0.7.0 | Live editing: a knob in the app changes the rack at once. Changing patches on one side changes the other | The sound of the moment |

The last two get their own plan after the friend's test, because what the rack really does decides how they are built.

## Global Constraints

- **Nothing but requests goes to the rack.** Every message this version sends starts `F0 41 0n 13 11`. No code that sends patches exists yet.
- A backup is saved only when all 128 patches are complete and their checksums are right. Otherwise the app says how far it came and saves only the log.
- Only the app has this, not the plugins: music programs differ in what they pass on.
- The front panel does not change. This lives behind one button in the ALL KNOBS drawer.
- No Roland names in view. The window says "the rack".
- The sound, the settings, the patch file and old songs do not change. `unit/` and `engine/` stay as they are.
- MIDI arrives on a thread of its own. Nothing here touches the audio thread.
- No test touches the player's own files or, unless it is run by hand, a real MIDI port.
- The friend's backup is theirs. It never goes into the repository.

## Choices for the owner

1. **The web page goes live as soon as 0.5.0 has passed its checks on Mac and Windows,** as you asked. It does not mention the real rack until the friend's test has worked.
2. **The app finds the rack's MIDI channel by itself** by trying all 16. That takes about five seconds at most and saves a setting.
3. **If the rack does not answer,** the app waits for the rack to send its patches by hand, with BULK DUMP. So one visit to the friend is enough even if the manual is wrong about requests.
4. **A log of every message is saved with each try.** If something is odd, the friend sends the files and does not have to describe it.
5. **The switch fix** that is in main but not in 0.4.1 goes out with this version. So does the testers' guide without its first section, which only works for you.

## Review Focus

Most likely first. Each has a test in the task named.

1. Nothing answers, because the two cables are swapped, the switch on the back is not on MIDI IN, or the wrong port is chosen: the app says what to check and never hangs. (Tasks 2 and 3)
2. The rack answers in another shape than expected: one message for a patch, or one for each value. (Tasks 1 and 2)
3. A message arrives damaged, or the interface is unplugged halfway: ask again, then stop. A half backup never looks like a whole one. (Tasks 2 and 3)
4. Other messages arrive in between: clock, notes, patch changes, or another Roland device. (Tasks 1 and 2)
5. On Windows only one program can use a MIDI port, and the app itself may have it open for pedals. (Task 3)

## What planning already settled

- **Address.** The manual prints 14 bits, `mg bbbn nnpp pppp`: m is 1 for a stored patch, then the patch from 0 to 127, then the byte. On the wire that is two bytes of seven bits. The manual prints patch 128 as `3FC0`, whose lower half would not fit in a MIDI byte, so it has to be split this way. Only the friend's log proves it. So patch `s` is at `0x2000 + 64 × s`, sent as `address >> 7` and `address & 0x7F`.
- **Checksum.** Address, size or data, and checksum add up to 0 in the lowest seven bits.
- **Request:** `F0 41 <channel − 1> 13 11 <address, 2> <size, 2> <checksum> F7`. **Answer:** the same with `12`, and data in place of the size.

| Patch | Request on channel 1 |
|---|---|
| A-1-1 | `F0 41 00 13 11 40 00 00 32 0E F7` |
| A-1-2 | `F0 41 00 13 11 40 40 00 32 4E F7` |
| A-1-3 | `F0 41 00 13 11 41 00 00 32 0D F7` |
| B-8-8 | `F0 41 00 13 11 7F 40 00 32 0F F7` |

- **A patch is 50 bytes:**

| Byte | What |
|---|---|
| `00` | Effects 5, 6, 7, 8 in bits 0, 1, 2, 3 |
| `01` | Effects 1, 2, 3, 4 in bits 0, 1, 2, 3 |
| `02`–`14` | Controls 1 to 19 of `kControls`, 0 to 100. UP and TURBO ON are 100, DOWN and OFF are 0. HI, MID and LO are 0 to 100 here and −50 to 50 in the app |
| `15`, `16` | D.TIME: upper three bits, lower seven bits |
| `17`–`1D` | Controls 21 to 27 |
| `1E` | The pedal's control, 0 to 27 |
| `1F`, `20` | EXT CONTROL OUT 1 and 2, 0 or 100. **The app has no such setting, so the bytes themselves are kept** |
| `21`–`30` | The name, 16 letters |
| `31` | 0 |

- **A-1-1 as the factory made it,** with 50 where its chart has a dash: `F0 41 00 13 12 40 00 0E 02 32 32 32 64 64 64 32 32 00 32 32 32 32 32 46 3C 2F 49 4A 01 7B 39 34 28 4B 64 3E 13 00 00 00 54 75 6E 65 20 55 70 3F 20 20 20 20 20 20 20 20 00 7B F7`.
- **Unclear in the manual:** "Data of one parameter is sent at one time." It may mean one patch in a message, or one value. The reader puts each byte at its address and counts a patch as complete when all 50 have arrived, so both work.
- **Time:** the rack wants 20 ms between messages. With the answers and the pauses, all 128 patches take 10 to 15 seconds.
- **BULK DUMP on the rack:** MIDI, dial to BULK DUMP, VALUE, dial to ALL, MIDI, WRITE. It sends the 128 patches and the sound of the moment.

## File Structure

| Path | Responsibility |
|---|---|
| `plugin/RackMessages.h/.cpp` | The rack's bytes: requests, answers, patches, the backup file. No time, no ports |
| `plugin/RealRack.h/.cpp` | Finds the rack and reads the 128. No ports, no files |
| `plugin/RealRackWindow.h/.cpp` | The window, the MIDI ports and saving |
| `plugin/RackEditor.cpp` | One more button in the drawer |
| `tests/RackMessagesTests.cpp`, `tests/RealRackTests.cpp` | One for each of the first two. The window is tested in `tests/PanelTests.cpp` |
| `tests/FakeRack.h` | A rack that answers as the manual says, or badly on purpose |

---

### Task 1: The rack's messages

**Files:** Create `plugin/RackMessages.h`, `plugin/RackMessages.cpp`, `tests/RackMessagesTests.cpp`. Modify `CMakeLists.txt`, the spec.

**Interfaces, in `plugin/RackMessages.h`:**

```cpp
constexpr int kPatchBytes = 50;
struct RackImage {                                   // one patch, byte for byte as the rack keeps it
    std::array<std::uint8_t, kPatchBytes> bytes{};
    std::bitset<kPatchBytes> seen;
    bool whole() const { return seen.all(); }
};
using RackImages = std::array<RackImage, kPatches>;

struct RackAnswer { int channel, address; std::vector<std::uint8_t> data; };          // channel 1 to 16

juce::MidiMessage askFor(int slot, int channel);
std::optional<RackAnswer> answerIn(const juce::MidiMessage& message);                 // none if it is anything else, or damaged
void place(RackImages& images, const RackAnswer& answer);                             // ignores what is not a stored patch
Patch patchFrom(const RackImage& image);
juce::MemoryBlock backupOf(const RackImages& images, int channel);                    // 128 answers one after the other: a .syx file
std::optional<RackImages> imagesIn(const juce::MemoryBlock& backup);                  // none unless all 128 are whole
```

- `patchFrom` pulls values into their range and tidies the name, as `PatchBank` does. A switch is on from 50 up.
- `backupOf` uses the rack's own channel. Any MIDI librarian can read the file.

- [ ] **Step 1: Change the spec.** The first line under "Not included" becomes a section "Working with a real rack **[asked 2026-12-28]**" with the table of three versions above. "Nothing is sent out over MIDI" was stage 4's rule and ends here.
- [ ] **Step 2: Write the failing tests:**
  - `"requests are what the manual says"`: the four in the table, and A-1-1 on channel 7, which differs only in its third byte, `06`.
  - `"an answer becomes the factory's patch"`: the message for A-1-1 above gives `factoryPatches()[0]`.
  - `"every control comes from its own byte"`: 50 different bytes, each value checked by its ID; D.TIME `07 68` is 1000; HI `00`, `32`, `64` is −50, 0, 50.
  - `"an answer in any pieces fills the patch"`: 50 messages of one byte, in any order, equal one of 50; 49 are not whole.
  - `"other messages are not answers"`: a request, another model's number, another maker's, a wrong checksum, an empty one, one cut short, clock, a note, a program change.
  - `"nonsense is pulled in"`: every data byte `7F` gives values in range and pedal 0.
  - `"a backup comes back byte for byte"`: 128 images with different bytes, EXT CONTROL OUT included; a file with one patch missing or one byte changed gives none.
- [ ] **Step 3: Run** `cmake --build build --parallel && build/plugin_tests`. Expected: it does not compile, `RackMessages.h` is missing.
- [ ] **Step 4: Implement, and run** again. Expected: pass.
- [ ] **Step 5: Commit** `feat: read the real rack's messages`

### Task 2: Finding the rack and reading all 128

**Files:** Create `plugin/RealRack.h`, `plugin/RealRack.cpp`, `tests/FakeRack.h`, `tests/RealRackTests.cpp`. Modify `CMakeLists.txt`.

**Interfaces:**

```cpp
class RealRack {                                               // on one thread
public:
    enum class State { idle, finding, reading, listening, done, failed };
    explicit RealRack(std::function<void(const juce::MidiMessage&)> send);
    void start(double now);                                    // now is in milliseconds, here and below
    void receive(const juce::MidiMessage& message, double now);
    void tick(double now);
    void stop();                                               // back to idle

    State state() const;
    int channel() const;                                       // 1 to 16, or 0 if it has not answered
    int complete() const;                                      // how many patches are whole
    const RackImages& images() const;
    const juce::StringArray& log() const;                      // "   1234 ms  OUT  F0 41 …"
};
```

- **finding:** ask for A-1-1 on channel 1, then 2 to 16, 300 ms apart. The channel inside the first good answer is the rack's, whichever one was asked: a rack with OMNI on may answer to all. Then reading starts. No answer: **listening**.
- **reading:** ask for the first patch that is not whole, wait until it is and 25 ms have passed since the last message, then the next. 500 ms without a new message: ask again. After 3 tries for one patch: **failed**.
- **listening:** send nothing and place what comes. 3 s of silence after at least one good answer, and not all 128: **failed**.
- All 128 whole, however they came: **done**.
- `FakeRack` holds 128 images and a channel. It answers requests 20 ms later. It can answer in single bytes, damage every nth message, fall silent after n, ignore requests and dump by hand, or mix in clock and program changes.

- [ ] **Step 1: Write the failing tests,** with time as a plain number, so they take no time:
  - `"all 128 come over, byte for byte"`, on channels 1, 7 and 16, in one piece and in single bytes.
  - `"only requests are ever sent"`: over every test here, each message sent has `11` as its fifth byte.
  - `"never two questions within 20 ms of a message"`.
  - `"a damaged answer is asked for again"`: every 10th damaged, all 128 right in the end.
  - `"a rack that falls silent ends in failed"`: after 40 patches, within 2 s, `complete()` is 40.
  - `"no answer turns into listening, and a dump by hand completes it"`: the sound of the moment in the dump is ignored.
  - `"a dump by hand with a hole in it fails"`.
  - `"clock, notes and patch changes do no harm"`.
  - `"stop and start begins afresh"`.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: it does not compile.
- [ ] **Step 3: Implement, and run** again. Expected: pass.
- [ ] **Step 4: A way to compare a backup with the charts.** A hidden test `[.backup]` reads the file named by `RACK_EIGHT_BACKUP` and prints, for each slot, what differs from `factoryPatches()`: name, volume, pedal, which effects are on, and the controls of those that are. The charts say nothing about the others.
- [ ] **Step 5: Commit** `feat: read all 128 patches from a real rack`

### Task 3: The window

**Files:** Create `plugin/RealRackWindow.h`, `plugin/RealRackWindow.cpp`. Modify `plugin/RackEditor.cpp`, `tests/PanelTests.cpp`, `CMakeLists.txt`.

**Interfaces:**

```cpp
struct RackPorts {                                             // the computer's MIDI, or a test's
    virtual ~RackPorts() = default;
    virtual juce::Array<juce::MidiDeviceInfo> from() = 0, to() = 0;
    // An empty text is success. Messages arrive on any thread.
    virtual juce::String open(const juce::String& from, const juce::String& to,
                              std::function<void(const juce::MidiMessage&)> heard) = 0;
    virtual void send(const juce::MidiMessage& message) = 0;
    virtual void close() = 0;
};
std::unique_ptr<RackPorts> computersPorts(juce::AudioDeviceManager& devices);
class RealRackWindow : public juce::Component, private juce::Timer {
public:
    RealRackWindow(std::unique_ptr<RackPorts> ports, juce::File folder);
};
```

- **The button:** `real_rack` in the drawer, only in the app, at `{kRightCentre - 74, kFirstRow + kRowHeight + 34, 148, 46}`, drawn as RESTORE is. It says `BACK UP A REAL RACK` and opens the window as a plain dialog, like the audio settings.
- **In the window:** two lists, `MIDI from the rack` and `MIDI to the rack`; START, which becomes STOP; a progress bar; one text; `SHOW THE FILES`. A list with one port has it chosen already. The lists follow what is plugged in.
- **Messages** wait in a list under a lock and are taken out by the timer, 60 times a second, which also calls `tick`.
- **The input:** if the app already uses that port for pedals, share it through `AudioDeviceManager::addMidiInputDeviceCallback`. Otherwise open it.
- **What it saves,** in `Real rack/<date and time>/` next to the patch file: `log.txt` after every try, with the version, the computer's system and the ports; `patches.syx` only when done. It reads the file back and compares before it says so.

| When | Text |
|---|---|
| Before | `Copies the rack's 128 patches to this computer. Nothing on the rack changes. Connect both MIDI cables and set the switch on its back to MIDI IN.` |
| No ports | `This computer sees no MIDI interface. Plug it in and it will show up here.` |
| finding | `Looking for the rack...` |
| reading | `Copying patch 41 of 128: A-6-1` |
| listening | `The rack does not answer. Check that its MIDI OUT goes to the interface's IN and its MIDI IN to the OUT, and the switch on its back, then press STOP and START. Or send the patches by hand: on the rack press MIDI, turn to BULK DUMP, press VALUE, turn to ALL, press MIDI, then WRITE.` |
| done | `All 128 patches are saved.` |
| failed | `The rack stopped answering after 40 of 128 patches. No backup was saved. Press START to try again.` |
| Port in use | `Another program is using that MIDI port. Quit it and try again.` |
| Not saved | `The patches came over, but the file could not be saved.` |

- [ ] **Step 1: Write the failing tests,** with `FakeRack` behind `RackPorts`:
  - `"the app offers a backup, a plugin does not"`.
  - `"a backup by clicking"`: START, wait, the text is `All 128 patches are saved.`, and `imagesIn` of the file equals the fake rack's.
  - `"nothing is saved when the rack stops halfway"`: a log and no `.syx`.
  - `"every text fits the window"`, at the smallest and the largest size.
  - `"a port that will not open says so"`, `"unplugged halfway says so"`, with the text for failed, `"closing the window stops and closes the ports"`.
  - `"a folder that cannot be written says so"`.
- [ ] **Step 2: Run** `build/plugin_tests`. Expected: the new ones fail.
- [ ] **Step 3: Implement, and run** again. Expected: pass.
- [ ] **Step 4: Try it with this Mac's real MIDI.** A hidden test `[.midi]` makes two virtual ports with `createNewDevice`, puts `FakeRack` behind them and backs it up through `computersPorts`. Run `build/plugin_tests "[.midi]"`. Expected: 128 patches, byte for byte. Then open the app, muted, and look at the button and the window.
- [ ] **Step 5: Commit** `feat: back up a real rack from the app`

### Task 4: Version 0.5.0

**Files:** Modify `docs/TRYING-IT.md`, `VERSION.txt`.

- [ ] **Step 1: The testers' guide.** Section 1 becomes "What is in this folder", so the other numbers stay. "New since" says: the backup, and the switch fix. A new section 9, "Back up a real rack": what to connect, what to press, where the two files are, and that nothing on the rack changes.
- [ ] **Step 2: Everything once more:** `ctest --test-dir build -C Release --output-on-failure --parallel`, `auval`, pluginval at 7. Expected: all pass.
- [ ] **Step 3: Set** `VERSION.txt` to `0.5.0`. **Commit** `0.5.0: back up a real rack`.
- [ ] **Step 4: Push.** This starts the paid Mac and Windows builds, so it needs the owner's yes. Expected: Linux, Mac and Windows pass.
- [ ] **Step 5: Fetch both downloads,** check version and signatures, and put them on the website as 0.4.1 was: one file at a time, in the same unlisted folder. Write the #beta-builds post and the message to the friend for the owner to paste.

### Task 5: The web page goes live

**Files, in `RCR-WEBSITE`:** move `_unused/rack-eight/` to `rack-eight/`. Modify its `index.html`.

Asked for by the owner on 2026-12-28: "publish the page once the new version of app is made". Do it when Task 4 is complete, not before.

- [ ] **Step 1:** "Version 0.4.1 beta" becomes 0.5.0. Compare the pictures with the new version: the drawer has one more button, but only in the app, so draw `all-knobs.webp` again. Check every claim on the page against the guide.
- [ ] **Step 2: Upload only these four files,** one at a time, as the downloads were: `index.html`, `img/icon.svg`, `img/panel.webp`, `img/all-knobs.webp`. Never `upload-bunny.sh`: it would publish unfinished folders too. Then clear the site's cache, which may still hold "not found" for this address.
- [ ] **Step 3: Look at the live page** with and without the slash at the end, on a computer and a phone size. Check that the pictures and the links to Discord and the privacy page work.
- [ ] **Step 4:** Committing in `RCR-WEBSITE` needs the owner's yes.

---

## The friend's test

About ten minutes, with the guide's section 9. They send back both folders, each with `log.txt` and `patches.syx`.

1. Press START and wait for the text.
2. Press START again and, while it copies, press three different patches on the rack. The second log shows whether the rack reports them, and the first backup stays undisturbed.
3. If they have time: record the plain guitar and the rack's LINE OUT for Digital Chorus A-8-5, Vibrato A-8-6 and Flange A-8-7. That replaces the guesses in the chorus.

| What we learn | What it decides |
|---|---|
| Does it answer requests, and how fast? | Whether live editing can follow the rack |
| One message for a patch, or many? | How patches are sent back |
| Do the untouched patches match our charts? | Whether bytes, order and the equalizer's middle are read right |
| Does it report patch changes? | Whether the app can follow the rack |

## Rules for the next two versions

- **A complete, checked backup comes first, every time,** before anything is written. The rack writes what arrives at once and does not check it: the manual says so.
- After writing a patch, read it back and compare.
- Sending all 128 asks first and says what will be replaced.
- EXT CONTROL OUT 1 and 2 keep the values the rack had.
- Live editing writes only to the sound of the moment, never to a stored patch, unless the player presses WRITE.
- The rack says nothing when its own dial is turned. The app has to ask for the sound of the moment.
