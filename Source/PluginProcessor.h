#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/HitchDSP.h"

namespace hv
{
namespace ids
{
    inline constexpr const char* power     = "power";
    inline constexpr const char* inputDry  = "inputDry";
    inline constexpr const char* function  = "function";
    inline constexpr const char* predelay  = "predelay";
    inline constexpr const char* size      = "size";
    inline constexpr const char* early     = "early";
    inline constexpr const char* late      = "late";
    inline constexpr const char* diffusion = "diffusion";
    inline constexpr const char* damping   = "damping";
    inline constexpr const char* lowcut    = "lowcut";
    inline constexpr const char* highcut   = "highcut";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* drive     = "drive";
    inline constexpr const char* doubling  = "doubling";
    inline constexpr const char* decay     = "decay";
    inline constexpr const char* output    = "output";
}

// Decay dial: angle (deg, clockwise from 12 o'clock) <-> seconds, following the printed scale.
struct DecayScale
{
    static constexpr int n = 15;
    static constexpr float angles[n]  = { -130.0f, -84.5f, -55.5f, -28.8f, 0.0f, 26.7f, 55.5f, 82.0f, 96.0f, 109.4f, 122.9f, 135.7f, 150.0f, 168.0f, 189.0f };
    static constexpr float seconds[n] = { 0.2f, 0.6f, 0.8f, 1.0f, 1.4f, 2.0f, 3.0f, 5.0f, 6.0f, 7.0f, 8.0f, 10.0f, 12.0f, 16.0f, 30.0f };
    static constexpr float angleMin = -130.0f, angleMax = 189.0f;

    static float angleToSeconds (float a)
    {
        a = juce::jlimit (angleMin, angleMax, a);
        for (int i = 0; i < n - 1; ++i)
            if (a <= angles[i + 1])
            {
                const float t = (a - angles[i]) / (angles[i + 1] - angles[i]);
                return std::exp (std::log (seconds[i]) + t * (std::log (seconds[i + 1]) - std::log (seconds[i])));
            }
        return seconds[n - 1];
    }
    static float secondsToAngle (float s)
    {
        s = juce::jlimit (seconds[0], seconds[n - 1], s);
        for (int i = 0; i < n - 1; ++i)
            if (s <= seconds[i + 1])
            {
                const float t = (std::log (s) - std::log (seconds[i])) / (std::log (seconds[i + 1]) - std::log (seconds[i]));
                return angles[i] + t * (angles[i + 1] - angles[i]);
            }
        return angleMax;
    }
};

class HitchVerbProcessor : public juce::AudioProcessor
{
public:
    HitchVerbProcessor();
    ~HitchVerbProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HitchVerb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meterLevel { 0.0f };   // output RMS (linear)
    std::atomic<int> uiWidth { 1224 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void updateDSPParameters();

    VintageReverb reverb;
    HDrive hDrive;
    HDoubler hDoubler;
    SVF lowCut[2], highCut[2];
    juce::AudioBuffer<float> wet, dry;
    double sr = 44100.0;
    float lastLow = -1.0f, lastHigh = -1.0f;

    juce::SmoothedValue<float> sEarly, sLate, sMix, sOut, sInGain, sFunc, sPower;
    bool dspIdle = false;

    std::atomic<float>* pPower {}; std::atomic<float>* pInputDry {}; std::atomic<float>* pFunction {};
    std::atomic<float>* pPredelay {}; std::atomic<float>* pSize {}; std::atomic<float>* pEarly {};
    std::atomic<float>* pLate {}; std::atomic<float>* pDiffusion {}; std::atomic<float>* pDamping {};
    std::atomic<float>* pLowcut {}; std::atomic<float>* pHighcut {}; std::atomic<float>* pMix {};
    std::atomic<float>* pDrive {}; std::atomic<float>* pDoubling {}; std::atomic<float>* pDecay {};
    std::atomic<float>* pOutput {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitchVerbProcessor)
};
} // namespace hv
