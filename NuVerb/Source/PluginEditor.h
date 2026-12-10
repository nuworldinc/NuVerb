#pragma once

#include "PluginProcessor.h"

//==============================================================================
/** NuVerb editor — built to the approved Dec 9 faces: black-and-gold,
    3D room view (fixed speaker, sliding mic, gold distance line), Pure Plate
    panel, fitted speaker + carried mic selectors, size switch, ON AIR /
    OFF AIR sign tied to bypass (room goes dark when bypassed). */
class NuVerbEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit NuVerbEditor (NuVerbProcessor& p);
    ~NuVerbEditor() override = default;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void setChoiceParam (const juce::String& id, int index);
    void applyModeDefaults (int mode);
    void drawStageArt (juce::Graphics& g);
    void drawPanelSign (juce::Graphics& g);
    void applyBypassColours (bool bypass);
    const juce::Image& artForMode (int mode, bool bypass);
    juce::Image makeDarkVersion (const juce::Image& src);

    NuVerbProcessor& processor;

    juce::TextButton modeButtons[6];
    juce::TextButton sizeButtons[3];
    juce::TextButton bypassButton { "BYPASS" };
    juce::ComboBox speakerBox, micBox;
    juce::Label speakerLabel { {}, "SPEAKER" }, micLabel { {}, "MICROPHONE" };
    juce::Label sizeLabel { {}, "SIZE" };
    juce::Slider distanceSlider, decaySlider, mixSlider, brightnessSlider;
    juce::Label distanceLabel { {}, "DISTANCE" }, decayLabel { {}, "DECAY" },
                mixLabel { {}, "MIX" }, brightnessLabel { {}, "BRIGHTNESS" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttachment> distanceAtt, decayAtt, mixAtt, brightnessAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt;
    std::unique_ptr<ComboAttachment> speakerAtt, micAtt;

    juce::Rectangle<int> stageBounds;
    int lastModeSeen = -1;
    int lastSizeSeen = -1;
    float lastDistanceSeen = -1.0f;
    bool lastBypassSeen = false;

    // Approved face art (BinaryData, loaded in the constructor). Indexed by
    // ReverbEngine::Mode. darkArt holds the lazily-built darkened/desaturated
    // bypass treatment of each mode's live art (Echo Room bypass uses its own
    // approved BYPASSED render instead).
    juce::Image faceArt[6];
    juce::Image echoBypassArt;
    juce::Image darkArt[6];
    bool darkReady[6] = {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuVerbEditor)
};
