#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace hv
{
using APF = juce::AudioParameterFloat;
using Attr = juce::AudioParameterFloatAttributes;

static juce::String pct (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
static juce::String hz (float v, int)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                        : juce::String (juce::roundToInt (v)) + " Hz";
}

juce::AudioProcessorValueTreeState::ParameterLayout HitchVerbProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout L;
    auto pid = [] (const char* id) { return ParameterID { id, 1 }; };

    L.add (std::make_unique<AudioParameterBool> (pid (ids::power), "Power", true));
    L.add (std::make_unique<AudioParameterChoice> (pid (ids::inputDry), "Input", StringArray { "Norm", "Dry" }, 0));
    L.add (std::make_unique<AudioParameterChoice> (pid (ids::function), "Function", StringArray { "Bypass", "Reverb" }, 1));

    L.add (std::make_unique<APF> (pid (ids::predelay), "Pre-Delay", NormalisableRange<float> (0.0f, 150.0f), 20.0f,
                                  Attr().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v)) + " ms"; })));

    L.add (std::make_unique<AudioParameterChoice> (pid (ids::size), "Size",
                                                   StringArray { "Tiny", "Room", "Chamber", "Hall", "Cathedral", "Ambient" }, 3));

    L.add (std::make_unique<APF> (pid (ids::early),     "Early",     NormalisableRange<float> (0.0f, 100.0f), 55.0f, Attr().withStringFromValueFunction (pct)));
    L.add (std::make_unique<APF> (pid (ids::late),      "Late",      NormalisableRange<float> (0.0f, 100.0f), 80.0f, Attr().withStringFromValueFunction (pct)));
    L.add (std::make_unique<APF> (pid (ids::diffusion), "Diffusion", NormalisableRange<float> (0.0f, 100.0f), 70.0f, Attr().withStringFromValueFunction (pct)));
    L.add (std::make_unique<APF> (pid (ids::damping),   "Damping",   NormalisableRange<float> (0.0f, 100.0f), 40.0f, Attr().withStringFromValueFunction (pct)));

    NormalisableRange<float> lowR (20.0f, 1000.0f,
        [] (float a, float b, float n) { return a * std::pow (b / a, n); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
    NormalisableRange<float> highR (1000.0f, 20000.0f,
        [] (float a, float b, float n) { return a * std::pow (b / a, n); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); });
    L.add (std::make_unique<APF> (pid (ids::lowcut),  "Low Cut",  lowR,  80.0f,   Attr().withStringFromValueFunction (hz)));
    L.add (std::make_unique<APF> (pid (ids::highcut), "High Cut", highR, 9000.0f, Attr().withStringFromValueFunction (hz)));

    L.add (std::make_unique<APF> (pid (ids::mix),      "Mix",       NormalisableRange<float> (0.0f, 100.0f), 30.0f, Attr().withStringFromValueFunction (pct)));
    L.add (std::make_unique<APF> (pid (ids::drive),    "H Drive",   NormalisableRange<float> (0.0f, 100.0f), 15.0f, Attr().withStringFromValueFunction (pct)));
    L.add (std::make_unique<APF> (pid (ids::doubling), "H Doubler", NormalisableRange<float> (0.0f, 100.0f), 0.0f,  Attr().withStringFromValueFunction (pct)));

    const float span = DecayScale::angleMax - DecayScale::angleMin;
    NormalisableRange<float> decayR (0.2f, 30.0f,
        [span] (float, float, float n) { return DecayScale::angleToSeconds (DecayScale::angleMin + n * span); },
        [span] (float, float, float v) { return (DecayScale::secondsToAngle (v) - DecayScale::angleMin) / span; });
    L.add (std::make_unique<APF> (pid (ids::decay), "Decay", decayR, 2.0f,
                                  Attr().withStringFromValueFunction ([] (float v, int)
                                  {
                                      return v >= 29.9f ? String ("MAX") : String (v, v < 10.0f ? 2 : 1) + " s";
                                  })));

    L.add (std::make_unique<APF> (pid (ids::output), "Output", NormalisableRange<float> (-12.0f, 12.0f), 0.0f,
                                  Attr().withStringFromValueFunction ([] (float v, int)
                                  {
                                      return (v > 0.05f ? "+" : "") + String (v, 1) + " dB";
                                  })));
    return L;
}

HitchVerbProcessor::HitchVerbProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "HitchVerb", createLayout())
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pPower = P (ids::power); pInputDry = P (ids::inputDry); pFunction = P (ids::function);
    pPredelay = P (ids::predelay); pSize = P (ids::size); pEarly = P (ids::early); pLate = P (ids::late);
    pDiffusion = P (ids::diffusion); pDamping = P (ids::damping); pLowcut = P (ids::lowcut);
    pHighcut = P (ids::highcut); pMix = P (ids::mix); pDrive = P (ids::drive); pDoubling = P (ids::doubling);
    pDecay = P (ids::decay); pOutput = P (ids::output);
}

bool HitchVerbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void HitchVerbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (16, samplesPerBlock);
    wet.setSize (2, maxBlock);
    dry.setSize (2, maxBlock);

    reverb.prepare (sr);
    hDrive.prepare (sr, maxBlock);
    hDoubler.prepare (sr);
    for (auto& f : lowCut) f.reset();
    for (auto& f : highCut) f.reset();
    lastLow = lastHigh = -1.0f;

    for (auto* s : { &sEarly, &sLate, &sMix, &sOut })
        s->reset (sr, 0.05);
    for (auto* s : { &sInGain, &sFunc, &sPower })
        s->reset (sr, 0.03);

    sEarly.setCurrentAndTargetValue (pEarly->load() * 0.01f);
    sLate.setCurrentAndTargetValue (pLate->load() * 0.01f);
    sMix.setCurrentAndTargetValue (pMix->load() * 0.01f);
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    sInGain.setCurrentAndTargetValue (pInputDry->load() > 0.5f ? 0.0f : 1.0f);
    sFunc.setCurrentAndTargetValue (pFunction->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setCurrentAndTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    hDrive.setAmount (pDrive->load() * 0.01f);
    hDoubler.setAmount (pDoubling->load() * 0.01f);
    updateDSPParameters();
    dspIdle = false;
}

void HitchVerbProcessor::updateDSPParameters()
{
    reverb.setParameters (pPredelay->load(), juce::roundToInt (pSize->load()), pDecay->load(),
                          pDiffusion->load() * 0.01f, pDamping->load() * 0.01f);
    hDrive.setAmount (pDrive->load() * 0.01f);
    hDoubler.setAmount (pDoubling->load() * 0.01f);

    const float lo = pLowcut->load(), hi = pHighcut->load();
    if (std::abs (lo - lastLow) > 0.01f) { for (auto& f : lowCut) f.setup (sr, lo); lastLow = lo; }
    if (std::abs (hi - lastHigh) > 0.01f) { for (auto& f : highCut) f.setup (sr, hi); lastHigh = hi; }

    sEarly.setTargetValue (pEarly->load() * 0.01f);
    sLate.setTargetValue (pLate->load() * 0.01f);
    sMix.setTargetValue (pMix->load() * 0.01f);
    sOut.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));
    sInGain.setTargetValue (pInputDry->load() > 0.5f ? 0.0f : 1.0f);
    sFunc.setTargetValue (pFunction->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
}

void HitchVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (n <= 0 || numIn <= 0) return;

    if (n > wet.getNumSamples())
    {
        wet.setSize (2, n, false, false, true);
        dry.setSize (2, n, false, false, true);
    }

    // stereo copy of the input
    dry.copyFrom (0, 0, buffer, 0, 0, n);
    dry.copyFrom (1, 0, buffer, numIn > 1 ? 1 : 0, 0, n);

    updateDSPParameters();

    // Power switched fully off: hard-wire bypass (and rest the meter)
    if (pPower->load() < 0.5f && ! sPower.isSmoothing())
    {
        if (! dspIdle)
        {
            reverb.reset(); hDrive.reset(); hDoubler.reset();
            for (auto& f : lowCut) f.reset();
            for (auto& f : highCut) f.reset();
            dspIdle = true;
        }
        sEarly.skip (n); sLate.skip (n); sMix.skip (n); sOut.skip (n); sInGain.skip (n); sFunc.skip (n); sPower.skip (n);
        if (numOut > 1 && numIn == 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
        meterLevel.store (0.0f);
        return;
    }
    dspIdle = false;

    // ---- wet input (INPUT toggle: DRY stops feeding the reverb, tails ring out)
    auto* wl = wet.getWritePointer (0);
    auto* wr = wet.getWritePointer (1);
    const auto* dl = dry.getReadPointer (0);
    const auto* dr = dry.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float g = sInGain.getNextValue();
        wl[i] = dl[i] * g;
        wr[i] = dr[i] * g;
    }

    // ---- H Drive (2x oversampled, wet path only)
    {
        juce::dsp::AudioBlock<float> block (wet.getArrayOfWritePointers(), 2, (size_t) n);
        hDrive.process (block);
    }

    // ---- reverb, H Doubler, filters, mix
    double sumSq = 0.0;
    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 ? buffer.getWritePointer (1) : nullptr;
    constexpr float halfPi = juce::MathConstants<float>::halfPi;

    for (int i = 0; i < n; ++i)
    {
        float eL, eR, lL, lR;
        reverb.process (wl[i], wr[i], eL, eR, lL, lR);
        const float ge = sEarly.getNextValue(), gl = sLate.getNextValue();
        float xl = ge * eL + gl * lL;
        float xr = ge * eR + gl * lR;

        hDoubler.process (xl, xr);

        float lp, hp;
        lowCut[0].tick (xl, lp, hp);  xl = hp;
        lowCut[1].tick (xr, lp, hp);  xr = hp;
        highCut[0].tick (xl, lp, hp); xl = lp;
        highCut[1].tick (xr, lp, hp); xr = lp;

        const float m = sMix.getNextValue();
        const float f = sFunc.getNextValue();
        const float dg = std::cos (m * halfPi), wg = std::sin (m * halfPi);
        const float dryGain = dg + (1.0f - dg) * (1.0f - f);
        const float wetGain = wg * f;
        const float og = sOut.getNextValue();
        const float pw = sPower.getNextValue();

        float ol = (dl[i] * dryGain + xl * wetGain) * og;
        float orr = (dr[i] * dryGain + xr * wetGain) * og;
        ol = dl[i] + pw * (ol - dl[i]);
        orr = dr[i] + pw * (orr - dr[i]);

        if (outR != nullptr) { outL[i] = ol; outR[i] = orr; }
        else                 { outL[i] = 0.5f * (ol + orr); }
        sumSq += (double) ol * ol + (double) orr * orr;
    }
    for (int ch = 2; ch < numOut; ++ch) buffer.clear (ch, 0, n);

    meterLevel.store ((float) std::sqrt (sumSq / (2.0 * n)));
}

void HitchVerbProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("uiWidth", uiWidth.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void HitchVerbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            if (vt.hasProperty ("uiWidth")) uiWidth.store ((int) vt.getProperty ("uiWidth"));
            apvts.replaceState (vt);
        }
}

juce::AudioProcessorEditor* HitchVerbProcessor::createEditor() { return new HitchVerbEditor (*this); }
} // namespace hv

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new hv::HitchVerbProcessor(); }
