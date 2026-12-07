#include "PluginEditor.h"

namespace Pal
{
    const juce::Colour bgTop    { 0xffffe3c4 };
    const juce::Colour bgBot    { 0xffffb878 };
    const juce::Colour orange   { 0xffff9a3c };
    const juce::Colour deep     { 0xffe2701c };
    const juce::Colour cream    { 0xfffff6ec };
    const juce::Colour ink      { 0xff5a2a08 };
}

void LiquidLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const bool big = s.getName() == "main";
    const float angle = start + pos * (end - start);

    // tick scale (radio dial)
    const int ticks = big ? 41 : 11;
    for (int i = 0; i < ticks; ++i)
    {
        float a = start + (end - start) * (float) i / (float) (ticks - 1);
        bool major = big ? (i % 5 == 0) : (i % 5 == 0);
        float r1 = r * (major ? 0.86f : 0.90f), r2 = r * 0.97f;
        g.setColour ((float) i / (ticks - 1) <= pos + 1e-4f ? Pal::deep : Pal::ink.withAlpha (0.25f));
        g.drawLine (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a), major ? 2.2f : 1.2f);
    }

    // liquid value arc
    juce::Path arc; const float ar = r * 0.80f;
    arc.addCentredArc (c.x, c.y, ar, ar, 0.0f, start, angle, true);
    g.setColour (Pal::orange.withAlpha (0.35f));
    g.strokePath (arc, juce::PathStrokeType (big ? 10.0f : 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (Pal::deep);
    g.strokePath (arc, juce::PathStrokeType (big ? 4.0f : 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // knurled rim
    const float kr = r * 0.70f;
    g.setColour (Pal::ink.withAlpha (0.18f));
    g.fillEllipse (c.x - kr + 2, c.y - kr + 5, kr * 2, kr * 2); // drop shadow
    juce::ColourGradient rim (Pal::cream, c.x, c.y - kr, Pal::deep, c.x, c.y + kr, false);
    g.setGradientFill (rim); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    const int knurls = big ? 60 : 24;
    g.setColour (Pal::ink.withAlpha (0.15f));
    for (int i = 0; i < knurls; ++i)
    {
        float a = angle + juce::MathConstants<float>::twoPi * (float) i / (float) knurls;
        g.drawLine (c.x + kr * 0.88f * std::sin (a), c.y - kr * 0.88f * std::cos (a), c.x + kr * std::sin (a), c.y - kr * std::cos (a), 1.0f);
    }

    // glossy liquid cap
    const float cr = kr * 0.82f;
    juce::ColourGradient cap (Pal::bgTop, c.x - cr * 0.4f, c.y - cr * 0.6f, Pal::orange, c.x + cr * 0.5f, c.y + cr, true);
    g.setGradientFill (cap); g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
    juce::ColourGradient gloss (juce::Colours::white.withAlpha (0.75f), c.x, c.y - cr, juce::Colours::white.withAlpha (0.0f), c.x, c.y, false);
    g.setGradientFill (gloss); g.fillEllipse (c.x - cr * 0.75f, c.y - cr * 0.95f, cr * 1.5f, cr * 1.0f);

    // pointer
    juce::Path p; p.addRoundedRectangle (-2.0f, -cr * 0.92f, 4.0f, cr * 0.42f, 2.0f);
    g.setColour (Pal::ink);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c));

    if (big)
    {
        g.setColour (Pal::ink);
        g.setFont (juce::FontOptions (r * 0.20f, juce::Font::bold));
        g.drawFittedText (juce::String ((int) std::round (s.getValue())) + "%", b.toNearestInt().withSizeKeepingCentre ((int) cr, (int) (r * 0.3f)), juce::Justification::centred, 1);
    }
}

ResonanzVerbEditor::ResonanzVerbEditor (ResonanzVerbProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    mainDial.setName ("main");
    mainDial.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    mainDial.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    mainDial.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    mainDial.setMouseDragSensitivity (300);
    addAndMakeVisible (mainDial);
    mainAtt = std::make_unique<Att> (p.apvts, "mix", mainDial);

    const char* ids[6] = { "size", "decay", "damping", "predelay", "width", "output" };
    const char* names[6] = { "SIZE", "DECAY", "DAMPING", "PRE-DELAY", "WIDTH", "OUTPUT" };
    for (int i = 0; i < 6; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        k.setColour (juce::Slider::textBoxTextColourId, Pal::ink);
        k.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        k.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        addAndMakeVisible (k);
        atts[(size_t) i] = std::make_unique<Att> (p.apvts, ids[i], k);
        auto& l = labels[(size_t) i];
        l.setText (names[i], juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, Pal::ink.withAlpha (0.8f));
        l.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        addAndMakeVisible (l);
    }
    for (int i = 0; i < p.getNumPrograms(); ++i) presetBox.addItem (p.getProgramName (i), i + 1);
    presetBox.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colours::white.withAlpha (0.45f));
    presetBox.setColour (juce::ComboBox::textColourId, Pal::ink);
    presetBox.setColour (juce::ComboBox::outlineColourId, Pal::deep.withAlpha (0.5f));
    presetBox.setColour (juce::ComboBox::arrowColourId, Pal::deep);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);
    setResizable (true, true);
    setResizeLimits (620, 460, 1240, 920);
    getConstrainer()->setFixedAspectRatio (620.0 / 460.0);
    setSize (620, 460);
    startTimerHz (30);
}

ResonanzVerbEditor::~ResonanzVerbEditor() { setLookAndFeel (nullptr); }

void ResonanzVerbEditor::timerCallback()
{
    phase += 0.02f;
    grDisplay = proc.limiterGain.load();
    repaint();
}

void ResonanzVerbEditor::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Pal::bgTop, 0, 0, Pal::bgBot, 0, b.getHeight(), false));
    g.fillAll();

    // animated liquid blobs
    for (int i = 0; i < 3; ++i)
    {
        float fx = b.getWidth() * (0.2f + 0.3f * (float) i) + 40.0f * std::sin (phase + (float) i * 2.1f);
        float fy = b.getHeight() * (0.3f + 0.2f * (float) (i % 2)) + 30.0f * std::cos (phase * 0.8f + (float) i);
        float rr = b.getWidth() * (0.22f + 0.05f * (float) i);
        juce::ColourGradient blob (juce::Colours::white.withAlpha (0.28f), fx, fy, juce::Colours::white.withAlpha (0.0f), fx + rr, fy, true);
        g.setGradientFill (blob); g.fillEllipse (fx - rr, fy - rr, rr * 2, rr * 2);
    }

    const float sc = b.getWidth() / 620.0f;
    g.setColour (Pal::ink);
    g.setFont (juce::FontOptions (26.0f * sc, juce::Font::bold));
    g.drawText ("RESONANZ VERB", juce::Rectangle<float> (24 * sc, 14 * sc, 400 * sc, 32 * sc), juce::Justification::left);
    g.setColour (Pal::ink.withAlpha (0.6f));
    g.setFont (juce::FontOptions (11.0f * sc));
    g.drawText ("PHYSICAL MODELING  WAVEGUIDE REVERB", juce::Rectangle<float> (26 * sc, 44 * sc, 400 * sc, 14 * sc), juce::Justification::left);

    // glass panel for small knobs
    auto panel = juce::Rectangle<float> (16 * sc, 318 * sc, b.getWidth() - 32 * sc, 128 * sc);
    g.setColour (juce::Colours::white.withAlpha (0.28f)); g.fillRoundedRectangle (panel, 18 * sc);
    g.setColour (juce::Colours::white.withAlpha (0.6f)); g.drawRoundedRectangle (panel, 18 * sc, 1.2f);

    // safety limiter LED
    const bool active = grDisplay < 0.98f;
    auto led = juce::Rectangle<float> (b.getWidth() - 150 * sc, 24 * sc, 12 * sc, 12 * sc);
    g.setColour (active ? juce::Colour (0xffff3b1f) : Pal::ink.withAlpha (0.2f)); g.fillEllipse (led);
    g.setColour (Pal::ink.withAlpha (0.7f));
    g.setFont (juce::FontOptions (11.0f * sc, juce::Font::bold));
    g.drawText ("SAFETY LIMIT", led.withX (led.getRight() + 6 * sc).withWidth (110 * sc), juce::Justification::left);

    g.setFont (juce::FontOptions (12.0f * sc, juce::Font::bold));
    g.drawText ("AMOUNT", juce::Rectangle<float> (0, 292 * sc, b.getWidth(), 18 * sc), juce::Justification::centred);
}

void ResonanzVerbEditor::resized()
{
    const float sc = (float) getWidth() / 620.0f;
    auto S = [sc] (float v) { return juce::roundToInt (v * sc); };
    presetBox.setBounds (getWidth() - S (170), S (44), S (150), S (24));
    mainDial.setBounds (getWidth() / 2 - S (120), S (54), S (240), S (240));
    const int w = (getWidth() - S (32)) / 6;
    for (int i = 0; i < 6; ++i)
    {
        int x = S (16) + i * w;
        labels[(size_t) i].setBounds (x, S (326), w, S (16));
        knobs[(size_t) i].setBounds (x + S (6), S (342), w - S (12), S (98));
    }
}
