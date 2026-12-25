// The player's own patches, in one file that every copy of Rack Eight on this computer shares. A slot that the player
// has not stored holds the factory's patch, which is not in the file. Call it from any thread but the audio thread.
#pragma once

#include "plugin/Patch.h"

#include <juce_core/juce_core.h>

#include <optional>

class PatchBank {
public:
    Patch read(int slot);
    // Stores one slot and leaves the others as they are now in the file. A failure's text fits the display.
    juce::Result write(int slot, const Patch& patch);
    int written();  // how many slots the player has stored
    juce::Result restoreFactory();  // keeps the old file under another name
    bool damaged();                 // the file is there, but makes no sense

    static juce::File file();
    static void useFile(const juce::File& other);  // for the tests, which must never touch the player's own

private:
    struct Contents {
        std::array<std::optional<Patch>, kPatches> slots;
        bool damaged = false, newer = false;
    };
    static Contents parse(const juce::File& from);
    void refresh();
    void remember(Contents contents);

    juce::CriticalSection lock;
    Contents known;
    juce::File seenFile;
    juce::Time seenTime;
    juce::int64 seenSize = -1;
};
