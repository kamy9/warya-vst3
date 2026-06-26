#include "LookAndFeel.h"

const juce::Colour WaryaLookAndFeel::bgDark     = juce::Colour(0xff0d1421);
const juce::Colour WaryaLookAndFeel::panelBlue  = juce::Colour(0xff1a3a5c);
const juce::Colour WaryaLookAndFeel::accentBlue = juce::Colour(0xff4a9eff);
const juce::Colour WaryaLookAndFeel::textWhite  = juce::Colour(0xffe8f1ff);
const juce::Colour WaryaLookAndFeel::textDim    = juce::Colour(0xff7a95b8);

WaryaLookAndFeel::WaryaLookAndFeel()
{
    setColour(juce::Slider::textBoxTextColourId, textWhite);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId, textWhite);
    setColour(juce::ComboBox::backgroundColourId, panelBlue.darker(0.4f));
    setColour(juce::ComboBox::textColourId, textWhite);
    setColour(juce::ComboBox::outlineColourId, accentBlue.withAlpha(0.5f));
    setColour(juce::ComboBox::arrowColourId, accentBlue);
    setColour(juce::TextButton::buttonColourId, panelBlue.darker(0.3f));
    setColour(juce::TextButton::textColourOffId, textWhite);
    setColour(juce::TextButton::textColourOnId, accentBlue);
    setColour(juce::PopupMenu::backgroundColourId, bgDark);
    setColour(juce::PopupMenu::textColourId, textWhite);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accentBlue);
}

void WaryaLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                        float sliderPos, float rotaryStart, float rotaryEnd,
                                        juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(4.0f);
    auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centre = bounds.getCentre();
    auto angle  = rotaryStart + sliderPos * (rotaryEnd - rotaryStart);

    // outer ring background
    g.setColour(bgDark.brighter(0.1f));
    g.fillEllipse(bounds);

    // arc track
    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                        0.0f, rotaryStart, rotaryEnd, true);
    g.setColour(panelBlue.darker(0.2f));
    g.strokePath(track, juce::PathStrokeType(3.0f));

    // arc value
    juce::Path value;
    value.addCentredArc(centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                        0.0f, rotaryStart, angle, true);
    g.setColour(accentBlue);
    g.strokePath(value, juce::PathStrokeType(3.0f));

    // knob body
    auto knobR = radius - 8.0f;
    juce::ColourGradient grad(panelBlue.brighter(0.2f), centre.x, centre.y - knobR,
                              panelBlue.darker(0.3f),   centre.x, centre.y + knobR, false);
    g.setGradientFill(grad);
    g.fillEllipse(centre.x - knobR, centre.y - knobR, knobR * 2, knobR * 2);

    g.setColour(accentBlue.withAlpha(0.4f));
    g.drawEllipse(centre.x - knobR, centre.y - knobR, knobR * 2, knobR * 2, 1.0f);

    // pointer
    juce::Path pointer;
    auto pLen = knobR * 0.7f;
    pointer.addRectangle(-1.5f, -pLen, 3.0f, pLen * 0.6f);
    g.setColour(accentBlue.brighter(0.3f));
    g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));

    juce::ignoreUnused(slider);
}

void WaryaLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& btn,
                                        bool /*highlighted*/, bool /*down*/)
{
    auto b = btn.getLocalBounds().toFloat().reduced(2.0f);
    bool on = btn.getToggleState();

    g.setColour(on ? accentBlue : panelBlue.darker(0.4f));
    g.fillRoundedRectangle(b, 4.0f);

    g.setColour(on ? bgDark : textDim);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText(btn.getButtonText(), b.toNearestInt(), juce::Justification::centred);
}

juce::Font WaryaLookAndFeel::getLabelFont(juce::Label&)
{
    return juce::Font(11.0f);
}
