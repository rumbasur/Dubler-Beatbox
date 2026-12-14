#include "PluginProcessor.h"
#include "PluginEditor.h"

DublerBeatboxProcessor::DublerBeatboxProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::mono(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::mono(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout DublerBeatboxProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterBool> ("triggersOn", "Triggers", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("trigSens", "Trigger Sensitivity", 0.01f, 0.50f, 0.08f));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("pitchOn", "Pitch", true));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("inputThresh", "Input Level", 0.005f, 0.30f, 0.025f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("stickiness", "Stickiness", 0.0f, 1.0f, 0.35f));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("rootKey", "Key",
        juce::StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> ("scaleType", "Scale",
        juce::StringArray { "Chromatic", "Major", "Minor" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("chordsOn", "Chords", false));
    params.push_back (std::make_unique<juce::AudioParameterInt> ("octave", "Octave", -2, 2, 0));

    return { params.begin(), params.end() };
}

void DublerBeatboxProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    noteActive = false;
    lastSentNote = -1;
    cooldown = 0;
    ringBuffer.fill (0.0f);
    ringWritePos = 0;
}

void DublerBeatboxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    midiMessages.clear();
    const int numSamples = buffer.getNumSamples();
    const float* data = buffer.getReadPointer (0);

    for (int i = 0; i < numSamples; ++i)
    {
        ringBuffer[ringWritePos] = data[i];
        ringWritePos = (ringWritePos + 1) % ringSize;
    }

    float rms = buffer.getRMSLevel (0, 0, numSamples);
    currentInputLevel.store (rms);

    bool triggersEnabled = apvts.getRawParameterValue ("triggersOn")->load() > 0.5f;
    bool pitchEnabled    = apvts.getRawParameterValue ("pitchOn")->load() > 0.5f;
    float trigSens       = apvts.getRawParameterValue ("trigSens")->load();
    float pitchThresh    = apvts.getRawParameterValue ("inputThresh")->load();
    int rootKey          = (int) apvts.getRawParameterValue ("rootKey")->load();
    int scaleType        = (int) apvts.getRawParameterValue ("scaleType")->load();
    bool chordsOn        = apvts.getRawParameterValue ("chordsOn")->load() > 0.5f;
    int octave           = (int) apvts.getRawParameterValue ("octave")->load();

    float envVal = juce::jlimit (0.0f, 1.0f, rms * 6.0f);
    envCC.store (envVal);
    if (envVal > 0.05f)
        midiMessages.addEvent (juce::MidiMessage::controllerEvent (1, 11, (int)(envVal * 127.0f)), 0);

    if (cooldown > 0)
        cooldown -= numSamples;

    float activeThreshold = (triggersEnabled && !pitchEnabled) ? trigSens : pitchThresh;

    if (triggersEnabled && !pitchEnabled)
    {
        if (rms > activeThreshold && !noteActive && cooldown <= 0)
        {
            int velocity = juce::jlimit (50, 127, (int)(rms * 450.0f));
            int pad = detectPercussionPad (data, numSamples);
            const int gmDrumNotes[8] = { 36, 38, 42, 39, 51, 50, 63, 56 };
            int note = gmDrumNotes[pad];

            midiMessages.addEvent (juce::MidiMessage::noteOn (10, note, (juce::uint8)velocity), 0);
            lastSentNote = note;
            activeTriggerPad.store (pad);
            noteActive = true;
            cooldown = (int)(sr * 0.065);
        }
        else if (rms < (activeThreshold * 0.55f) && noteActive)
        {
            midiMessages.addEvent (juce::MidiMessage::allNotesOff (10), 0);
            noteActive = false;
            lastSentNote = -1;
            activeTriggerPad.store (-1);
        }
    }
    else if (pitchEnabled)
    {
        if (rms > activeThreshold)
        {
            int detected = detectPitchYin();
            if (detected > 0)
            {
                int quantized = quantizeToScale (detected + (octave * 12), rootKey, scaleType);
                quantized = juce::jlimit (24, 108, quantized);

                if (!noteActive || (quantized != lastSentNote && cooldown <= 0))
                {
                    if (noteActive && lastSentNote > 0)
                        midiMessages.addEvent (juce::MidiMessage::allNotesOff (1), 0);

                    int velocity = juce::jlimit (55, 127, (int)(rms * 450.0f));
                    midiMessages.addEvent (juce::MidiMessage::noteOn (1, quantized, (juce::uint8)velocity), 0);

                    if (chordsOn)
                    {
                        int third = quantizeToScale (quantized + 4, rootKey, scaleType);
                        int fifth = quantizeToScale (quantized + 7, rootKey, scaleType);
                        midiMessages.addEvent (juce::MidiMessage::noteOn (1, third, (juce::uint8)(velocity * 0.85f)), 0);
                        midiMessages.addEvent (juce::MidiMessage::noteOn (1, fifth, (juce::uint8)(velocity * 0.85f)), 0);
                    }

                    lastSentNote = quantized;
                    activeMidiNote.store (quantized);
                    activePitchClass.store (quantized % 12);
                    noteActive = true;
                    cooldown = (int)(sr * 0.035);
                }
            }
        }
        else if (rms < (activeThreshold * 0.6f) && noteActive)
        {
            midiMessages.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            noteActive = false;
            lastSentNote = -1;
            activeMidiNote.store (-1);
            activePitchClass.store (-1);
        }
    }

    buffer.clear();
}

int DublerBeatboxProcessor::detectPercussionPad (const float* data, int numSamples)
{
    int zcr = 0;
    for (int i = 1; i < numSamples; ++i)
        if ((data[i - 1] >= 0.0f && data[i] < 0.0f) || (data[i - 1] < 0.0f && data[i] >= 0.0f))
            zcr++;

    float ratio = (float)zcr / (float)numSamples;
    vowelA.store (juce::jlimit (0.0f, 1.0f, 1.0f - ratio * 4.0f));
    vowelE.store (juce::jlimit (0.0f, 1.0f, ratio * 3.0f));
    vowelO.store (juce::jlimit (0.0f, 1.0f, 0.5f - std::abs (ratio - 0.15f) * 3.0f));

    if (ratio < 0.07f) return 0;
    if (ratio < 0.14f) return 1;
    if (ratio < 0.22f) return 3;
    return 2;
}

int DublerBeatboxProcessor::detectPitchYin()
{
    constexpr int halfSize = ringSize / 2;
    std::array<float, halfSize> yinBuffer {};

    std::array<float, ringSize> window {};
    for (int i = 0; i < ringSize; ++i)
        window[i] = ringBuffer[(ringWritePos + i) % ringSize];

    int minTau = juce::jmax (16, (int)(sr / 900.0));
    int maxTau = juce::jmin (halfSize - 1, (int)(sr / 65.0));

    for (int tau = 1; tau <= maxTau; ++tau)
    {
        float sum = 0.0f;
        for (int i = 0; i < halfSize; ++i)
        {
            float delta = window[i] - window[i + tau];
            sum += delta * delta;
        }
        yinBuffer[tau] = sum;
    }

    yinBuffer[0] = 1.0f;
    float runningSum = 0.0f;
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        runningSum += yinBuffer[tau];
        yinBuffer[tau] *= (tau / runningSum);
    }

    int bestTau = -1;
    const float threshold = 0.18f;
    for (int tau = minTau; tau <= maxTau; ++tau)
    {
        if (yinBuffer[tau] < threshold)
        {
            while (tau + 1 <= maxTau && yinBuffer[tau + 1] < yinBuffer[tau])
                tau++;
            bestTau = tau;
            break;
        }
    }

    if (bestTau <= 0) return -1;

    float betterTau = (float)bestTau;
    if (bestTau > 1 && bestTau < maxTau)
    {
        float s0 = yinBuffer[bestTau - 1];
        float s1 = yinBuffer[bestTau];
        float s2 = yinBuffer[bestTau + 1];
        float denom = 2.0f * (2.0f * s1 - s2 - s0);
        if (std::abs (denom) > 1e-6f)
            betterTau += (s2 - s0) / denom;
    }

    double freq = sr / (double)betterTau;
    return (int)std::round (69.0 + 12.0 * std::log2 (freq / 440.0));
}

int DublerBeatboxProcessor::quantizeToScale (int note, int root, int scaleType)
{
    if (scaleType == 0) return note;
    const int majorIntervals[7] = { 0, 2, 4, 5, 7, 9, 11 };
    const int minorIntervals[7] = { 0, 2, 3, 5, 7, 8, 10 };
    const int* scale = (scaleType == 1) ? majorIntervals : minorIntervals;

    int rel = (note - root + 120) % 12;
    int closest = scale[0];
    int minDiff = 99;
    for (int i = 0; i < 7; ++i)
    {
        int diff = std::abs (rel - scale[i]);
        if (diff < minDiff) { minDiff = diff; closest = scale[i]; }
    }
    return note - rel + closest;
}

void DublerBeatboxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void DublerBeatboxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* DublerBeatboxProcessor::createEditor()
{
    return new DublerBeatboxEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DublerBeatboxProcessor();
}
