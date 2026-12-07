#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// "Liquid light orange" look: glossy radio-style dial with knurled rim and tick scale.
class LiquidLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

class ResonanzVerbEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanzVerbEditor (ResonanzVerbProcessor&);
    ~ResonanzVerbEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    ResonanzVerbProcessor& proc;
    LiquidLookAndFeel lnf;
    juce::ComboBox presetBox;
    juce::Slider mainDial;
    std::array<juce::Slider, 6> knobs;
    std::array<juce::Label, 6> labels;
    std::unique_ptr<Att> mainAtt;
    std::array<std::unique_ptr<Att>, 6> atts;
    float phase = 0.0f, grDisplay = 1.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanzVerbEditor)
};
