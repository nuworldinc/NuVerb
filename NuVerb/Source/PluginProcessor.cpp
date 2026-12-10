#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NuVerbProcessor::createParameterLayout()
{
    using P = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<C> ("mode", "Mode",
        juce::StringArray { "Small Room", "Echo Room", "Pure Plate", "Hall", "Church", "Concert Hall" },
        ReverbEngine::EchoRoom));
    params.push_back (std::make_unique<C> ("size", "Size",
        juce::StringArray { "Small", "Medium", "Large" }, ReverbEngine::Medium));
    params.push_back (std::make_unique<C> ("speaker", "Speaker",
        juce::StringArray { "Grand Cabinet", "Focus Box", "Heritage Hi-Fi" }, ReverbEngine::GrandCabinet));
    params.push_back (std::make_unique<C> ("mic", "Microphone",
        juce::StringArray { "Warm Amber", "Clear Crystal", "Dark Velvet" }, ReverbEngine::WarmAmber));
    params.push_back (std::make_unique<P> ("distance", "Distance",
        juce::NormalisableRange<float> (3.0f, 60.0f, 0.1f), 12.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ft")));
    params.push_back (std::make_unique<P> ("decay", "Decay",
        juce::NormalisableRange<float> (0.5f, 2.0f, 0.01f), 1.0f,
        juce::AudioParameterFloatAttributes().withLabel ("x")));
    params.push_back (std::make_unique<P> ("mix", "Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));
    params.push_back (std::make_unique<P> ("brightness", "Brightness",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));
    params.push_back (std::make_unique<B> ("bypass", "Bypass", false));
    return { params.begin(), params.end() };
}

int NuVerbProcessor::defaultSpeakerForMode (int mode)
{
    switch (mode)
    {
        case ReverbEngine::SmallRoom: return ReverbEngine::FocusBox;
        case ReverbEngine::Church:    return ReverbEngine::HeritageHiFi;
        default:                      return ReverbEngine::GrandCabinet;
    }
}

float NuVerbProcessor::defaultDistanceForMode (int mode)
{
    switch (mode)
    {
        case ReverbEngine::SmallRoom:   return 6.0f;
        case ReverbEngine::EchoRoom:    return 12.0f;
        case ReverbEngine::Hall:        return 28.0f;
        case ReverbEngine::Church:      return 45.0f;
        case ReverbEngine::ConcertHall: return 60.0f;
        default:                        return 12.0f;
    }
}

NuVerbProcessor::NuVerbProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "NuVerbParams", createParameterLayout())
{
    modeParam       = parameters.getRawParameterValue ("mode");
    sizeParam       = parameters.getRawParameterValue ("size");
    speakerParam    = parameters.getRawParameterValue ("speaker");
    micParam        = parameters.getRawParameterValue ("mic");
    distanceParam   = parameters.getRawParameterValue ("distance");
    decayParam      = parameters.getRawParameterValue ("decay");
    mixParam        = parameters.getRawParameterValue ("mix");
    brightnessParam = parameters.getRawParameterValue ("brightness");
    bypassParam     = parameters.getRawParameterValue ("bypass");
}

bool NuVerbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && out == juce::AudioChannelSet::stereo();
}

void NuVerbProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    lastMode = -1; // force refresh
    refreshEngineSettings (true);
}

void NuVerbProcessor::refreshEngineSettings (bool force)
{
    int mode    = (int) *modeParam;
    int size    = (int) *sizeParam;
    int speaker = (int) *speakerParam;
    int mic     = (int) *micParam;
    float dist  = *distanceParam;
    float decay = *decayParam;
    float bright = *brightnessParam;

    if (! force && mode == lastMode && size == lastSize && speaker == lastSpeaker
        && mic == lastMic && dist == lastDistance && decay == lastDecay && bright == lastBrightness)
        return;

    ReverbEngine::Settings s;
    s.mode = mode; s.size = size; s.speaker = speaker; s.mic = mic;
    s.distanceFt = dist; s.decayMult = decay; s.brightnessDb = bright;
    engine.setSettings (s);

    lastMode = mode; lastSize = size; lastSpeaker = speaker; lastMic = mic;
    lastDistance = dist; lastDecay = decay; lastBrightness = bright;
}

void NuVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    refreshEngineSettings (false);

    const bool bypass = *bypassParam > 0.5f;
    const float mix01 = *mixParam * 0.01f;
    const int numCh = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    if (bypass)
    {
        // True bypass: samples pass untouched (bench proves bit-exact).
        for (int ch = 0; ch < numCh; ++ch)
        {
            float peak = 0.0f;
            auto* d = buffer.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i) peak = juce::jmax (peak, std::abs (d[i]));
            peakLevels[(size_t) juce::jmin (1, ch)].store (peak);
        }
        return;
    }

    // Mono input: duplicate into both channels for the stereo engine.
    if (numCh == 1)
    {
        auto* d = buffer.getWritePointer (0);
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float l = d[i], r = d[i];
            engine.processSample (l, r, mix01);
            d[i] = 0.5f * (l + r);
            peak = juce::jmax (peak, std::abs (d[i]));
        }
        peakLevels[0].store (peak); peakLevels[1].store (peak);
        return;
    }

    auto* dl = buffer.getWritePointer (0);
    auto* dr = buffer.getWritePointer (1);
    float peakL = 0.0f, peakR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float l = dl[i], r = dr[i];
        engine.processSample (l, r, mix01);
        dl[i] = l; dr[i] = r;
        peakL = juce::jmax (peakL, std::abs (l));
        peakR = juce::jmax (peakR, std::abs (r));
    }
    peakLevels[0].store (peakL);
    peakLevels[1].store (peakR);
}

juce::AudioProcessorEditor* NuVerbProcessor::createEditor()
{
    return new NuVerbEditor (*this);
}

void NuVerbProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void NuVerbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (parameters.state.getType()))
    {
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
        lastMode = -1;
        refreshEngineSettings (true);
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NuVerbProcessor();
}
