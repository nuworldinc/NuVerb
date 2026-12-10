#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "ReverbEngine.h"

//==============================================================================
/**
    NuVerb v1.0.0 — studio reverb. "NuVerb by Nu Legacy", NuWorld Inc.

    Six modes (Dec 9, 2026 consolidation): Small Room, Echo Room, Pure Plate,
    Hall, Church, Concert Hall. Small Plate is folded into Pure Plate at size
    Small. Room modes are echo-chamber style: a fixed speaker plays the voice
    into a 3D room, a microphone picks it back up; Distance slides the mic.
    Rooms and the plate carry a Small / Medium / Large size switch (Medium
    opens). The speaker is fitted per room by default but freely changeable
    (and remembered); the microphone is matched to the singer and does NOT
    change with the room. Pure Plate has no room/speaker/mic — Brightness is
    its own control.

    No third-party brand names anywhere on the face or in copy.
*/
class NuVerbProcessor : public juce::AudioProcessor
{
public:
    NuVerbProcessor();
    ~NuVerbProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NuVerb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;

    std::atomic<float>* modeParam       = nullptr;
    std::atomic<float>* sizeParam       = nullptr;
    std::atomic<float>* speakerParam    = nullptr;
    std::atomic<float>* micParam        = nullptr;
    std::atomic<float>* distanceParam   = nullptr;
    std::atomic<float>* decayParam      = nullptr;
    std::atomic<float>* mixParam        = nullptr;
    std::atomic<float>* brightnessParam = nullptr;
    std::atomic<float>* bypassParam     = nullptr;

    float getPeak (int ch) const { return peakLevels[(size_t) juce::jlimit (0, 1, ch)].load(); }
    bool isBypassed() const { return bypassParam != nullptr && *bypassParam > 0.5f; }

    // Default speaker fitted to each room mode (index per ReverbEngine::Mode).
    static int defaultSpeakerForMode (int mode);
    // Default mic distance (feet) per mode.
    static float defaultDistanceForMode (int mode);

private:
    void refreshEngineSettings (bool force);

    ReverbEngine engine;
    double currentSampleRate = 48000.0;
    int lastMode = -1, lastSize = -1, lastSpeaker = -1, lastMic = -1;
    float lastDistance = -1.0f, lastDecay = -1.0f, lastBrightness = -999.0f;
    std::array<std::atomic<float>, 2> peakLevels { 0.0f, 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuVerbProcessor)
};
