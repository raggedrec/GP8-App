# Decisions made while building stage 4

The plan did not settle these, or turned out wrong. Any of them can be changed. The plan's own six choices are in `superpowers/plans/2026-12-25-stage-4-panel-patches-pedals.md`.

## Decisions you might want to change

| Decision | Why | If it is wrong |
|---|---|---|
| **In Value, what the dial changes flashes** | The design says so. The plan had left it out | A few lines |
| COPY does nothing in Edit | The plan says so | To keep an edited sound beside the old one, you have to copy first and edit the copy |
| Any other key, or the dial, ends BANK's wait | The manual does not say | You press BANK again |
| Touching a control in the drawer opens Edit even with POWER off | It is still a change to store or drop | After POWER on, the display stands on that page |
| Opening a song ends a mute and forgets where the pedals stood | Choosing a patch does the same | A mute pedal held down while a song opens has to be pressed again |
| **ESCAPE goes back to the sound as it was opened or last stored,** not always to the patch in that place | A song keeps its own sound, and one from before 0.4.0 has no patch. ESCAPE would have replaced it with A-1-1's | To get the stored patch, press its number |
| **The mute pedal still mutes when a patch is changed by foot** | You mute to tune and tap the next patch: nobody should hear the tuning. The plan had it end the mute. A patch chosen on the panel does | One line in `plugin/PluginProcessor.cpp` |
| RESTORE takes no answer in the first second after it asks | A double-click would have answered its own question | One number in `plugin/RackEditor.cpp` |
| In the app, opening the drawer moves the window up if it would leave the screen, and makes it smaller if it is too tall or too wide | On a laptop the bottom row was out of sight | A few lines |
| A click on a button leaves the keyboard to the music program. TAB still reaches every button | RETURN pressed the last button again, and the program did not get it | One line |
| The heading over the second digit is NUMBER | There is room for the whole word | One word |
| The wheel turns the dial one step for a notch, and one step for 4 pixels on a trackpad. A trackpad's rolling on by itself is ignored | A value should stop when the fingers stop | Two numbers in `plugin/RackEditor.cpp` |

## Not proven

| What | Why it stands | If it is wrong |
|---|---|---|
| **The panel was compared with the design's description, not with the owner's photos** | The photos are not in this repository | Places and colours to adjust |
| Pedals in a real music program | The finished VST3 was tried in a small test program built on JUCE's own plugin host: all 128 patches, both pedals and a reopened song worked. No music program was tried | The guide says it was not tried |
| Patch changes drawn as automation, in an export | JUCE makes them on the window's side, not with the sound | They may come late or be missing in an export. Controllers are exact to the sample |
| Logic does not pass pedals on | Apple sends MIDI to a different kind of AU | Then pedals simply work there |

## Technical decisions

If the last column is empty, being wrong costs nothing you could hear or see.

| Decision | Why | If it is wrong |
|---|---|---|
| Each patch file has a lock of its own beside it, `patches.xml.lock` | One name for all made tests that run side by side wait for each other, and for the player's own app | One empty file more |
| `Control` in `Patch.h` also carries the range of each setting | The patch file has to be checked without a plugin around it. A test holds both equal | |
| "A patch is loading" is a count, and the finished loads are counted too | A program can open a song on one thread while a patch loads on another. The sound must never use half of each | |
| A pedal that points at no control is OFF, in the file, in songs and in the program | One rule | |
| Between a program change and the loading of its patch, 16 ms at most, the pedal leaves the old patch alone | It was moved for the new one | The pedal lags by that much |
| A new name, pedal choice or MIDI number tells the music program that the song has changed | It might not have asked to save it | |
| Controllers 120 to 127 are ignored | They are orders to a channel, such as "all notes off", not pedals | |
| The display gets what is dark at the moment, and the panel keeps the time | So the digits and the display blink together | |
| The test of the app's inputs sets MASTER VOLUME to 70 | The app opens on A-1-1, which has it at 19 | |

## Known, and left for later

Found by the final review. All three are rare, and none loses a stored patch.

| What | When it could happen |
|---|---|
| A saved song can hold half of one patch and half of another | A music program saves on a second thread in the few milliseconds while a patch loads |
| One block of sound can use the pedal's old position | The pedal's value reaches the setting at the very moment the sound is worked out |
| The panel shows a patch as it was before another program changed it, until the file changes again | The other program stores in the moment between reading the file and noting its time. Storing always reads the file again |

## What was checked, and what was not

All 296 tests pass on the Mac. 294 of them also passed with memory checking on. Version 0.4.1 passes the tests and pluginval at strictness 5 on GitHub's Mac and Windows machines. Apple's `auval` passes on the AU. It warns that a plugin that takes MIDI should be of another kind, which is the choice about Logic above. The app was tried by hand on the Mac, muted. Not run yet: Logic, Ableton Live, a real pedal, and Windows by hand.

The Linux check on GitHub now runs pluginval at strictness 7 instead of 5, so that it goes through all 128 patches. It found a fault that every version so far has, 0.4.1 too: a music program that had sent an on/off switch a value between off and on, such as 0.7, still read 0.7 after a song had loaded. The sound was right, because the switch counted as on. It now reads fully on or fully off.

## The computer load

The effects did not change, so neither did their load. Changing patches four times a second takes 19% of a core on average and 32% in the slowest moment, on an Apple M1 at 48 kHz and 128 samples. All eight effects on take 29% and 36% there.
