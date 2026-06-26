#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
WaryaAudioProcessor::WaryaAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "WARYA", createLayout())
{
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout WaryaAudioProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using B = juce::AudioParameterBool;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto db = juce::NormalisableRange<float>(-18.0f, 18.0f, 0.01f);

    // EQ
    layout.add(std::make_unique<P>("eqLo",   "EQ Low",   db, 0.0f));
    layout.add(std::make_unique<P>("eqMid",  "EQ Mid",   db, 0.0f));
    layout.add(std::make_unique<P>("eqHi",   "EQ High",  db, 0.0f));
    layout.add(std::make_unique<B>("eqLoOn",  "EQ Low On",  true));
    layout.add(std::make_unique<B>("eqMidOn", "EQ Mid On",  true));
    layout.add(std::make_unique<B>("eqHiOn",  "EQ High On", true));

    // Comp
    layout.add(std::make_unique<P>("compThr", "Comp Threshold",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.01f), -12.0f));
    layout.add(std::make_unique<P>("compRat", "Comp Ratio",
        juce::NormalisableRange<float>(1.0f, 20.0f, 0.01f, 0.4f), 2.0f));
    layout.add(std::make_unique<P>("compAtk", "Comp Attack",
        juce::NormalisableRange<float>(0.1f, 200.0f, 0.01f, 0.3f), 20.0f));
    layout.add(std::make_unique<P>("compRel", "Comp Release",
        juce::NormalisableRange<float>(5.0f, 1000.0f, 0.01f, 0.3f), 150.0f));

    // Widen
    layout.add(std::make_unique<P>("width", "Stereo Width",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f), 1.0f));
    layout.add(std::make_unique<P>("exciter", "Exciter",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    layout.add(std::make_unique<P>("drive", "Drive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));

    // Mastering
    layout.add(std::make_unique<P>("master", "Master Gain",
        juce::NormalisableRange<float>(-24.0f, 12.0f, 0.01f), 0.0f));

    // Limiter
    layout.add(std::make_unique<P>("limThr", "Limiter Threshold",
        juce::NormalisableRange<float>(-24.0f, 0.0f, 0.01f), -3.0f));
    layout.add(std::make_unique<P>("limCeil", "Limiter Ceiling",
        juce::NormalisableRange<float>(-3.0f, 0.0f, 0.01f), -0.3f));
    layout.add(std::make_unique<P>("limRel", "Limiter Release",
        juce::NormalisableRange<float>(1.0f, 500.0f, 0.01f, 0.3f), 50.0f));
    layout.add(std::make_unique<B>("limBypass", "Limiter Bypass", false));

    // Dither
    layout.add(std::make_unique<B>("dither", "Dither", false));

    return layout;
}

//==============================================================================
void WaryaAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSR = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels = 2;

    eqLow.prepare(spec);
    eqMid.prepare(spec);
    eqHigh.prepare(spec);
    compressor.prepare(spec);
    drive.prepare(spec);
    limiter.prepare(spec);
    masterGain.prepare(spec);

    updateEQ();
}

void WaryaAudioProcessor::updateEQ()
{
    auto loGain  = juce::Decibels::decibelsToGain(apvts.getRawParameterValue("eqLo")->load());
    auto midGain = juce::Decibels::decibelsToGain(apvts.getRawParameterValue("eqMid")->load());
    auto hiGain  = juce::Decibels::decibelsToGain(apvts.getRawParameterValue("eqHi")->load());

    bool loOn  = apvts.getRawParameterValue("eqLoOn")->load()  > 0.5f;
    bool midOn = apvts.getRawParameterValue("eqMidOn")->load() > 0.5f;
    bool hiOn  = apvts.getRawParameterValue("eqHiOn")->load()  > 0.5f;

    *eqLow.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf  (currentSR, 120.0,  0.707f, loOn  ? loGain  : 1.0f);
    *eqMid.state  = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSR, 1000.0, 0.707f, midOn ? midGain : 1.0f);
    *eqHigh.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (currentSR, 8000.0, 0.707f, hiOn  ? hiGain  : 1.0f);
}

bool WaryaAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    auto in  = layouts.getMainInputChannelSet();
    auto out = layouts.getMainOutputChannelSet();
    if (in.isDisabled() || out.isDisabled()) return false;
    return in == out && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

//==============================================================================
void WaryaAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int numSm = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear(ch, 0, numSm);

    // ----- Input metering -----
    float inRms = 0.0f, inPk = 0.0f;
    for (int ch = 0; ch < numCh; ++ch)
    {
        inRms = std::max(inRms, buffer.getRMSLevel(ch, 0, numSm));
        inPk  = std::max(inPk,  buffer.getMagnitude(ch, 0, numSm));
    }
    inputRMS.store (juce::Decibels::gainToDecibels(inRms + 1e-9f));
    inputPeak.store(juce::Decibels::gainToDecibels(inPk  + 1e-9f));

    // ----- EQ -----
    updateEQ();
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> ctx(block);
    eqLow.process(ctx);
    eqMid.process(ctx);
    eqHigh.process(ctx);

    // ----- Compressor -----
    compressor.setThreshold(apvts.getRawParameterValue("compThr")->load());
    compressor.setRatio   (apvts.getRawParameterValue("compRat")->load());
    compressor.setAttack  (apvts.getRawParameterValue("compAtk")->load());
    compressor.setRelease (apvts.getRawParameterValue("compRel")->load());
    compressor.process(ctx);

    // ----- Drive (waveshaper, mixed by drive amount) -----
    float driveAmt = apvts.getRawParameterValue("drive")->load();
    if (driveAmt > 0.001f)
    {
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* d = buffer.getWritePointer(ch);
            for (int i = 0; i < numSm; ++i)
            {
                float pre = d[i];
                float driven = std::tanh(pre * (1.0f + driveAmt * 5.0f));
                d[i] = pre * (1.0f - driveAmt) + driven * driveAmt;
            }
        }
    }

    // ----- Exciter (high-band soft-clip mixed in) -----
    float excAmt = apvts.getRawParameterValue("exciter")->load();
    if (excAmt > 0.001f)
    {
        // simple high-shelf boost into tanh, mixed back
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* d = buffer.getWritePointer(ch);
            float prev = 0.0f;
            for (int i = 0; i < numSm; ++i)
            {
                float hp = d[i] - prev * 0.85f;   // crude HP
                prev = d[i];
                d[i] += std::tanh(hp * 2.0f) * excAmt * 0.3f;
            }
        }
    }

    // ----- Stereo Width (M/S) -----
    float width = apvts.getRawParameterValue("width")->load();
    if (numCh >= 2 && std::abs(width - 1.0f) > 0.001f)
    {
        auto* L = buffer.getWritePointer(0);
        auto* R = buffer.getWritePointer(1);
        for (int i = 0; i < numSm; ++i)
        {
            float mid  = 0.5f * (L[i] + R[i]);
            float side = 0.5f * (L[i] - R[i]) * width;
            L[i] = mid + side;
            R[i] = mid - side;
        }
    }

    // ----- Master Gain -----
    masterGain.setGainDecibels(apvts.getRawParameterValue("master")->load());
    masterGain.process(ctx);

    // ----- Limiter -----
    if (apvts.getRawParameterValue("limBypass")->load() < 0.5f)
    {
        limiter.setThreshold(apvts.getRawParameterValue("limThr")->load());
        limiter.setRelease  (apvts.getRawParameterValue("limRel")->load());
        limiter.process(ctx);

        // Ceiling brick-wall (hard clip)
        float ceilLin = juce::Decibels::decibelsToGain(apvts.getRawParameterValue("limCeil")->load());
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* d = buffer.getWritePointer(ch);
            for (int i = 0; i < numSm; ++i)
                d[i] = juce::jlimit(-ceilLin, ceilLin, d[i]);
        }
    }

    // ----- Dither (TPDF, 16-bit) -----
    if (apvts.getRawParameterValue("dither")->load() > 0.5f)
    {
        juce::Random rnd;
        const float q = 1.0f / 32768.0f;
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* d = buffer.getWritePointer(ch);
            for (int i = 0; i < numSm; ++i)
            {
                float n = (rnd.nextFloat() - rnd.nextFloat()) * q;
                d[i] += n;
            }
        }
    }

    // ----- Output metering -----
    float outRms = 0.0f, outPk = 0.0f;
    for (int ch = 0; ch < numCh; ++ch)
    {
        outRms = std::max(outRms, buffer.getRMSLevel(ch, 0, numSm));
        outPk  = std::max(outPk,  buffer.getMagnitude(ch, 0, numSm));
    }
    outputRMS.store (juce::Decibels::gainToDecibels(outRms + 1e-9f));
    outputPeak.store(juce::Decibels::gainToDecibels(outPk  + 1e-9f));

    // ----- Push to FFT (mono mix of output) -----
    if (numCh > 0)
    {
        juce::AudioBuffer<float> mono(1, numSm);
        mono.clear();
        for (int ch = 0; ch < numCh; ++ch)
            mono.addFrom(0, 0, buffer, ch, 0, numSm, 1.0f / (float) numCh);
        pushSamplesToFFT(mono.getReadPointer(0), numSm);
    }
}

void WaryaAudioProcessor::pushSamplesToFFT(const float* data, int n)
{
    int start1, size1, start2, size2;
    fftFifo.prepareToWrite(n, start1, size1, start2, size2);
    if (size1 > 0) std::copy(data, data + size1, fftBuffer.begin() + start1);
    if (size2 > 0) std::copy(data + size1, data + size1 + size2, fftBuffer.begin() + start2);
    fftFifo.finishedWrite(size1 + size2);
}

//==============================================================================
juce::AudioProcessorEditor* WaryaAudioProcessor::createEditor()
{
    return new WaryaAudioProcessorEditor(*this);
}

void WaryaAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void WaryaAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WaryaAudioProcessor();
}
