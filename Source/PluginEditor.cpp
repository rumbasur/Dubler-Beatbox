#include "PluginEditor.h"

DublerBeatboxEditor::DublerBeatboxEditor (DublerBeatboxProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (860, 500);

    auto setupToggle = [this](juce::ToggleButton& b, juce::Colour col) {
        b.setColour (juce::ToggleButton::tickColourId, col);
        b.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
        addAndMakeVisible (b);
    };

    setupToggle (triggersBtn, juce::Colour (0xff4dd0e1));
    setupToggle (pitchBtn,    juce::Colour (0xfff28b82));
    setupToggle (chordsBtn,   juce::Colour (0xffb39ddb));

    auto setupSlider = [this](juce::Slider& s, juce::Colour col) {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setColour (juce::Slider::thumbColourId, col);
        s.setColour (juce::Slider::trackColourId, col.withAlpha (0.5f));
        addAndMakeVisible (s);
    };

    setupSlider (trigSensSlider,   juce::Colour (0xff4dd0e1));
    setupSlider (inputLevelSlider, juce::Colour (0xfff28b82));
    setupSlider (stickinessSlider, juce::Colour (0xfff28b82));

    keyBox.addItemList ({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    scaleBox.addItemList ({ "Chromatic", "Major", "Minor" }, 1);
    octaveBox.addItemList ({ "-2", "-1", "0", "+1", "+2" }, 1);

    for (auto* cb : { &keyBox, &scaleBox, &octaveBox })
    {
        cb->setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2b2b2e));
        cb->setColour (juce::ComboBox::textColourId, juce::Colours::white);
        addAndMakeVisible (*cb);
    }

    trigAtt   = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "triggersOn", triggersBtn);
    pitchAtt  = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "pitchOn", pitchBtn);
    chordsAtt = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "chordsOn", chordsBtn);

    sensAtt   = std::make_unique<SliderAttachment> (audioProcessor.apvts, "trigSens", trigSensSlider);
    inAtt     = std::make_unique<SliderAttachment> (audioProcessor.apvts, "inputThresh", inputLevelSlider);
    stickAtt  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "stickiness", stickinessSlider);

    keyAtt    = std::make_unique<ComboAttachment> (audioProcessor.apvts, "rootKey", keyBox);
    scaleAtt  = std::make_unique<ComboAttachment> (audioProcessor.apvts, "scaleType", scaleBox);
    octAtt    = std::make_unique<ComboAttachment> (audioProcessor.apvts, "octave", octaveBox);

    startTimerHz (30);
}

void DublerBeatboxEditor::timerCallback()
{
    repaint();
}

void DublerBeatboxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1c1c1e));

    g.setColour (juce::Colour (0xff262629));
    g.fillRect (0, 0, getWidth(), 48);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("dubler beatbox", 24, 0, 200, 48, juce::Justification::centredLeft);

    auto mainArea = getLocalBounds().reduced (18).withTrimmedTop (42);
    g.setColour (juce::Colour (0xff232326));
    g.fillRoundedRectangle (mainArea.toFloat(), 12.0f);

    float lvl = juce::jlimit (0.0f, 1.0f, audioProcessor.currentInputLevel.load() * 5.0f);
    g.setColour (juce::Colour (0xff3a3a3e));
    g.fillRoundedRectangle (7.0f, 70.0f, 5.0f, 380.0f, 2.5f);
    g.setColour (juce::Colour (0xfff28b82));
    g.fillRoundedRectangle (7.0f, 70.0f + (1.0f - lvl) * 380.0f, 5.0f, lvl * 380.0f, 2.5f);

    int activePad = audioProcessor.activeTriggerPad.load();
    const char* padNames[8] = { "KICK", "SNARE", "HI-HAT", "CLAP", "RIDE", "TOM", "CONGA", "COWBELL" };
    for (int i = 0; i < 8; ++i)
    {
        int col = i % 2;
        int row = i / 2;
        juce::Rectangle<float> padRect (36.0f + col * 92.0f, 115.0f + row * 86.0f, 82.0f, 76.0f);
        g.setColour (i == activePad ? juce::Colour (0xff4dd0e1) : juce::Colour (0xff2c2c30));
        g.fillRoundedRectangle (padRect, 8.0f);
        g.setColour (i == activePad ? juce::Colours::black : juce::Colours::grey);
        g.setFont (11.0f);
        g.drawText (padNames[i], padRect, juce::Justification::centred);
    }

    juce::Point<float> center (415.0f, 235.0f);
    float outerR = 112.0f;
    float innerR = 46.0f;
    int activeNoteClass = audioProcessor.activePitchClass.load();
    const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    for (int i = 0; i < 12; ++i)
    {
        float startAngle = juce::MathConstants<float>::twoPi * (i / 12.0f) - juce::MathConstants<float>::pi / 12.0f;
        float endAngle   = startAngle + juce::MathConstants<float>::twoPi / 12.0f;

        juce::Path slice;
        slice.addPieSegment (center.x - outerR, center.y - outerR, outerR * 2.0f, outerR * 2.0f,
                             startAngle + 0.03f, endAngle - 0.03f, innerR / outerR);

        bool isLit = (i == activeNoteClass);
        g.setColour (isLit ? juce::Colour (0xfff28b82) : juce::Colour (0xff2e2e32));
        g.fillPath (slice);

        float midAngle = (startAngle + endAngle) * 0.5f - juce::MathConstants<float>::halfPi;
        float textR = (outerR + innerR) * 0.5f;
        g.setColour (isLit ? juce::Colours::black : juce::Colours::lightgrey);
        g.setFont (12.0f);
        g.drawText (noteNames[i],
                    (int)(center.x + std::cos (midAngle) * textR - 15),
                    (int)(center.y + std::sin (midAngle) * textR - 10),
                    30, 20, juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff1c1c1e));
    g.fillEllipse (center.x - innerR + 4, center.y - innerR + 4, (innerR - 4) * 2, (innerR - 4) * 2);
    g.setColour (juce::Colour (0xfff28b82));
    int midiNote = audioProcessor.activeMidiNote.load();
    g.drawText (midiNote > 0 ? juce::MidiMessage::getMidiNoteName (midiNote, true, true, 3) : "--",
                (int)center.x - 25, (int)center.y - 12, 50, 24, juce::Justification::centred);

    struct DialInfo { const char* label; float val; float x; float y; juce::Colour col; };
    DialInfo dials[4] = {
        { "aaa", audioProcessor.vowelA.load(), 680.0f, 155.0f, juce::Colour (0xfff28b82) },
        { "eee", audioProcessor.vowelE.load(), 615.0f, 220.0f, juce::Colour (0xfff28b82) },
        { "ooo", audioProcessor.vowelO.load(), 745.0f, 220.0f, juce::Colour (0xfff28b82) },
        { "env", audioProcessor.envCC.load(),  680.0f, 285.0f, juce::Colour (0xffffe082) }
    };

    for (const auto& d : dials)
    {
        float r = 34.0f;
        g.setColour (juce::Colour (0xff2e2e32));
        g.drawEllipse (d.x - r, d.y - r, r * 2, r * 2, 4.0f);

        juce::Path arc;
        arc.addCentredArc (d.x, d.y, r, r, 0.0f, -2.3f, -2.3f + d.val * 4.6f, true);
        g.setColour (d.col);
        g.strokePath (arc, juce::PathStrokeType (4.0f));

        g.setColour (juce::Colours::white);
        g.setFont (12.0f);
        g.drawText (d.label, (int)(d.x - 25), (int)(d.y - 10), 50, 20, juce::Justification::centred);
    }

    float kbX = 270.0f, kbY = 405.0f, whiteW = 24.0f, whiteH = 55.0f;
    const int whitePattern[14] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23 };
    for (int i = 0; i < 14; ++i)
    {
        bool active = (midiNote > 0 && (midiNote % 24) == whitePattern[i]);
        g.setColour (active ? juce::Colour (0xfff28b82) : juce::Colour (0xffdcdce0));
        g.fillRoundedRectangle (kbX + i * whiteW, kbY, whiteW - 2.0f, whiteH, 3.0f);
    }
}

void DublerBeatboxEditor::resized()
{
    triggersBtn.setBounds (34, 70, 90, 26);
    trigSensSlider.setBounds (125, 73, 85, 20);

    pitchBtn.setBounds (275, 70, 75, 26);
    inputLevelSlider.setBounds (460, 73, 85, 20);
    stickinessSlider.setBounds (660, 73, 85, 20);

    keyBox.setBounds (325, 368, 55, 24);
    scaleBox.setBounds (385, 368, 95, 24);
    chordsBtn.setBounds (495, 368, 80, 24);
    octaveBox.setBounds (690, 368, 55, 24);
}
