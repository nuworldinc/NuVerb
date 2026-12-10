//==============================================================================
/** Offline renderer: renders a WAV through NuVerb at named settings and
    writes the result, for Duke's A/B listening prep on Sonny's test vocal.
    Usage: NuVerbRender <in.wav> <outPrefix>
    Writes <outPrefix>--echo-room.wav and <outPrefix>--pure-plate.wav at the
    approved defaults (Medium, fitted speaker, Warm Amber, mode distance,
    Mix 30%). */
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/PluginProcessor.h"
#include <cstdio>

static bool renderFile (NuVerbProcessor& proc, const juce::AudioBuffer<float>& in,
                        double sr, const juce::File& outFile)
{
    juce::AudioBuffer<float> buf (2, in.getNumSamples());
    buf.copyFrom (0, 0, in, 0, 0, in.getNumSamples());
    if (in.getNumChannels() > 1) buf.copyFrom (1, 0, in, 1, 0, in.getNumSamples());
    else buf.copyFrom (1, 0, in, 0, 0, in.getNumSamples());

    // Process in 512-sample blocks over a view.
    juce::MidiBuffer midi;
    int total = buf.getNumSamples();
    juce::AudioBuffer<float> work (2, total);
    work.makeCopyOf (buf);
    for (int pos = 0; pos < total; pos += 512)
    {
        int n = juce::jmin (512, total - pos);
        juce::AudioBuffer<float> sub (work.getArrayOfWritePointers(), 2, pos, n);
        proc.processBlock (sub, midi);
    }
    // Tail: append 3 s of processed silence.
    int tailLen = (int) (3.0 * sr);
    juce::AudioBuffer<float> full (2, total + tailLen);
    full.copyFrom (0, 0, work, 0, 0, total);
    full.copyFrom (1, 0, work, 1, 0, total);
    for (int pos = 0; pos < tailLen; pos += 512)
    {
        int n = juce::jmin (512, tailLen - pos);
        juce::AudioBuffer<float> sub (full.getArrayOfWritePointers(), 2, total + pos, n);
        sub.clear();
        proc.processBlock (sub, midi);
    }

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (outFile), sr, 2, 24, {}, 0));
    if (writer == nullptr) return false;
    return writer->writeFromAudioSampleBuffer (full, 0, full.getNumSamples());
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: NuVerbRender <in.wav> <outPrefix>\n"); return 2; }
    juce::File inFile (juce::String (argv[1]).unquoted());
    juce::String prefix (argv[2]);

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (inFile));
    if (reader == nullptr) { std::printf ("cannot read %s\n", inFile.getFullPathName().toRawUTF8()); return 2; }
    juce::AudioBuffer<float> in ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&in, 0, (int) reader->lengthInSamples, 0, true, true);
    double sr = reader->sampleRate;

    struct Job { int mode; const char* suffix; };
    for (auto job : { Job { ReverbEngine::EchoRoom, "--echo-room" }, Job { ReverbEngine::PurePlate, "--pure-plate" } })
    {
        NuVerbProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        proc.modeParam->store ((float) job.mode);
        proc.speakerParam->store ((float) NuVerbProcessor::defaultSpeakerForMode (job.mode));
        proc.distanceParam->store (NuVerbProcessor::defaultDistanceForMode (job.mode));
        juce::File out (prefix + job.suffix + ".wav");
        out.deleteFile();
        bool ok = renderFile (proc, in, sr, out);
        std::printf ("%s -> %s\n", job.suffix, ok ? out.getFullPathName().toRawUTF8() : "FAILED");
        if (! ok) return 1;
    }
    return 0;
}
