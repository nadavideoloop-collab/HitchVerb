#pragma once
// HitchVerb DSP building blocks: vintage FDN reverb, H Drive, H Doubler.
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

namespace hv
{
constexpr float kTwoPi = 6.283185307179586f;

inline float softClip (float x) noexcept
{
    // smooth rational tanh approximation, clamped
    x = juce::jlimit (-3.0f, 3.0f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

//==============================================================================
// Circular delay line with 4-point Hermite interpolation.
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int n = 1;
        while (n < maxDelaySamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }

    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }

    // d = delay in samples (>= 2). d == 1 would be the sample just pushed.
    inline float read (float d) const noexcept
    {
        const float rp = (float) w - d;
        const float fl = std::floor (rp);
        const int i = (int) fl;
        const float f = rp - fl;
        const float xm1 = buf[(size_t) ((i - 1) & mask)];
        const float x0  = buf[(size_t) (i & mask)];
        const float x1  = buf[(size_t) ((i + 1) & mask)];
        const float x2  = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    inline float readInt (int d) const noexcept { return buf[(size_t) ((w - d) & mask)]; }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

//==============================================================================
// Schroeder allpass with smoothly variable delay.
class Allpass
{
public:
    void prepare (int maxSamples) { dl.prepare (maxSamples); }
    void clear() { dl.clear(); }
    void setDelay (float samples) { target = juce::jmax (2.0f, samples); if (cur <= 0) cur = target; }
    inline float process (float x, float g, float smooth) noexcept
    {
        cur += (target - cur) * smooth;
        const float d = dl.read (cur);
        const float v = x + g * d;
        dl.push (v);
        return d - g * v;
    }
private:
    DelayLine dl;
    float target = 2.0f, cur = -1.0f;
};

//==============================================================================
// Simple TPT state-variable filter (12 dB/oct), per channel.
class SVF
{
public:
    void setup (double sr, float fc, float q = 0.7071f)
    {
        fc = juce::jlimit (10.0f, (float) (sr * 0.45), fc);
        g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0f; }
    inline void tick (float v0, float& lp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        hp = v0 - k * v1 - v2;
    }
private:
    float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
};

//==============================================================================
// H Drive: oversampled tube-style asymmetric saturation (pre-reverb).
class HDrive
{
public:
    void prepare (double sr, int maxBlock)
    {
        os.initProcessing ((size_t) maxBlock);
        os.reset();
        sampleRate = sr * 2.0;
        amount.reset (sr, 0.05);
        lpState[0] = lpState[1] = 0.0f;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
    }
    void reset() { os.reset(); lpState[0] = lpState[1] = 0; dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0; }
    void setAmount (float a) { amount.setTargetValue (juce::jlimit (0.0f, 1.0f, a)); }

    void process (juce::dsp::AudioBlock<float>& block)
    {
        if (amount.getCurrentValue() < 1.0e-4f && amount.getTargetValue() < 1.0e-4f)
        {
            amount.skip ((int) block.getNumSamples());
            return;
        }
        auto up = os.processSamplesUp (block);
        const int n = (int) up.getNumSamples();
        const int nch = (int) up.getNumChannels();
        const float dcR = 1.0f - (kTwoPi * 12.0f / (float) sampleRate);

        for (int i = 0; i < n; ++i)
        {
            if ((i & 1) == 0) amount.getNextValue();
            const float a = amount.getCurrentValue();
            const float pre   = std::pow (10.0f, (a * 30.0f) / 20.0f);        // 0 .. +30 dB
            const float bias  = 0.22f * a;                                    // tube asymmetry
            const float tb    = softClip (bias);
            const float makeup = 1.0f / (0.65f + 0.35f * std::sqrt (pre));
            const float wet   = juce::jmin (1.0f, a * 3.0f);
            const float fc    = 17000.0f - 8000.0f * a;                       // darker as it drives
            const float lpA   = 1.0f - std::exp (-kTwoPi * fc / (float) sampleRate);

            for (int ch = 0; ch < nch; ++ch)
            {
                float* d = up.getChannelPointer ((size_t) ch);
                const float x = d[i];
                float y = softClip (x * pre + bias) - tb;
                // remove DC introduced by the bias
                const float yd = y - dcX[ch] + dcR * dcY[ch];
                dcX[ch] = y; dcY[ch] = yd;
                lpState[ch] += lpA * (yd * makeup - lpState[ch]);
                d[i] = x + wet * (lpState[ch] - x);
            }
        }
        os.processSamplesDown (block);
    }

private:
    juce::dsp::Oversampling<float> os { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
    juce::SmoothedValue<float> amount;
    double sampleRate = 88200.0;
    float lpState[2] {}, dcX[2] {}, dcY[2] {};
};

//==============================================================================
// H Doubler: stereo ADT-style doubling with drifting, detuned voices.
class HDoubler
{
public:
    void prepare (double sr)
    {
        fs = (float) sr;
        for (auto& d : dl) d.prepare ((int) (0.05 * sr));
        for (auto& p : phase) p = 0.0f;
        phase[1] = 0.25f; phase[2] = 0.5f; phase[3] = 0.75f;
        amount.reset (sr, 0.05);
        for (auto& s : lp) s = 0;
    }
    void reset() { for (auto& d : dl) d.clear(); for (auto& s : lp) s = 0; }
    void setAmount (float a) { amount.setTargetValue (juce::jlimit (0.0f, 1.0f, a)); }

    inline void process (float& l, float& r) noexcept
    {
        const float a = amount.getNextValue();
        dl[0].push (l);
        dl[1].push (r);
        if (a < 1.0e-4f) return;

        static constexpr float rates[4] = { 0.47f, 0.71f, 0.59f, 0.83f };
        static constexpr float baseMs[4] = { 11.3f, 23.1f, 14.2f, 19.4f };
        const float depthMs = 0.25f + 0.55f * a;
        float v[4];
        for (int k = 0; k < 4; ++k)
        {
            phase[k] += rates[k] / fs;
            if (phase[k] >= 1.0f) phase[k] -= 1.0f;
            // two summed sines -> slow irregular tape-like drift
            const float m = 0.7f * std::sin (kTwoPi * phase[k]) + 0.3f * std::sin (kTwoPi * phase[k] * 2.37f + 1.3f);
            const float d = (baseMs[k] + depthMs * m) * 0.001f * fs;
            const float raw = dl[k < 2 ? 0 : 1].read (d);
            lp[k] += 0.35f * (raw - lp[k]);            // slightly dulled copies
            v[k] = lp[k];
        }
        // voices 0/1 come from L, 2/3 from R; cross-pan for width
        const float dry = 1.0f - 0.3f * a;
        const float nl = l * dry + a * (0.62f * v[0] + 0.38f * v[3]);
        const float nr = r * dry + a * (0.62f * v[2] + 0.38f * v[1]);
        l = nl; r = nr;
    }

private:
    DelayLine dl[2];
    float phase[4] {}, lp[4] {};
    float fs = 44100.0f;
    juce::SmoothedValue<float> amount;
};

//==============================================================================
// Vintage reverb core: pre-delay -> early reflections + diffusion -> 8-line FDN.
class VintageReverb
{
public:
    static constexpr int N = 8;
    static constexpr float maxSizeScale = 2.4f;

    void prepare (double sr)
    {
        fs = (float) sr;
        pre[0].prepare ((int) (0.16 * sr) + 16);
        pre[1].prepare ((int) (0.16 * sr) + 16);
        for (auto& e : er) e.prepare ((int) (0.07 * maxSizeScale * sr) + 16);
        for (auto& c : diff) for (auto& a : c) a.prepare ((int) (0.015 * std::sqrt (maxSizeScale) * sr) + 16);
        for (auto& a : erAp) a.prepare ((int) (0.012 * maxSizeScale * sr) + 16);
        for (int i = 0; i < N; ++i)
        {
            lines[i].prepare ((int) ((baseMs[i] * maxSizeScale + 4.0f) * 0.001f * sr) + 16);
            lfoPhase[i] = (float) i / (float) N;
        }
        smooth = 1.0f - std::exp (-1.0f / (0.12f * fs));
        preSmooth = 1.0f - std::exp (-1.0f / (0.06f * fs));
        reset();
        updateTargets (true);
    }

    void reset()
    {
        for (auto& p : pre) p.clear();
        for (auto& e : er) e.clear();
        for (auto& c : diff) for (auto& a : c) a.clear();
        for (auto& a : erAp) a.clear();
        for (int i = 0; i < N; ++i) { lines[i].clear(); lp[i] = 0.0f; }
    }

    void setParameters (float preDelayMs, int sizeIndex, float rt60, float diffusion, float damping)
    {
        preTarget = juce::jlimit (2.0f, 0.155f * fs, preDelayMs * 0.001f * fs + 2.0f);
        size = sizeIndex;
        decay = rt60;
        diffAmt = diffusion;
        damp = damping;
        updateTargets (false);
    }

    inline void process (float inL, float inR, float& erL, float& erR, float& lateL, float& lateR) noexcept
    {
        // ---- pre-delay (smoothly variable)
        preCur += (preTarget - preCur) * preSmooth;
        pre[0].push (inL); pre[1].push (inR);
        const float pl = pre[0].read (preCur);
        const float pr = pre[1].read (preCur);

        // ---- early reflections (tap delay, scaled by room size)
        er[0].push (pl); er[1].push (pr);
        float el = 0.0f, eR = 0.0f;
        for (int t = 0; t < numTaps; ++t)
        {
            erCur[t] += (erTarget[t] - erCur[t]) * smooth;
            erCurR[t] += (erTargetR[t] - erCurR[t]) * smooth;
            el += tapGain[t] * (0.8f * er[0].read (erCur[t]) + 0.2f * er[1].read (erCur[t]));
            eR += tapGain[t] * (0.8f * er[1].read (erCurR[t]) + 0.2f * er[0].read (erCurR[t]));
        }
        const float gEr = 0.15f + 0.55f * diffAmt;
        erL = erAp[0].process (el, gEr, smooth) * 0.42f;
        erR = erAp[1].process (eR, gEr, smooth) * 0.42f;

        // ---- input diffusion
        const float gd = 0.08f + 0.62f * diffAmt;
        float dl = pl, dr = pr;
        for (int k = 0; k < 4; ++k)
        {
            dl = diff[0][(size_t) k].process (dl, gd, smooth);
            dr = diff[1][(size_t) k].process (dr, gd, smooth);
        }
        // a little early energy also feeds the tank for a smoother build-up
        dl += 0.25f * erL;
        dr += 0.25f * erR;

        // ---- FDN
        float y[N];
        for (int i = 0; i < N; ++i)
        {
            lenCur[i] += (lenTarget[i] - lenCur[i]) * smooth;
            lfoPhase[i] += lfoRate[i] / fs;
            if (lfoPhase[i] >= 1.0f) lfoPhase[i] -= 1.0f;
            const float mod = modDepth * std::sin (kTwoPi * lfoPhase[i]);
            const float raw = lines[i].read (lenCur[i] + mod);
            lp[i] += dampA * (raw - lp[i]);                  // high-frequency damping
            y[i] = gain[i] * lp[i];
        }
        float sum = 0.0f;
        for (int i = 0; i < N; ++i) sum += y[i];
        sum *= (2.0f / (float) N);                           // Householder reflection

        static constexpr float inSignL[N] = { 1, 0, -1, 0, 1, 0, -1, 0 };
        static constexpr float inSignR[N] = { 0, 1, 0, -1, 0, 1, 0, -1 };
        for (int i = 0; i < N; ++i)
        {
            float v = y[i] - sum + 0.5f * (inSignL[i] * dl + inSignR[i] * dr);
            v = 1.6f * softClip (v * 0.625f);               // vintage tank saturation (keeps it tame)
            lines[i].push (v);
        }

        static constexpr float outL[N] = { 1, -1, 1, 1, -1, 1, -1, -1 };
        static constexpr float outR[N] = { 1, 1, -1, 1, 1, -1, -1, 1 };
        float ol = 0.0f, orr = 0.0f;
        for (int i = 0; i < N; ++i) { ol += outL[i] * y[i]; orr += outR[i] * y[i]; }
        lateL = ol * 0.36f;
        lateR = orr * 0.36f;
    }

    static float sizeScaleFor (int idx)
    {
        static constexpr float s[6] = { 0.32f, 0.55f, 0.8f, 1.15f, 1.7f, 2.4f };
        return s[juce::jlimit (0, 5, idx)];
    }

private:
    void updateTargets (bool snap)
    {
        const float sc = sizeScaleFor (size);
        for (int i = 0; i < N; ++i)
        {
            lenTarget[i] = baseMs[i] * sc * 0.001f * fs;
            if (snap) lenCur[i] = lenTarget[i];
            // per-line gain for the requested RT60 (uses the target length)
            gain[i] = std::pow (10.0f, -3.0f * (lenTarget[i] / fs) / juce::jmax (0.05f, decay));
            lfoRate[i] = 0.21f + 0.13f * (float) i * (size >= 5 ? 0.6f : 1.0f);
        }
        modDepth = (0.12f + 0.18f * sc) * 0.001f * fs * (size >= 5 ? 1.8f : 1.0f);

        for (int t = 0; t < numTaps; ++t)
        {
            erTarget[t]  = juce::jmax (2.0f, erMsL[t] * sc * 0.001f * fs);
            erTargetR[t] = juce::jmax (2.0f, erMsR[t] * sc * 0.001f * fs);
            if (snap) { erCur[t] = erTarget[t]; erCurR[t] = erTargetR[t]; }
        }
        static constexpr float dMsL[4] = { 4.77f, 3.59f, 12.73f, 9.31f };
        static constexpr float dMsR[4] = { 4.97f, 3.73f, 12.17f, 9.83f };
        const float ds = std::sqrt (sc);
        for (int k = 0; k < 4; ++k)
        {
            diff[0][(size_t) k].setDelay (dMsL[k] * ds * 0.001f * fs);
            diff[1][(size_t) k].setDelay (dMsR[k] * ds * 0.001f * fs);
        }
        erAp[0].setDelay (7.3f * sc * 0.001f * fs);
        erAp[1].setDelay (8.1f * sc * 0.001f * fs);

        // damping 0 -> ~18 kHz, 1 -> ~1.2 kHz in the loop
        const float fc = 1200.0f * std::pow (15.0f, 1.0f - damp);
        dampA = 1.0f - std::exp (-kTwoPi * juce::jmin (fc, 0.45f * fs) / fs);
        if (snap) preCur = preTarget;
    }

    static constexpr float baseMs[N] = { 31.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.9f, 67.3f };
    static constexpr int numTaps = 12;
    static constexpr float erMsL[numTaps] = { 4.3f, 7.9f, 11.4f, 15.2f, 19.8f, 23.1f, 28.6f, 33.9f, 39.2f, 46.7f, 53.1f, 61.3f };
    static constexpr float erMsR[numTaps] = { 5.1f, 8.7f, 10.6f, 16.3f, 18.9f, 24.7f, 27.4f, 35.2f, 41.8f, 44.9f, 55.6f, 59.7f };
    static constexpr float tapGain[numTaps] = { 0.86f, -0.74f, 0.67f, -0.61f, 0.55f, -0.49f, 0.44f, -0.39f, 0.34f, -0.29f, 0.25f, -0.21f };

    float fs = 44100.0f, smooth = 0.001f, preSmooth = 0.001f;
    DelayLine pre[2], er[2];
    std::array<std::array<Allpass, 4>, 2> diff;
    Allpass erAp[2];
    DelayLine lines[N];
    float lenCur[N] {}, lenTarget[N] {}, gain[N] {}, lp[N] {}, lfoPhase[N] {}, lfoRate[N] {};
    float erCur[numTaps] {}, erTarget[numTaps] {}, erCurR[numTaps] {}, erTargetR[numTaps] {};
    float modDepth = 10.0f, dampA = 0.5f;
    float preTarget = 2.0f, preCur = 2.0f;
    int size = 3;
    float decay = 2.0f, diffAmt = 0.7f, damp = 0.4f;
};
} // namespace hv
