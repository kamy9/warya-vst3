#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "LookAndFeel.h"

//==============================================================================
class SpectrumAnalyzer : public juce::Component, public juce::Timer
{
public:
    SpectrumAnalyzer(WaryaAudioProcessor& p);
    void paint(juce::Graphics&) override;
    void timerCallback() override;
    void setDynamicMode(bool d) { dynamicMode = d; }
private:
    WaryaAudioProcessor& proc;
    juce::dsp::FFT fft { WaryaAudioProcessor::fftOrder };
    juce::dsp::WindowingFunction<float> window { WaryaAudioProcessor::fftSize,
        juce::dsp::WindowingFunction<float>::hann };
    std::array<float, WaryaAudioProcessor::fftSize * 2> fftData {};
    std::array<float, 256> scopeData {};
    bool nextBlockReady = false;
    bool dynamicMode = true;
};

//==============================================================================
class LevelMeter : public juce::Component, public juce::Timer
{
public:
    LevelMeter(std::atomic<float>& rmsSrc, std::atomic<float>& peakSrc, const juce::String& lbl);
    void paint(juce::Graphics&) override;
    void timerCallback() override { repaint(); }
private:
    std::atomic<float>& rms;
    std::atomic<float>& peak;
    juce::String label;
};

//==============================================================================
class WaryaAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    WaryaAudioProcessorEditor(WaryaAudioProcessor&);
    ~WaryaAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    WaryaAudioProcessor& proc;
    WaryaLookAndFeel laf;

    SpectrumAnalyzer analyzer;
    juce::ToggleButton dynamicToggle { "Dynamic" };

    LevelMeter inputMeter;
    LevelMeter outputMeter;

    // EQ
    juce::Slider eqLo, eqMid, eqHi;
    juce::ToggleButton eqLoOn { "Lo" }, eqMidOn { "Mid" }, eqHiOn { "Hi" };

    // Comp
    juce::Slider compThr, compRat, compAtk, compRel;

    // Widen
    juce::Slider exciter, drive;

    // Master + Limiter + Maximizer
    juce::Slider master;
    juce::Slider limThr, limCeil, limRel;
    juce::ToggleButton limBypass { "Bypass" };
    juce::ToggleButton dither { "Dither" };

    juce::Label titleLabel, subtitleLabel, brandLabel;
    juce::Label mixingLabel, masteringLabel;
    juce::ComboBox presetBox;

    using SAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<SAttach>> sAttachments;
    std::vector<std::unique_ptr<BAttach>> bAttachments;

    void setupKnob(juce::Slider&, const juce::String& paramID, const juce::String& label);
    juce::Label* makeLabel(const juce::String& text, float fontSize = 10.0f, bool bold = false);
    std::vector<std::unique_ptr<juce::Label>> labels;

    void applyPreset(int index);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaryaAudioProcessorEditor)
};
