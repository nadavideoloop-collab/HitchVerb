#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/Geometry.h"

namespace hv
{
//==============================================================================
// Image with pre-computed box-filtered mip levels, drawn at the best level for the current scale.
class MipImage
{
public:
    void set (const juce::Image& src);
    void draw (juce::Graphics& g, const juce::AffineTransform& imageToLocal, float opacity = 1.0f) const;
    bool isValid() const { return ! levels.isEmpty(); }
private:
    juce::Array<juce::Image> levels;
};

// Shared (per process) decoded artwork.
struct Artwork
{
    Artwork();
    MipImage panel;
    std::map<juce::String, MipImage> sprites;
    const MipImage& sprite (const juce::String& name) const { return sprites.at (name); }
};

//==============================================================================
class HKnob : public juce::Slider
{
public:
    using AngleFn = std::function<float (HKnob&)>;   // degrees, clockwise from 12 o'clock
    HKnob (const geo::KnobGeo& g, AngleFn fn, const Artwork& art, bool clickToggles = false);

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseUp (const juce::MouseEvent&) override;

    const geo::KnobGeo geom;
private:
    AngleFn angleFn;
    const Artwork& art;
    bool clickToggles;
};

class HToggle : public juce::Button
{
public:
    HToggle (const geo::ToggleGeo& g, const Artwork& art);
    void paintButton (juce::Graphics&, bool, bool) override;
private:
    geo::ToggleGeo geom;
    const Artwork& art;
};

class HMeter : public juce::Component
{
public:
    HMeter();
    void setNeedle (float pos01);
    void paint (juce::Graphics&) override;
private:
    float pos = 0.0f;
};

class HLamp : public juce::Component
{
public:
    HLamp();
    void setOn (bool b) { if (b != on) { on = b; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    bool on = true;
};

class Panel : public juce::Component
{
public:
    explicit Panel (const Artwork& a) : art (a) { setOpaque (true); }
    void paint (juce::Graphics& g) override { art.panel.draw (g, {}); }
private:
    const Artwork& art;
};

//==============================================================================
class HitchVerbEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HitchVerbEditor (HitchVerbProcessor&);
    ~HitchVerbEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    void timerCallback() override;

    class VintageLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        VintageLookAndFeel();
        juce::Font getSliderPopupFont (juce::Slider&) override;
        void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>& tip, const juce::Rectangle<float>& body) override;
    };

    HitchVerbProcessor& proc;
    juce::SharedResourcePointer<Artwork> art;
    VintageLookAndFeel lnf;
    Panel panel;
    juce::OwnedArray<HKnob> knobs;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtts;
    HToggle powerSwitch, inputSwitch;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt, inputAtt;
    HMeter meter;
    HLamp lamp;
    float needle = 0.0f, needleVel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HitchVerbEditor)
};
} // namespace hv
