//==============================================================================
/** Renders the REAL NuVerb editor (instantiated from the built plugin code,
    exactly as a user sees it) to PNGs for the face-asset pass check against
    the approved designs. These are screenshots of the built editor, NOT the
    design mockup art. Headless snapshot — no window is opened.
    Usage: NuVerbShot <outDir> */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <vector>

static bool shot (NuVerbProcessor& proc, const juce::File& file)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    if (ed == nullptr) return false;
    ed->setSize (940, 580);
    // APVTS attachments deliver their initial values asynchronously; pump
    // the message loop briefly so the snapshot shows the editor exactly as
    // it settles in real use (knobs/combos at the current parameter values).
    if (auto* mm = juce::MessageManager::getInstance())
    {
        struct Stopper : juce::Timer
        {
            void timerCallback() override
            {
                stopTimer();
                if (auto* m = juce::MessageManager::getInstance()) m->stopDispatchLoop();
            }
        };
        Stopper stopper;
        stopper.startTimer (300);
        mm->runDispatchLoop();
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), false, 1.0f);
    file.deleteFile(); // FileOutputStream does not truncate in this JUCE build
    juce::FileOutputStream stream (file);
    if (! stream.openedOk()) return false;
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, stream);
}

struct ShotSpec { const char* file; int mode; int size; bool bypass; };

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: NuVerbShot <outDir>\n"); return 2; }
    juce::File dir (juce::String (argv[1]).unquoted());
    dir.createDirectory();

    NuVerbProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);

    using M = ReverbEngine;
    const std::vector<ShotSpec> shots = {
        { "small-room--live.png",              M::SmallRoom,   M::Medium, false },
        { "echo-room--live-on-air.png",        M::EchoRoom,    M::Medium, false },
        { "echo-room--bypassed-off-air.png",   M::EchoRoom,    M::Medium, true  },
        { "pure-plate--size-small.png",        M::PurePlate,   M::Small,  false },
        { "pure-plate--size-medium.png",       M::PurePlate,   M::Medium, false },
        { "pure-plate--size-large.png",        M::PurePlate,   M::Large,  false },
        { "pure-plate--bypassed-off-air.png",  M::PurePlate,   M::Medium, true  },
        { "hall--live.png",                    M::Hall,        M::Medium, false },
        { "church--live.png",                  M::Church,      M::Medium, false },
        { "concert-hall--live.png",            M::ConcertHall, M::Medium, false },
    };

    bool allOk = true;
    for (const auto& s : shots)
    {
        // Parameters are set BEFORE the editor is created (shot() builds a
        // fresh editor each time, and its constructor syncs to the params).
        proc.modeParam->store ((float) s.mode);
        proc.sizeParam->store ((float) s.size);
        proc.bypassParam->store (s.bypass ? 1.0f : 0.0f);
        // Mirror what clicking the mode button does in real use: the room's
        // fitted default distance is applied (applyModeDefaults).
        if (auto* dp = proc.parameters.getParameter ("distance"))
            dp->setValueNotifyingHost (dp->getNormalisableRange().convertTo0to1 (
                NuVerbProcessor::defaultDistanceForMode (s.mode)));
        if (auto* sp = proc.parameters.getParameter ("speaker"))
            sp->setValueNotifyingHost (sp->getNormalisableRange().convertTo0to1 (
                (float) NuVerbProcessor::defaultSpeakerForMode (s.mode)));
        bool ok = shot (proc, dir.getChildFile (s.file));
        std::printf ("shot %-34s %s\n", s.file, ok ? "OK" : "FAILED");
        allOk = allOk && ok;
    }
    proc.bypassParam->store (0.0f);
    return allOk ? 0 : 1;
}
