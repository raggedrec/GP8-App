// The rack's display: two lines of 16 characters, each a grid of 5 x 7 round red dots.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <string>

class DotMatrix : public juce::Component {
public:
    static constexpr int kCharacters = 16, kLines = 2;

    DotMatrix() { setOpaque(true); }
    void setLines(std::array<std::string, kLines> lines, int darkFrom = 0, int darkLength = 0);  // dark: of the bottom line
    void paint(juce::Graphics& g) override;

private:
    std::array<std::string, kLines> text;
};
