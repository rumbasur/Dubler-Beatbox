#pragma once
#include "PluginProcessor.h"

class DublerBeatboxEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DublerBeatboxEditor (DublerBeatboxProcessor&);
    ~DublerBeatboxEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    DublerBeatboxProcessor& audioProcessor;

    juce::ToggleButton triggersBtn { "Triggers" };
    juce::ToggleButton pitchBtn    { "Pitch" };
    juce::ToggleButton chordsBtn   { "Chords" };

    juce::Slider trigSensSlider, inputLevelSlider, stickinessSlider;
    juce::ComboBox keyBox, scaleBox, octaveBox;

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<ButtonAttachment> trigAtt, pitchAtt, chordsAtt;
    std::unique_ptr<SliderAttachment> sensAtt, inAtt, stickAtt;
    std::unique_ptr<ComboAttachment> keyAtt, scaleAtt, octAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DublerBeatboxEditor)
};
