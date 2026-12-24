// The window: the front of the rack as far as stage 1 goes, with the overdrive's controls below it.
#pragma once

#include "plugin/PluginProcessor.h"

#include <array>
#include <memory>
#include <string>

// What the display says, 16 characters a line. The bottom line shows the number of each effect that is on.
std::array<std::string, 2> displayLines(bool power, bool overdriveOn);

class RackEditor : public juce::AudioProcessorEditor {
public:
    explicit RackEditor(RackProcessor& rack);
    ~RackEditor() override;
    void resized() override;

private:
    class Face;  // everything, drawn at 1100 x 330 and scaled to fit
    std::unique_ptr<Face> face;
};
