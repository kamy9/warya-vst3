#pragma once
#include <JuceHeader.h>

class WaryaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    WaryaLookAndFeel();

    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h,
                          float sliderPos, float rotaryStart, float rotaryEnd,
                          juce::Slider&) override;

    void drawToggleButton(juce::Graphics&, juce::ToggleButton&,
                          bool shouldDrawButtonAsHighlighted,
                          bool shouldDrawButtonAsDown) override;

    juce::Font getLabelFont(juce::Label&) override;

    // Brand colors
    static const juce::Colour bgDark;
    static const juce::Colour panelBlue;
    static const juce::Colour accentBlue;
    static const juce::Colour textWhite;
    static const juce::Colour textDim;
};
