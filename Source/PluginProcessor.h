#pragma once
#include <JuceHeader.h>

class WaryaAudioProcessor : public juce::AudioProcessor
{
public:
    WaryaAudioProcessor();
    ~WaryaAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "WARYA"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ----- Parameters -----
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ----- Metering (atomic for UI) -----
    std::atomic<float> inputRMS  { -60.0f }, inputPeak  { -60.0f };
    std::atomic<float> outputRMS { -60.0f }, outputPeak { -60.0f };

    // ----- FFT buffer feed for analyzer -----
    static constexpr int fftOrder = 11;          // 2048
    static constexpr int fftSize  = 1 << fftOrder;
    juce::AbstractFifo fftFifo { fftSize };
    std::array<float, fftSize> fftBuffer {};

    void pushSamplesToFFT(const float* data, int n);

private:
    // ----- DSP chain -----
    using Filter = juce::dsp::IIR::Filter<float>;
    using StereoFilter = juce::dsp::ProcessorDuplicator<Filter, juce::dsp::IIR::Coefficients<float>>;

    StereoFilter eqLow, eqMid, eqHigh;
    juce::dsp::Compressor<float> compressor;
    juce::dsp::WaveShaper<float> drive { [](float x){ return std::tanh(x); } };
    juce::dsp::Limiter<float> limiter;
    juce::dsp::Gain<float> masterGain;

    double currentSR = 44100.0;

    void updateEQ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaryaAudioProcessor)
};
