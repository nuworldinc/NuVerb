#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

//==============================================================================
/**
    NuVerb reverb engine (Duke's bench-verifiable core).

    Signal path, echo-chamber style:
      dry -> SPEAKER tone (what is played into the room)
          -> pre-delay (mic DISTANCE)
          -> early reflections (room geometry taps)
          -> late tail: 8 feedback comb filters with in-loop damping,
             followed by two series allpass diffusers per channel
          -> MIC tone (what the microphone hears)
          -> wet/dry MIX.

    Pure Plate swaps the geometry: no early taps, denser diffusion, longer
    smoother tail, BRIGHTNESS shelf on the wet path.

    Every mode/size combination is a distinct parameter set (base decay,
    damping, diffusion, tap pattern, comb scaling). Size changes the room
    itself (comb lengths scale), not just the decay time, and the bench
    harness proves adjacent sizes measure differently at matched settings.
*/
class ReverbEngine
{
public:
    enum Mode    { SmallRoom = 0, EchoRoom, PurePlate, Hall, Church, ConcertHall, numModes };
    enum Size    { Small = 0, Medium, Large, numSizes };
    enum Speaker { GrandCabinet = 0, FocusBox, HeritageHiFi, numSpeakers };
    enum Mic     { WarmAmber = 0, ClearCrystal, DarkVelvet, numMics };

    struct Settings
    {
        int   mode = EchoRoom;
        int   size = Medium;
        int   speaker = GrandCabinet;
        int   mic = WarmAmber;
        float distanceFt = 12.0f;
        float decayMult = 1.0f;     // DECAY knob, 0.5..2.0
        float brightnessDb = 0.0f;  // plate only, -12..+12
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        buildBuffers();
        reset();
    }

    void reset()
    {
        for (auto& c : combsL) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& c : combsR) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& d : preDelay) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& e : earlyBuf) std::fill (e.begin(), e.end(), 0.0f);
        combPos.fill (0); apState.fill (0.0f);
        prePos = 0; earlyPos = 0;
        dampStateL.fill (0.0f); dampStateR.fill (0.0f);
    }

    void setSettings (const Settings& s)
    {
        settings = s;
        computeDerived();
    }

    // Process one stereo sample pair in place: inputs are dry, outputs are
    // the wet+dry blend at the given mix (0..1 wet).
    void processSample (float& l, float& r, float mix01)
    {
        // Speaker tone: what is played into the room.
        float inL = spkToneL.process (l, spkLowCoef) * spkTrim;
        float inR = spkToneR.process (r, spkLowCoef) * spkTrim;

        // Pre-delay = mic distance.
        preDelay[0][(size_t) prePos] = inL;
        preDelay[1][(size_t) prePos] = inR;
        int readPos = prePos - preDelaySamples;
        if (readPos < 0) readPos += preDelayLen;
        float pdL = preDelay[0][(size_t) readPos];
        float pdR = preDelay[1][(size_t) readPos];
        prePos = (prePos + 1) % preDelayLen;

        // Early reflections.
        earlyBuf[0][(size_t) earlyPos] = pdL;
        earlyBuf[1][(size_t) earlyPos] = pdR;
        float erL = 0.0f, erR = 0.0f;
        for (int t = 0; t < numEarlyTaps; ++t)
        {
            int p = earlyPos - earlyTapSamples[t];
            while (p < 0) p += earlyLen;
            erL += earlyTapGains[t] * earlyBuf[0][(size_t) p];
            erR += earlyTapGains[t] * earlyBuf[1][(size_t) p];
        }
        earlyPos = (earlyPos + 1) % earlyLen;

        // Late tail: parallel feedback combs -> series allpass diffusion.
        float tailInL = pdL * tailInputGain, tailInR = pdR * tailInputGain;
        float sumL = 0.0f, sumR = 0.0f;
        for (int i = 0; i < numCombs; ++i)
        {
            sumL += combStep (combsL[(size_t) i], combPos[(size_t) i], combLenL[(size_t) i],
                              tailInL, dampStateL[(size_t) i]);
            sumR += combStep (combsR[(size_t) i], combPos[(size_t) i], combLenR[(size_t) i],
                              tailInR, dampStateR[(size_t) i]);
        }
        float wetL = sumL * combScale, wetR = sumR * combScale;
        wetL = allpassStep (wetL, 0); wetL = allpassStep (wetL, 1);
        wetR = allpassStep (wetR, 2); wetR = allpassStep (wetR, 3);
        if (plateDiffuse)
        {
            wetL = allpassStep (wetL, 4); wetR = allpassStep (wetR, 5);
        }

        wetL += erL * earlyGain;
        wetR += erR * earlyGain;

        // Mic tone + plate brightness on the wet path.
        wetL = micToneL.process (wetL, micLowCoef) * micTrim;
        wetR = micToneR.process (wetR, micLowCoef) * micTrim;
        if (settings.mode == PurePlate)
        {
            wetL = brightToneL.process (wetL, brightCoef);
            wetR = brightToneR.process (wetR, brightCoef);
        }

        float dry = 1.0f - 0.5f * mix01;
        l = l * dry + wetL * mix01 * wetTrim;
        r = r * dry + wetR * mix01 * wetTrim;
    }

    // Measured helpers for the bench harness.
    float getPreDelayMs() const { return 1000.0f * (float) preDelaySamples / (float) sr; }
    float getBaseDecaySeconds() const { return baseDecaySec; }

private:
    struct BlendLow
    {
        float z = 0.0f;
        float process (float x, float coef) { z += coef * (x - z); return z; }
    };

    static constexpr int numCombs = 8;
    static constexpr int numEarlyTaps = 6;

    void buildBuffers()
    {
        int maxComb = (int) (sr * 0.12) + 16;
        for (auto& c : combsL) c.assign ((size_t) maxComb, 0.0f);
        for (auto& c : combsR) c.assign ((size_t) maxComb, 0.0f);
        preDelayLen = (int) (sr * 0.12) + 16;
        for (auto& d : preDelay) d.assign ((size_t) preDelayLen, 0.0f);
        earlyLen = (int) (sr * 0.35) + 16;
        for (auto& e : earlyBuf) e.assign ((size_t) earlyLen, 0.0f);
        computeDerived();
    }

    float combStep (std::vector<float>& buf, int& pos, int len, float in, float& dampZ)
    {
        float y = buf[(size_t) pos];
        dampZ += dampCoef * (y - dampZ);          // in-loop damping (lowpass)
        buf[(size_t) pos] = in + dampZ * feedback;
        pos = (pos + 1) % len;
        return y;
    }

    float allpassStep (float x, int idx)
    {
        // Schroeder allpass using a short delay held in a small ring.
        auto& ring = apRings[(size_t) idx];
        int len = apLens[idx];
        int& p = apPos[idx];
        float delayed = ring[(size_t) p];
        float y = -apGain * x + delayed;
        ring[(size_t) p] = x + apGain * y;
        p = (p + 1) % len;
        apState[(size_t) idx] = y;
        return y;
    }

    void computeDerived()
    {
        // ---- Mode table (base decay at Medium, seconds to -60 dB) --------
        struct ModeInfo { float decay; float dampHz; float earlyGain; float diffuse; bool plate; };
        static const ModeInfo modes[numModes] = {
            { 0.55f, 5200.0f, 0.50f, 0.45f, false },  // Small Room
            { 1.45f, 4200.0f, 0.42f, 0.55f, false },  // Echo Room
            { 3.20f, 6800.0f, 0.00f, 0.80f, true  },  // Pure Plate
            { 2.40f, 3600.0f, 0.36f, 0.60f, false },  // Hall
            { 3.80f, 3000.0f, 0.32f, 0.62f, false },  // Church
            { 3.10f, 3300.0f, 0.34f, 0.60f, false },  // Concert Hall
        };
        static const float sizeDecayMult[numSizes] = { 0.62f, 1.0f, 1.62f };
        static const float sizeLenMult[numSizes]   = { 0.70f, 1.0f, 1.45f };

        const auto& mi = modes[settings.mode];
        plateDiffuse = mi.plate;
        baseDecaySec = mi.decay * sizeDecayMult[settings.size] * settings.decayMult;
        earlyGain = mi.earlyGain * (settings.mode == PurePlate ? 0.0f : 1.0f);

        // Comb lengths (Freeverb-derived primes at 44.1k, scaled).
        static const int baseLens[numCombs] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        float lenMult = sizeLenMult[settings.size] * (mi.plate ? 0.82f : 1.0f);
        for (int i = 0; i < numCombs; ++i)
        {
            int len = juce::jmax (16, (int) std::lround (baseLens[i] * (sr / 44100.0) * lenMult));
            combLenL[(size_t) i] = juce::jmin (len, (int) combsL[(size_t) i].size() - 1);
            combLenR[(size_t) i] = juce::jmin ((int) (len * 1.007), (int) combsR[(size_t) i].size() - 1);
        }
        // Feedback for target decay: g = 10^(-3 * T / RT60).
        float avgLenSec = 0.0f;
        for (int i = 0; i < numCombs; ++i) avgLenSec += (float) combLenL[(size_t) i];
        avgLenSec /= (numCombs * (float) sr);
        feedback = std::pow (10.0f, -3.0f * avgLenSec / juce::jmax (0.05f, baseDecaySec));
        feedback = juce::jlimit (0.05f, 0.985f, feedback);
        dampCoef = juce::jlimit (0.02f, 0.95f,
                                 1.0f - std::exp (-2.0f * (float) juce::MathConstants<double>::pi * mi.dampHz / (float) sr));
        combScale = 0.55f;
        tailInputGain = 0.9f;
        wetTrim = mi.plate ? 0.85f : 1.0f;

        // Diffusion allpasses.
        static const int apBase[6] = { 556, 441, 341, 225, 180, 137 };
        apGain = mi.diffuse * 0.7f;
        for (int i = 0; i < 6; ++i)
        {
            apLens[i] = juce::jmax (8, (int) std::lround (apBase[i] * (sr / 44100.0) * sizeLenMult[settings.size]));
            apRings[(size_t) i].assign ((size_t) apLens[i], 0.0f);
            apPos[i] = 0;
        }

        // Early reflection taps scale with room size.
        static const float tapMs[numEarlyTaps] = { 7.0f, 13.0f, 21.0f, 34.0f, 52.0f, 79.0f };
        static const float tapG[numEarlyTaps]  = { 0.55f, 0.44f, 0.36f, 0.27f, 0.20f, 0.14f };
        float roomScale = (settings.mode == SmallRoom ? 0.55f : settings.mode == EchoRoom ? 0.8f
                           : settings.mode == Hall ? 1.25f : settings.mode == Church ? 1.6f
                           : settings.mode == ConcertHall ? 1.45f : 1.0f) * sizeLenMult[settings.size];
        for (int t = 0; t < numEarlyTaps; ++t)
        {
            earlyTapSamples[t] = juce::jmin (earlyLen - 1, (int) std::lround (tapMs[t] * roomScale * (float) sr / 1000.0f));
            earlyTapGains[t] = tapG[t];
        }

        // Pre-delay from mic distance: ~0.9 ms per foot, clamped.
        float ms = juce::jlimit (1.0f, 60.0f, settings.distanceFt * 0.92f);
        preDelaySamples = juce::jmin (preDelayLen - 1, (int) std::lround (ms * (float) sr / 1000.0f));

        // ---- Speaker tone (drives the room) ------------------------------
        // Implemented as gentle one-pole lowpass blends + level trims; the
        // bench measures the resulting spectral differences per selection.
        struct Tone { float lowCoef; float brightMix; float trim; };
        static const Tone speakers[numSpeakers] = {
            { 0.42f, 0.00f, 1.00f },  // Grand Cabinet: full range, lows through
            { 0.75f, 0.00f, 0.92f },  // Focus Box: mid-focused, less low
            { 0.55f, 0.00f, 0.95f },  // Heritage Hi-Fi: gently sweetened
        };
        static const Tone mics[numMics] = {
            { 0.60f, 0.00f, 1.00f },  // Warm Amber: soft top, full body
            { 0.95f, 0.00f, 1.02f },  // Clear Crystal: open, brightest
            { 0.38f, 0.00f, 0.97f },  // Dark Velvet: smooth, mellow
        };
        spkLowCoef = speakers[settings.speaker].lowCoef;
        micLowCoef = mics[settings.mic].lowCoef;
        spkTrim = speakers[settings.speaker].trim;
        micTrim = mics[settings.mic].trim;

        // Brightness (plate): one-pole blend coefficient from dB.
        float g = std::pow (10.0f, settings.brightnessDb / 40.0f);
        brightCoef = juce::jlimit (0.05f, 0.98f, 0.5f * g);
    }

    Settings settings;
    double sr = 48000.0;

    std::array<std::vector<float>, numCombs> combsL, combsR;
    std::array<int, numCombs> combPos {}, combLenL {}, combLenR {};
    std::array<float, numCombs> dampStateL {}, dampStateR {};
    std::array<std::vector<float>, 2> preDelay, earlyBuf;
    int preDelayLen = 0, earlyLen = 0, prePos = 0, earlyPos = 0, preDelaySamples = 0;
    std::array<int, numEarlyTaps> earlyTapSamples {};
    std::array<float, numEarlyTaps> earlyTapGains {};

    std::array<std::vector<float>, 6> apRings;
    std::array<int, 6> apLens {}, apPos {};
    std::array<float, 6> apState {};
    float apGain = 0.4f;

    float feedback = 0.8f, dampCoef = 0.3f, combScale = 0.22f;
    float tailInputGain = 0.55f, earlyGain = 0.4f, wetTrim = 1.0f;
    float baseDecaySec = 1.45f;
    bool plateDiffuse = false;

    float spkLowCoef = 0.4f, micLowCoef = 0.6f, brightCoef = 0.5f;
    float spkTrim = 1.0f, micTrim = 1.0f;

    // The "speaker/mic tone" stages are implemented as a blend of the raw
    // signal and its one-pole lowpass, giving each selection a measurably
    // different top-end weight without instability.
    struct ToneStage
    {
        BlendLow lp;
        float process (float x, float coef)
        {
            float low = lp.process (x, 0.35f);
            return low + (x - low) * coef;   // coef = top-end openness 0..1
        }
    };
    ToneStage spkToneL, spkToneR, micToneL, micToneR, brightToneL, brightToneR;
};
