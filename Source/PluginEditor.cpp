#include "PluginEditor.h"
#include <BinaryData.h>

namespace hv
{
//==============================================================================
static juce::Image halveImage (const juce::Image& src)
{
    const int w = juce::jmax (1, src.getWidth() / 2), h = juce::jmax (1, src.getHeight() / 2);
    juce::Image dst (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
    juce::Image::BitmapData s (src, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData d (dst, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
    {
        const juce::uint8* r0 = s.getLinePointer (2 * y);
        const juce::uint8* r1 = s.getLinePointer (juce::jmin (2 * y + 1, src.getHeight() - 1));
        juce::uint8* o = d.getLinePointer (y);
        for (int x = 0; x < w; ++x)
        {
            const int a = 8 * x, b = juce::jmin (8 * x + 4, (src.getWidth() - 1) * 4);
            for (int c = 0; c < 4; ++c)
                o[4 * x + c] = (juce::uint8) ((r0[a + c] + r0[b + c] + r1[a + c] + r1[b + c] + 2) >> 2);
        }
    }
    return dst;
}

void MipImage::set (const juce::Image& srcIn)
{
    levels.clear();
    auto src = srcIn.convertedToFormat (juce::Image::ARGB);
    levels.add (src);
    while (levels.size() < 5 && levels.getLast().getWidth() > 48 && levels.getLast().getHeight() > 48)
        levels.add (halveImage (levels.getLast()));
}

void MipImage::draw (juce::Graphics& g, const juce::AffineTransform& t, float opacity) const
{
    if (levels.isEmpty()) return;
    const float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
    const float s = phys * std::sqrt (std::abs (t.getDeterminant()));
    int L = 0;
    while (L + 1 < levels.size() && s * (float) (1 << (L + 1)) <= 1.001f)
        ++L;
    g.setOpacity (opacity);
    g.drawImageTransformed (levels.getReference (L), juce::AffineTransform::scale ((float) (1 << L)).followedBy (t), false);
    g.setOpacity (1.0f);
}

Artwork::Artwork()
{
    auto load = [] (const char* name)
    {
        int size = 0;
        const char* data = BinaryData::getNamedResource (name, size);
        jassert (data != nullptr);
        return juce::ImageFileFormat::loadFrom (data, (size_t) size);
    };
    panel.set (load ("panel_png"));
    for (auto* n : { "body_function_png", "body_size_png", "ind_damping_png", "ind_decay_png", "ind_diffusion_png",
                     "ind_doubling_png", "ind_early_png", "ind_highcut_png", "ind_late_png", "ind_lowcut_png",
                     "ind_mix_png", "ind_predelay_png", "ind_trim_png", "toggle_up_power_png", "toggle_up_input_png" })
        sprites[n].set (load (n));
}

//==============================================================================
HKnob::HKnob (const geo::KnobGeo& g, AngleFn fn, const Artwork& a, bool toggles)
    : geom (g), angleFn (std::move (fn)), art (a), clickToggles (toggles)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (240);
    setScrollWheelEnabled (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setName (geom.id);

    const float spriteHalf = geom.body ? 112.0f : geom.hitR + 10.0f;
    const float br = juce::jmax (geom.hitR, spriteHalf) + 2.0f;
    setBounds (juce::Rectangle<float> (geom.cx - br, geom.cy - br, 2 * br, 2 * br).getSmallestIntegerContainer());
}

bool HKnob::hitTest (int x, int y)
{
    const float dx = (float) (x + getX()) - geom.cx, dy = (float) (y + getY()) - geom.cy;
    return dx * dx + dy * dy <= geom.hitR * geom.hitR;
}

void HKnob::mouseUp (const juce::MouseEvent& e)
{
    juce::Slider::mouseUp (e);
    if (clickToggles && ! e.mouseWasDraggedSinceMouseDown())
        setValue (getValue() > 0.5 ? getMinimum() : getMaximum(), juce::sendNotificationSync);
}

void HKnob::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const float angle = angleFn (*this);
    const float delta = juce::degreesToRadians (angle - geom.ang0);
    const float lx = geom.cx - (float) getX(), ly = geom.cy - (float) getY();

    const auto t = juce::AffineTransform::translation (-geom.spriteCx, -geom.spriteCy).rotated (delta).translated (lx, ly);
    art.sprite (geom.sprite).draw (g, t);

    if (geom.body)
    {
        // the brushed-aluminium cap keeps its fixed lighting: redraw it from the panel on top
        const float r = geom.capR + 2.5f;
        juce::Path cap;
        cap.addEllipse (lx - r, ly - r, 2 * r, 2 * r);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (cap);
        art.panel.draw (g, juce::AffineTransform::translation ((float) -getX(), (float) -getY()));
    }
}

//==============================================================================
HToggle::HToggle (const geo::ToggleGeo& g, const Artwork& a) : juce::Button ("toggle"), geom (g), art (a)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setBounds (juce::Rectangle<float> (geom.spriteX, geom.spriteY, 124.0f, 124.0f).getSmallestIntegerContainer());
}

void HToggle::paintButton (juce::Graphics& g, bool, bool)
{
    // The panel artwork shows the lever DOWN (= ON / DRY); the "up" state is a pre-rendered sprite.
    if (getToggleState()) return;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    art.sprite (geom.sprite).draw (g, juce::AffineTransform::translation (geom.spriteX - (float) getX(), geom.spriteY - (float) getY()));
}

//==============================================================================
HMeter::HMeter()
{
    setInterceptsMouseClicks (false, false);
    setBounds (juce::Rectangle<float> (geo::meterX0, geo::meterY0, geo::meterX1 - geo::meterX0, geo::meterY1 - geo::meterY0).toNearestInt());
}

void HMeter::setNeedle (float p)
{
    if (std::abs (p - pos) > 0.0005f) { pos = p; repaint(); }
}

void HMeter::paint (juce::Graphics& g)
{
    using namespace geo;
    const float ang = juce::degreesToRadians (meterAngleMin + juce::jlimit (-0.02f, 1.04f, pos) * (meterAngleMax - meterAngleMin));
    const juce::Point<float> pivot (meterPivotX - (float) getX(), meterPivotY - (float) getY());
    const juce::Point<float> dir (std::sin (ang), -std::cos (ang));
    const auto tip  = pivot + dir * meterLen;
    const auto from = pivot + dir * 40.0f;
    const float winY = meterWindowTop - (float) getY();
    const juce::Colour red (0xffc8262a);

    {   // on the white scale
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<int> (0, 0, getWidth(), (int) winY));
        const juce::Point<float> off (3.5f, 4.5f);
        g.setColour (juce::Colours::black.withAlpha (0.09f));
        g.drawLine ({ from + off, tip + off }, 3.6f);
        g.setColour (red);
        g.drawLine ({ from, tip }, 2.4f);
        g.setColour (juce::Colour (0xff5d1012));
        g.drawLine ({ pivot + dir * (meterLen - 14.0f), tip }, 2.8f);
    }
    {   // seen through the prismatic window
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (juce::Rectangle<int> (0, (int) winY, getWidth(), getHeight() - (int) winY));
        g.setColour (red.withAlpha (0.30f));
        g.drawLine ({ pivot, tip }, 3.0f);
    }
}

//==============================================================================
HLamp::HLamp()
{
    setInterceptsMouseClicks (false, false);
    setBounds ((int) (geo::lampX - 64), (int) (geo::lampY - 64), 128, 128);
}

void HLamp::paint (juce::Graphics& g)
{
    if (! on) return;
    const juce::Point<float> c (geo::lampX - (float) getX(), geo::lampY - (float) getY());
    const float r = geo::lampR;

    // soft halo on the panel
    juce::ColourGradient halo (juce::Colour (0x40ff8a2a), c, juce::Colour (0x00ff8a2a), c.translated (60.0f, 0), true);
    g.setGradientFill (halo);
    g.fillEllipse (c.x - 60, c.y - 60, 120, 120);

    // glowing lens
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path lens; lens.addEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.reduceClipRegion (lens);
    juce::ColourGradient glow (juce::Colour (0xe8ffd27a), c.translated (-2, -2), juce::Colour (0xb0d2410f), c.translated (r, 0), true);
    glow.addColour (0.45, juce::Colour (0xd8ff9a35));
    g.setGradientFill (glow);
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::white.withAlpha (0.65f));
    g.fillEllipse (c.x - 10.5f, c.y - 12.5f, 8.0f, 6.0f);
}

//==============================================================================
HitchVerbEditor::VintageLookAndFeel::VintageLookAndFeel()
{
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xf0262624));
    setColour (juce::BubbleComponent::outlineColourId, juce::Colour (0xffa9a796));
    setColour (juce::TooltipWindow::textColourId, juce::Colour (0xfff2ecd6));
}

juce::Font HitchVerbEditor::VintageLookAndFeel::getSliderPopupFont (juce::Slider&)
{
    return juce::Font (juce::FontOptions (14.5f, juce::Font::bold));
}

void HitchVerbEditor::VintageLookAndFeel::drawBubble (juce::Graphics& g, juce::BubbleComponent& b,
                                                      const juce::Point<float>&, const juce::Rectangle<float>& body)
{
    g.setColour (b.findColour (juce::BubbleComponent::backgroundColourId));
    g.fillRoundedRectangle (body, 3.0f);
    g.setColour (b.findColour (juce::BubbleComponent::outlineColourId));
    g.drawRoundedRectangle (body.reduced (0.5f), 3.0f, 1.0f);
}

//==============================================================================
HitchVerbEditor::HitchVerbEditor (HitchVerbProcessor& p)
    : AudioProcessorEditor (p), proc (p), panel (*art),
      powerSwitch (geo::powerToggle, *art), inputSwitch (geo::inputToggle, *art)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    auto linear = [] (HKnob& k) { return -150.0f + 300.0f * (float) k.valueToProportionOfLength (k.getValue()); };

    auto add = [this] (const geo::KnobGeo& g, const char* pid, HKnob::AngleFn fn, bool toggles = false)
    {
        auto* k = knobs.add (new HKnob (g, std::move (fn), *art, toggles));
        panel.addAndMakeVisible (k);
        sliderAtts.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, pid, *k));
        auto* prm = proc.apvts.getParameter (pid);
        if (! toggles)
            k->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        k->setPopupDisplayEnabled (true, true, this, 700);
    };

    add (geo::early,     ids::early,     linear);
    add (geo::late,      ids::late,      linear);
    add (geo::diffusion, ids::diffusion, linear);
    add (geo::damping,   ids::damping,   linear);
    add (geo::drive,     ids::drive,     linear);
    add (geo::doubling,  ids::doubling,  linear);
    add (geo::predelay,  ids::predelay,  linear);
    add (geo::lowcut,    ids::lowcut,    linear);
    add (geo::highcut,   ids::highcut,   linear);
    add (geo::mix,       ids::mix,       linear);
    add (geo::trim,      ids::output,    linear);
    add (geo::decay, ids::decay, [] (HKnob& k)
    {
        return DecayScale::angleMin + (DecayScale::angleMax - DecayScale::angleMin) * (float) k.valueToProportionOfLength (k.getValue());
    });
    add (geo::function, ids::function, [] (HKnob& k) { return k.getValue() > 0.5 ? 37.5f : -37.5f; }, true);
    add (geo::size, ids::size, [] (HKnob& k)
    {
        static constexpr float a[6] = { -88.5f, -52.5f, -17.5f, 17.2f, 52.2f, 89.2f };
        return a[juce::jlimit (0, 5, juce::roundToInt (k.getValue()))];
    });

    panel.addAndMakeVisible (powerSwitch);
    panel.addAndMakeVisible (inputSwitch);
    powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ids::power, powerSwitch);
    inputAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, ids::inputDry, inputSwitch);
    panel.addAndMakeVisible (meter);
    panel.addAndMakeVisible (lamp);

    setResizable (true, true);
    setResizeLimits (765, juce::roundToInt (765 * geo::panelH / geo::panelW), (int) geo::panelW, (int) geo::panelH);
    getConstrainer()->setFixedAspectRatio (geo::panelW / geo::panelH);
    const int w = juce::jlimit (765, (int) geo::panelW, proc.uiWidth.load());
    setSize (w, juce::roundToInt ((float) w * geo::panelH / geo::panelW));

    lamp.setOn (proc.apvts.getRawParameterValue (ids::power)->load() > 0.5f);
    startTimerHz (30);
}

HitchVerbEditor::~HitchVerbEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void HitchVerbEditor::resized()
{
    const float s = (float) getWidth() / geo::panelW;
    panel.setBounds (0, 0, (int) geo::panelW, (int) geo::panelH);
    panel.setTransform (juce::AffineTransform::scale (s));
    proc.uiWidth.store (getWidth());
}

void HitchVerbEditor::timerCallback()
{
    const bool on = proc.apvts.getRawParameterValue (ids::power)->load() > 0.5f;
    lamp.setOn (on);

    const float rms = on ? proc.meterLevel.load() : 0.0f;
    const float db = juce::Decibels::gainToDecibels (rms, -100.0f);
    const float target = juce::jlimit (0.0f, 1.03f, (db + 42.0f) / 42.0f);

    // moving-coil needle: damped spring (slight overshoot, ~300 ms)
    constexpr int sub = 4;
    const float dt = 1.0f / (30.0f * sub);
    for (int i = 0; i < sub; ++i)
    {
        const float acc = 130.0f * (target - needle) - 17.0f * needleVel;
        needleVel += acc * dt;
        needle += needleVel * dt;
    }
    needle = juce::jlimit (-0.01f, 1.04f, needle);
    meter.setNeedle (needle);
}
} // namespace hv
