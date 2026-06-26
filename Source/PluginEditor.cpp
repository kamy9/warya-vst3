#include "PluginEditor.h"

//==============================================================================
SpectrumAnalyzer::SpectrumAnalyzer(WaryaAudioProcessor& p) : proc(p)
{
    startTimerHz(30);
}

void SpectrumAnalyzer::timerCallback()
{
    if (proc.fftFifo.getNumReady() >= WaryaAudioProcessor::fftSize)
    {
        std::array<float, WaryaAudioProcessor::fftSize> temp {};
        int start1, size1, start2, size2;
        proc.fftFifo.prepareToRead(WaryaAudioProcessor::fftSize, start1, size1, start2, size2);
        if (size1 > 0) std::copy(proc.fftBuffer.begin() + start1,
                                  proc.fftBuffer.begin() + start1 + size1, temp.begin());
        if (size2 > 0) std::copy(proc.fftBuffer.begin() + start2,
                                  proc.fftBuffer.begin() + start2 + size2, temp.begin() + size1);
        proc.fftFifo.finishedRead(size1 + size2);

        std::fill(fftData.begin(), fftData.end(), 0.0f);
        std::copy(temp.begin(), temp.end(), fftData.begin());
        window.multiplyWithWindowingTable(fftData.data(), WaryaAudioProcessor::fftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());
        nextBlockReady = true;
    }

    if (nextBlockReady)
    {
        const int scopeSize = (int) scopeData.size();
        const float minDb = -80.0f, maxDb = 0.0f;
        const float minFreq = 20.0f, maxFreq = 20000.0f;
        const float sr = (float) proc.getSampleRate();
        const int fftSize = WaryaAudioProcessor::fftSize;

        for (int i = 0; i < scopeSize; ++i)
        {
            float prop = (float) i / (float) scopeSize;
            float freq = minFreq * std::pow(maxFreq / minFreq, prop);
            int bin = juce::jlimit(0, fftSize / 2 - 1, (int) (freq / sr * fftSize));
            float mag = fftData[bin] / (float) fftSize;
            float db = juce::Decibels::gainToDecibels(mag + 1e-9f);
            float normalized = juce::jmap(db, minDb, maxDb, 0.0f, 1.0f);
            normalized = juce::jlimit(0.0f, 1.0f, normalized);
            // smooth (decay)
            scopeData[i] = scopeData[i] * 0.7f + normalized * 0.3f;
        }
        repaint();
    }
}

void SpectrumAnalyzer::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // bg
    g.setColour(juce::Colour(0xffe8f1ff));
    g.fillRoundedRectangle(b, 4.0f);

    // grid
    g.setColour(juce::Colour(0xff4a9eff).withAlpha(0.15f));
    const float freqs[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    const char* lbls[]  = { "50","100","200","500","1k","2k","5k","10k","20k" };
    for (int i = 0; i < 9; ++i)
    {
        float prop = std::log10(freqs[i] / 20.0f) / std::log10(20000.0f / 20.0f);
        float x = b.getX() + prop * b.getWidth();
        g.drawVerticalLine((int) x, b.getY(), b.getBottom());
    }
    for (int db = -10; db >= -60; db -= 10)
    {
        float y = b.getY() + juce::jmap((float) db, 0.0f, -60.0f, 0.0f, b.getHeight());
        g.drawHorizontalLine((int) y, b.getX(), b.getRight());
    }

    // spectrum fill + line
    juce::Path filled, line;
    filled.startNewSubPath(b.getX(), b.getBottom());
    for (size_t i = 0; i < scopeData.size(); ++i)
    {
        float x = b.getX() + (float) i / (float) scopeData.size() * b.getWidth();
        float y = b.getBottom() - scopeData[i] * b.getHeight();
        if (i == 0) line.startNewSubPath(x, y);
        else        line.lineTo(x, y);
        filled.lineTo(x, y);
    }
    filled.lineTo(b.getRight(), b.getBottom());
    filled.closeSubPath();

    g.setColour(juce::Colour(0xff4a9eff).withAlpha(0.35f));
    g.fillPath(filled);
    g.setColour(juce::Colour(0xff2563eb));
    g.strokePath(line, juce::PathStrokeType(1.4f));

    // labels
    g.setColour(juce::Colour(0xff4a6a90));
    g.setFont(9.0f);
    for (int i = 0; i < 9; ++i)
    {
        float prop = std::log10(freqs[i] / 20.0f) / std::log10(20000.0f / 20.0f);
        float x = b.getX() + prop * b.getWidth();
        g.drawText(lbls[i], (int) x - 12, (int) b.getBottom() - 12, 24, 10,
                   juce::Justification::centred);
    }
    for (int db = 0; db >= -60; db -= 10)
    {
        float y = b.getY() + juce::jmap((float) db, 0.0f, -60.0f, 0.0f, b.getHeight());
        g.drawText(juce::String(db), (int) b.getX() + 2, (int) y - 5, 24, 10,
                   juce::Justification::left);
    }

    // title
    g.setColour(juce::Colour(0xff1a3a5c));
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("FFT Spectrum Analyzer", (int) b.getX() + 8, (int) b.getY() + 4, 200, 14,
               juce::Justification::left);
}

//==============================================================================
LevelMeter::LevelMeter(std::atomic<float>& r, std::atomic<float>& p, const juce::String& l)
    : rms(r), peak(p), label(l) { startTimerHz(30); }

void LevelMeter::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    g.setColour(juce::Colour(0xff0d1421));
    g.fillRoundedRectangle(b, 2.0f);

    auto inner = b.reduced(2.0f);
    float rmsDb  = juce::jlimit(-60.0f, 0.0f, rms.load());
    float peakDb = juce::jlimit(-60.0f, 0.0f, peak.load());

    float rmsH  = juce::jmap(rmsDb,  -60.0f, 0.0f, 0.0f, inner.getHeight());
    float peakH = juce::jmap(peakDb, -60.0f, 0.0f, 0.0f, inner.getHeight());

    // RMS bar
    juce::ColourGradient grad(juce::Colour(0xff4a9eff), 0, inner.getBottom(),
                              juce::Colour(0xffff5555), 0, inner.getY(), false);
    grad.addColour(0.7, juce::Colour(0xffffaa44));
    g.setGradientFill(grad);
    g.fillRect(inner.withTop(inner.getBottom() - rmsH));

    // Peak line
    g.setColour(juce::Colour(0xffffffff));
    g.fillRect(inner.withTop(inner.getBottom() - peakH).withHeight(1.5f));

    // dB ticks
    g.setColour(juce::Colour(0xff7a95b8));
    g.setFont(8.0f);
    const int marks[] = { 0, -6, -18, -22, -40, -50 };
    for (int m : marks)
    {
        float y = inner.getBottom() - juce::jmap((float) m, -60.0f, 0.0f, 0.0f, inner.getHeight());
        g.drawText(juce::String(m), (int) inner.getX() - 20, (int) y - 5, 18, 10,
                   juce::Justification::right);
    }
}

//==============================================================================
WaryaAudioProcessorEditor::WaryaAudioProcessorEditor(WaryaAudioProcessor& p)
    : AudioProcessorEditor(&p), proc(p),
      analyzer(p),
      inputMeter (p.inputRMS,  p.inputPeak,  "Input"),
      outputMeter(p.outputRMS, p.outputPeak, "Output")
{
    setLookAndFeel(&laf);

    // ----- Title -----
    titleLabel.setText("WARYA", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(18.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, WaryaLookAndFeel::textWhite);
    addAndMakeVisible(titleLabel);

    subtitleLabel.setText("| Mixing & Mastering Suite", juce::dontSendNotification);
    subtitleLabel.setFont(juce::Font(14.0f));
    subtitleLabel.setColour(juce::Label::textColourId, WaryaLookAndFeel::textWhite.withAlpha(0.85f));
    addAndMakeVisible(subtitleLabel);

    brandLabel.setText("WARYA", juce::dontSendNotification);
    brandLabel.setFont(juce::Font(14.0f, juce::Font::bold));
    brandLabel.setColour(juce::Label::textColourId, WaryaLookAndFeel::textWhite.withAlpha(0.6f));
    brandLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(brandLabel);

    mixingLabel.setText("MIXING", juce::dontSendNotification);
    mixingLabel.setFont(juce::Font(12.0f, juce::Font::bold));
    mixingLabel.setJustificationType(juce::Justification::centred);
    mixingLabel.setColour(juce::Label::textColourId, WaryaLookAndFeel::textWhite);
    addAndMakeVisible(mixingLabel);

    masteringLabel.setText("MASTERING", juce::dontSendNotification);
    masteringLabel.setFont(juce::Font(12.0f, juce::Font::bold));
    masteringLabel.setJustificationType(juce::Justification::centred);
    masteringLabel.setColour(juce::Label::textColourId, WaryaLookAndFeel::textWhite);
    addAndMakeVisible(masteringLabel);

    // ----- Analyzer + Dynamic toggle -----
    addAndMakeVisible(analyzer);
    dynamicToggle.setToggleState(true, juce::dontSendNotification);
    dynamicToggle.onClick = [this] { analyzer.setDynamicMode(dynamicToggle.getToggleState()); };
    addAndMakeVisible(dynamicToggle);

    // ----- Meters -----
    addAndMakeVisible(inputMeter);
    addAndMakeVisible(outputMeter);
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("Input",  11, true)));
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("Output", 11, true)));
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("RMS & Peak", 9, false)));

    // ----- Knob setup helper used -----
    setupKnob(eqLo,    "eqLo",   "Lo");
    setupKnob(eqMid,   "eqMid",  "Mid");
    setupKnob(eqHi,    "eqHi",   "Hi");
    setupKnob(compThr, "compThr","Threshold");
    setupKnob(compRat, "compRat","Ratio");
    setupKnob(compAtk, "compAtk","Attack");
    setupKnob(compRel, "compRel","Release");
    setupKnob(exciter, "exciter","Exciter");
    setupKnob(drive,   "drive",  "Drive");

    setupKnob(master,  "master", "MASTER");
    master.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
                                juce::MathConstants<float>::pi * 2.8f, true);

    setupKnob(limThr,  "limThr", "Threshold");
    setupKnob(limCeil, "limCeil","Ceiling");
    setupKnob(limRel,  "limRel", "Release");

    // ----- Toggles -----
    addAndMakeVisible(eqLoOn);
    addAndMakeVisible(eqMidOn);
    addAndMakeVisible(eqHiOn);
    addAndMakeVisible(limBypass);
    addAndMakeVisible(dither);

    bAttachments.push_back(std::make_unique<BAttach>(proc.apvts, "eqLoOn",    eqLoOn));
    bAttachments.push_back(std::make_unique<BAttach>(proc.apvts, "eqMidOn",   eqMidOn));
    bAttachments.push_back(std::make_unique<BAttach>(proc.apvts, "eqHiOn",    eqHiOn));
    bAttachments.push_back(std::make_unique<BAttach>(proc.apvts, "limBypass", limBypass));
    bAttachments.push_back(std::make_unique<BAttach>(proc.apvts, "dither",    dither));

    // Section sub-labels
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("EQ",     10, true)));
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("Comp",   10, true)));
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("Widen",  10, true)));
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("Limiter",10, true)));
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("Maximizer",10, true)));

    // ----- Presets -----
    presetBox.addItem("WARYA - Master Chain", 1);
    presetBox.addItem("Loud & Punchy",        2);
    presetBox.addItem("Warm Analog",          3);
    presetBox.addItem("Bright & Open",        4);
    presetBox.addItem("Bass Heavy",           5);
    presetBox.addItem("Vocal Focus",          6);
    presetBox.addItem("Wide Cinematic",       7);
    presetBox.addItem("Gentle Touch",         8);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    presetBox.onChange = [this] { applyPreset(presetBox.getSelectedId() - 1); };
    addAndMakeVisible(presetBox);
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel("Presets", 11, true)));

    setSize(900, 560);
}

WaryaAudioProcessorEditor::~WaryaAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void WaryaAudioProcessorEditor::setupKnob(juce::Slider& s, const juce::String& id, const juce::String& lbl)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible(s);
    sAttachments.push_back(std::make_unique<SAttach>(proc.apvts, id, s));
    labels.push_back(std::unique_ptr<juce::Label>(makeLabel(lbl, 10, false)));
}

juce::Label* WaryaAudioProcessorEditor::makeLabel(const juce::String& text, float fontSize, bool bold)
{
    auto* l = new juce::Label({}, text);
    l->setFont(juce::Font(fontSize, bold ? juce::Font::bold : juce::Font::plain));
    l->setColour(juce::Label::textColourId, WaryaLookAndFeel::textWhite);
    l->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(l);
    return l;
}

void WaryaAudioProcessorEditor::applyPreset(int idx)
{
    auto set = [&](const char* id, float v) {
        if (auto* p = proc.apvts.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(v));
            p->endChangeGesture();
        }
    };

    switch (idx)
    {
        case 1: // Loud & Punchy
            set("eqLo", 2.0f); set("eqMid", 0.0f); set("eqHi", 3.0f);
            set("compThr", -18.0f); set("compRat", 4.0f); set("compAtk", 10.0f); set("compRel", 100.0f);
            set("drive", 0.25f); set("exciter", 0.2f); set("master", 3.0f);
            set("limThr", -6.0f); set("limCeil", -0.3f); break;
        case 2: // Warm Analog
            set("eqLo", 3.5f); set("eqMid", 1.5f); set("eqHi", -1.5f);
            set("compRat", 2.5f); set("drive", 0.35f); break;
        case 3: // Bright & Open
            set("eqLo", -1.0f); set("eqMid", 0.0f); set("eqHi", 4.5f);
            set("exciter", 0.4f); set("width", 1.2f); break;
        case 4: // Bass Heavy
            set("eqLo", 6.0f); set("eqHi", 1.0f); set("master", 2.0f); break;
        case 5: // Vocal Focus
            set("eqMid", 3.0f); set("compRat", 3.0f); set("compThr", -16.0f); break;
        case 6: // Wide Cinematic
            set("width", 1.5f); set("eqLo", 2.0f); set("eqHi", 2.5f); break;
        case 7: // Gentle Touch
            set("compRat", 1.5f); set("compThr", -8.0f); set("master", 1.0f); break;
        default: break;
    }
}

//==============================================================================
void WaryaAudioProcessorEditor::paint(juce::Graphics& g)
{
    // Background gradient
    juce::ColourGradient bg(WaryaLookAndFeel::bgDark, 0, 0,
                            WaryaLookAndFeel::bgDark.brighter(0.08f), 0, (float) getHeight(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Top title strip
    auto top = getLocalBounds().removeFromTop(36).toFloat();
    g.setColour(WaryaLookAndFeel::panelBlue);
    g.fillRect(top);

    // Mixing & Mastering panels backgrounds
    auto area = getLocalBounds();
    area.removeFromTop(36);
    area.removeFromTop(228); // analyzer+meters area
    auto panels = area.removeFromTop(220);
    auto mixing    = panels.removeFromLeft(panels.getWidth() / 2).reduced(8).toFloat();
    auto mastering = panels.reduced(8).toFloat();

    auto drawPanel = [&](juce::Rectangle<float> r, const juce::String& title) {
        g.setColour(WaryaLookAndFeel::bgDark.brighter(0.05f));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(WaryaLookAndFeel::accentBlue.withAlpha(0.3f));
        g.drawRoundedRectangle(r, 6.0f, 1.0f);
        // header strip
        auto header = r.removeFromTop(22.0f);
        g.setColour(WaryaLookAndFeel::panelBlue);
        g.fillRoundedRectangle(header, 6.0f);
        g.fillRect(header.withTop(header.getY() + 8.0f));
        g.setColour(WaryaLookAndFeel::textWhite);
        g.setFont(juce::Font(12.0f, juce::Font::bold));
        g.drawText(title, header.toNearestInt(), juce::Justification::centred);
    };

    drawPanel(mixing,    "MIXING");
    drawPanel(mastering, "MASTERING");
}

void WaryaAudioProcessorEditor::resized()
{
    auto r = getLocalBounds();

    // ----- Top strip -----
    auto top = r.removeFromTop(36);
    titleLabel  .setBounds(top.removeFromLeft(80).reduced(8, 4));
    subtitleLabel.setBounds(top.removeFromLeft(230).reduced(0, 4));
    brandLabel  .setBounds(top.removeFromRight(120).reduced(8, 4));

    // ----- Analyzer + Meters row -----
    auto topArea = r.removeFromTop(228).reduced(10);
    auto meterCol = topArea.removeFromRight(220);
    analyzer.setBounds(topArea.reduced(0, 4));
    dynamicToggle.setBounds(analyzer.getRight() - 70, analyzer.getY() + 4, 60, 16);

    // meters: Input | Output
    auto meterArea = meterCol.reduced(6);
    auto inputCol  = meterArea.removeFromLeft(meterArea.getWidth()/2);
    auto outputCol = meterArea;
    // Labels above
    int li = 0;
    auto lblInput  = labels[li++].get(); // "Input"
    auto lblOutput = labels[li++].get(); // "Output"
    auto lblRMS    = labels[li++].get(); // RMS & Peak
    lblInput ->setBounds(inputCol .removeFromTop(16));
    lblOutput->setBounds(outputCol.removeFromTop(16));
    inputMeter .setBounds(inputCol .reduced(24, 8));
    outputMeter.setBounds(outputCol.reduced(24, 8));
    lblRMS->setBounds(meterCol.getX(), meterCol.getBottom() - 14, meterCol.getWidth(), 12);

    // ----- Mixing + Mastering panels -----
    auto panels = r.removeFromTop(220);
    auto mixing    = panels.removeFromLeft(panels.getWidth()/2).reduced(8);
    auto mastering = panels.reduced(8);

    mixingLabel   .setBounds(mixing.removeFromTop(22));
    masteringLabel.setBounds(mastering.removeFromTop(22));

    // ===== MIXING layout =====
    // 3 sub-columns: EQ (3 knobs + 3 buttons), Comp (2x2 knobs), Widen (2 knobs)
    auto mix = mixing.reduced(6);
    auto eqCol     = mix.removeFromLeft(150);
    auto compCol   = mix.removeFromLeft(160);
    auto widenCol  = mix;

    // Sub-headers
    auto eqHead    = eqCol   .removeFromTop(14);
    auto compHead  = compCol .removeFromTop(14);
    auto widenHead = widenCol.removeFromTop(14);
    labels[3]->setBounds(eqHead);     // "EQ"
    labels[4]->setBounds(compHead);   // "Comp"
    labels[5]->setBounds(widenHead);  // "Widen"

    // EQ row: knobs + label + button under each
    int knobS = 36;
    int xEq = eqCol.getX();
    int yK  = eqCol.getY() + 6;
    eqLo .setBounds(xEq + 10,  yK, knobS, knobS);
    eqMid.setBounds(xEq + 55,  yK, knobS, knobS);
    eqHi .setBounds(xEq + 100, yK, knobS, knobS);
    // knob labels under: in labels[] starting after the 6 sub-headers etc — find them
    // index map: 0 Input, 1 Output, 2 RMS&Peak, 3 EQ, 4 Comp, 5 Widen, 6 Limiter, 7 Maximizer
    // 8 "Lo" (from setupKnob eqLo), 9 "Mid", 10 "Hi", 11 "Threshold" (compThr), 12 "Ratio", 13 "Attack",
    // 14 "Release", 15 "Exciter", 16 "Drive", 17 "MASTER", 18 "Threshold" (limThr),
    // 19 "Ceiling", 20 "Release" (limRel), 21 "Presets"
    auto* lblLo  = labels[8].get();
    auto* lblMid = labels[9].get();
    auto* lblHi  = labels[10].get();
    lblLo ->setBounds(xEq + 6,  yK + knobS,     44, 12);
    lblMid->setBounds(xEq + 51, yK + knobS,     44, 12);
    lblHi ->setBounds(xEq + 96, yK + knobS,     44, 12);
    eqLoOn .setBounds(xEq + 10, yK + knobS + 16, knobS, 18);
    eqMidOn.setBounds(xEq + 55, yK + knobS + 16, knobS, 18);
    eqHiOn .setBounds(xEq + 100,yK + knobS + 16, knobS, 18);

    // Comp: 2x2 — Threshold/Ratio top, Attack/Release bottom
    int xC = compCol.getX() + 8;
    int yC = compCol.getY() + 6;
    compThr.setBounds(xC,      yC,           knobS, knobS);
    compRat.setBounds(xC + 60, yC,           knobS, knobS);
    compAtk.setBounds(xC,      yC + knobS + 18, knobS, knobS);
    compRel.setBounds(xC + 60, yC + knobS + 18, knobS, knobS);
    labels[11]->setBounds(xC - 4,  yC + knobS,        44, 12); // Threshold
    labels[12]->setBounds(xC + 56, yC + knobS,        44, 12); // Ratio
    labels[13]->setBounds(xC - 4,  yC + knobS*2 + 18, 44, 12); // Attack
    labels[14]->setBounds(xC + 56, yC + knobS*2 + 18, 44, 12); // Release

    // Widen: Exciter (top) + Drive (bottom)
    int xW = widenCol.getX() + 16;
    int yW = widenCol.getY() + 6;
    exciter.setBounds(xW, yW,                knobS, knobS);
    drive  .setBounds(xW, yW + knobS + 18,   knobS, knobS);
    labels[15]->setBounds(xW - 4, yW + knobS,        44, 12); // Exciter
    labels[16]->setBounds(xW - 4, yW + knobS*2 + 18, 44, 12); // Drive

    // ===== MASTERING layout =====
    auto mst = mastering.reduced(6);
    auto masterCol  = mst.removeFromLeft(150);
    auto limCol     = mst.removeFromLeft(180);
    auto maxCol     = mst;

    // big MASTER knob
    int bigS = 90;
    master.setBounds(masterCol.getCentreX() - bigS/2,
                     masterCol.getY() + 20,
                     bigS, bigS);
    labels[17]->setBounds(masterCol.getX(), master.getBottom() + 4, masterCol.getWidth(), 14);

    // Limiter sub-header + 3 knobs + Bypass
    auto limHead = limCol.removeFromTop(14);
    labels[6]->setBounds(limHead);
    int xL = limCol.getX();
    int yL = limCol.getY() + 6;
    limThr .setBounds(xL,        yL, knobS, knobS);
    limCeil.setBounds(xL + 56,   yL, knobS, knobS);
    limRel .setBounds(xL + 112,  yL, knobS, knobS);
    labels[18]->setBounds(xL - 4,   yL + knobS, 44, 12);
    labels[19]->setBounds(xL + 52,  yL + knobS, 44, 12);
    labels[20]->setBounds(xL + 108, yL + knobS, 44, 12);
    limBypass.setBounds(xL + 40, yL + knobS + 22, 80, 20);

    // Maximizer sub-header + Dither toggle
    auto maxHead = maxCol.removeFromTop(14);
    labels[7]->setBounds(maxHead);
    int xM = maxCol.getX() + 10;
    int yM = maxCol.getY() + 6;
    // (no extra knob — Dither toggle only, matching the mockup which shows one knob — keep simple)
    dither.setBounds(xM + 4, yM + 50, 60, 24);

    // ----- Bottom strip: presets + transport -----
    auto bottom = r.reduced(10);
    auto presetsLabel = labels[21].get();
    presetsLabel->setBounds(bottom.removeFromLeft(60));
    presetBox    .setBounds(bottom.removeFromLeft(280));
}
