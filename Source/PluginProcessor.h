#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

class DublerBeatboxProcessor : public juce::AudioProcessor
{
public:
    DublerBeatboxProcessor();
    ~DublerBeatboxProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Dubler Beatbox"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> currentInputLevel { 0.0f };
    std::atomic<int> activePitchClass { -1 };
    std::atomic<int> activeMidiNote { -1 };
    std::atomic<int> activeTriggerPad { -1 };
    std::atomic<float> vowelA { 0.0f }, vowelE { 0.0f }, vowelO { 0.0f }, envCC { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    double sr = 44100.0;
    bool noteActive = false;
    int lastSentNote = -1;
    int cooldown = 0;

    // Búfer circular de 2048 muestras para detectar notas graves y agudas con precisión
    static constexpr int ringSize = 2048;
    std::array<float, ringSize> ringBuffer {};
    int ringWritePos = 0;

    int detectPercussionPad (const float* data, int numSamples);
    int detectPitchYin();
    int quantizeToScale (int midiNote, int rootKey, int scaleType);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DublerBeatboxProcessor)
};
