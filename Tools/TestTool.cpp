// Offline test tool: renders impulse responses / stress tests and editor snapshots.
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace hv;

static void setParam (HitchVerbProcessor& p, const char* id, float value)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

static juce::AudioBuffer<float> render (HitchVerbProcessor& p, const juce::AudioBuffer<float>& in, int block = 512)
{
    juce::AudioBuffer<float> out (2, in.getNumSamples());
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf (2, block);
    for (int pos = 0; pos < in.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, in.getNumSamples() - pos);
        buf.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, in, c, pos, n);
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
    }
    return out;
}

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sr)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

// RT60 from Schroeder backward integration (T30 extrapolated)
static float rt60 (const juce::AudioBuffer<float>& b, double sr, int start)
{
    const int n = b.getNumSamples();
    std::vector<double> e ((size_t) n, 0.0);
    double acc = 0;
    for (int i = n - 1; i >= start; --i)
    {
        const double s = 0.5 * (b.getSample (0, i) * b.getSample (0, i) + b.getSample (1, i) * b.getSample (1, i));
        acc += s; e[(size_t) i] = acc;
    }
    const double e0 = e[(size_t) start];
    int i5 = -1, i35 = -1;
    for (int i = start; i < n; ++i)
    {
        const double db = 10 * std::log10 (e[(size_t) i] / e0 + 1e-30);
        if (i5 < 0 && db <= -5) i5 = i;
        if (i35 < 0 && db <= -35) { i35 = i; break; }
    }
    if (i5 < 0 || i35 < 0) return -1.0f;
    return (float) (2.0 * (i35 - i5) / sr);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    const double sr = 48000.0;

    // ---------- DSP tests
    {
        const char* sizes[] = { "Tiny", "Room", "Chamber", "Hall", "Cathedral", "Ambient" };
        for (float dec : { 0.6f, 2.0f, 5.0f })
            for (int sz : { 1, 3, 5 })
            {
                HitchVerbProcessor p;
                p.prepareToPlay (sr, 512);
                setParam (p, ids::mix, 100.0f); setParam (p, ids::predelay, 0.0f);
                setParam (p, ids::decay, dec); setParam (p, ids::size, (float) sz);
                setParam (p, ids::drive, 0.0f); setParam (p, ids::lowcut, 20.0f); setParam (p, ids::highcut, 20000.0f);
                setParam (p, ids::damping, 0.0f);
                p.prepareToPlay (sr, 512);
                juce::AudioBuffer<float> in (2, (int) (sr * (dec * 2.5 + 1.0)));
                in.clear(); in.setSample (0, 0, 1.0f); in.setSample (1, 0, 1.0f);
                auto out = render (p, in);
                std::printf ("IR  size=%-9s decay=%.1fs  measured RT60=%.2fs  peak=%.3f\n", sizes[sz], dec, rt60 (out, sr, (int) (0.05 * sr)),
                             out.getMagnitude (0, out.getNumSamples()));
                if (sz == 3 && dec == 2.0f) writeWav (outDir.getChildFile ("ir_hall_2s.wav"), out, sr);
            }

        // stress: MAX decay, heavy drive, doubler, full-scale noise for 20 s
        HitchVerbProcessor p;
        p.prepareToPlay (sr, 256);
        setParam (p, ids::decay, 30.0f); setParam (p, ids::drive, 100.0f); setParam (p, ids::doubling, 100.0f);
        setParam (p, ids::mix, 100.0f); setParam (p, ids::size, 5.0f); setParam (p, ids::diffusion, 100.0f);
        juce::AudioBuffer<float> in (2, (int) (sr * 20));
        juce::Random rnd (1);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) in.setSample (c, i, (rnd.nextFloat() * 2 - 1) * (i < sr * 10 ? 1.0f : 0.0f));
        auto out = render (p, in, 256);
        bool finite = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) finite &= std::isfinite (out.getSample (c, i));
        std::printf ("STRESS max-decay/drive/doubler: finite=%d peak=%.2f  tail-rms(last 1s)=%.3f\n", (int) finite,
                     out.getMagnitude (0, out.getNumSamples()), out.getRMSLevel (0, out.getNumSamples() - (int) sr, (int) sr));

        // a musical demo: decaying clicks/plucks through the default settings
        HitchVerbProcessor d; d.prepareToPlay (sr, 512);
        setParam (d, ids::mix, 45.0f); setParam (d, ids::decay, 2.6f); setParam (d, ids::doubling, 35.0f);
        juce::AudioBuffer<float> demo (2, (int) (sr * 7)); demo.clear();
        const float notes[] = { 220.0f, 277.18f, 329.63f, 440.0f, 329.63f, 277.18f };
        for (int k = 0; k < 6; ++k)
            for (int i = 0; i < (int) (sr * 0.5); ++i)
            {
                const float env = std::exp (-(float) i / (float) (sr * 0.09));
                const float ph = juce::MathConstants<float>::twoPi * notes[k] * (float) i / (float) sr;
                const float s = 0.35f * env * (std::sin (ph) + 0.4f * std::sin (2 * ph) + 0.2f * std::sin (3 * ph));
                const int pos = (int) (k * 0.55 * sr) + i;
                demo.addSample (0, pos, s); demo.addSample (1, pos, s);
            }
        writeWav (outDir.getChildFile ("demo_dry.wav"), demo, sr);
        writeWav (outDir.getChildFile ("demo_hitchverb.wav"), render (d, demo), sr);
    }

    // ---------- editor snapshots
    {
        HitchVerbProcessor p;
        p.prepareToPlay (sr, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        for (int w : { 1224, 3061 })
        {
            ed->setSize (w, juce::roundToInt (w * geo::panelH / geo::panelW));
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::File f = outDir.getChildFile ("snap_default_" + juce::String (w) + ".png");
            f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        }
        // a second state: things moved
        setParam (p, ids::size, 5.0f); setParam (p, ids::function, 0.0f); setParam (p, ids::decay, 8.0f);
        setParam (p, ids::drive, 80.0f); setParam (p, ids::doubling, 60.0f); setParam (p, ids::mix, 75.0f);
        setParam (p, ids::lowcut, 400.0f); setParam (p, ids::highcut, 3000.0f); setParam (p, ids::power, 0.0f);
        setParam (p, ids::inputDry, 1.0f); setParam (p, ids::output, -6.0f); setParam (p, ids::predelay, 120.0f);
        p.meterLevel.store (0.3f);
        ed->setSize (3061, 1312);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f = outDir.getChildFile ("snap_moved_3061.png");
        f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    std::printf ("done\n");
    return 0;
}
