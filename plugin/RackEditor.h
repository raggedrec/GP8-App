// The window: the front of the rack, a strip for the computer's side of it, and a drawer with every control at once.
#pragma once

#include "plugin/PluginProcessor.h"

#include <memory>

// How wide the rack can be, at most as wide as now, in the room that a screen has for it. Its height goes with 1100 across.
int widthOnScreen(int width, int height, int roomAcross, int roomDown);

class RackEditor : public juce::AudioProcessorEditor {
public:
    explicit RackEditor(RackProcessor& rack);
    ~RackEditor() override;
    void resized() override;

private:
    void setShape(int height);  // for a width of 1100. The window keeps its width

    class Face;  // everything, drawn 1100 wide and scaled to fit
    std::unique_ptr<Face> face;
};
