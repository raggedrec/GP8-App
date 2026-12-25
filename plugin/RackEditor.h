// The window: the front of the rack, a strip for the computer's side of it, and a drawer with every control at once.
#pragma once

#include "plugin/PluginProcessor.h"

#include <memory>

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
