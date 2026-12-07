#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <iterator>

ResonanzVerbProcessor::ResonanzVerbProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{}

juce::AudioProcessorValueTreeState::ParameterLayout ResonanzVerbProcessor::createLayout()
{
    using P = juce::AudioParameterFloat; using R = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<P> (juce::ParameterID { "mix", 1 }, "Amount", R (0.0f, 100.0f, 0.1f), 30.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
    p.push_back (std::make_unique<P> (juce::ParameterID { "size", 1 }, "Size", R (0.0f, 1.0f), 0.6f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "decay", 1 }, "Decay", R (0.2f, 12.0f, 0.01f, 0.4f), 2.8f, juce::AudioParameterFloatAttributes().withLabel ("s")));
    p.push_back (std::make_unique<P> (juce::ParameterID { "damping", 1 }, "Damping", R (0.0f, 1.0f), 0.45f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "predelay", 1 }, "Pre-Delay", R (0.0f, 200.0f, 0.1f), 12.0f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    p.push_back (std::make_unique<P> (juce::ParameterID { "width", 1 }, "Width", R (0.0f, 1.5f), 1.0f));
    p.push_back (std::make_unique<P> (juce::ParameterID { "output", 1 }, "Output", R (-24.0f, 12.0f, 0.1f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return { p.begin(), p.end() };
}

bool ResonanzVerbProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return l.getMainInputChannelSet() == out;
}

void ResonanzVerbProcessor::prepareToPlay (double sr, int block)
{
    reverb.prepare (sr, block);
    limiter.prepare (sr);
    wet.setSize (2, block);
    mixSm.reset (sr, 0.03); outSm.reset (sr, 0.03);
    mixSm.setCurrentAndTargetValue (apvts.getRawParameterValue ("mix")->load() * 0.01f);
    outSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));
}

void ResonanzVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals; // FTZ/DAZ on the CPU for this block
    const int n = buffer.getNumSamples(), nCh = buffer.getNumChannels();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || nCh == 0) return;
    if (wet.getNumSamples() < n) wet.setSize (2, n, false, false, true);

    // sanitize input (hosts can send garbage)
    for (int c = 0; c < nCh; ++c)
    {
        auto* d = buffer.getWritePointer (c);
        for (int s = 0; s < n; ++s) d[s] = SafetyLimiter::sanitize (d[s]);
    }

    reverb.setParameters (apvts.getRawParameterValue ("size")->load(),
                          apvts.getRawParameterValue ("decay")->load(),
                          apvts.getRawParameterValue ("damping")->load(),
                          apvts.getRawParameterValue ("predelay")->load(),
                          apvts.getRawParameterValue ("width")->load());
    mixSm.setTargetValue (apvts.getRawParameterValue ("mix")->load() * 0.01f);
    outSm.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));

    const float* inL = buffer.getReadPointer (0);
    const float* inR = buffer.getReadPointer (nCh > 1 ? 1 : 0);
    reverb.process (inL, inR, wet.getWritePointer (0), wet.getWritePointer (1), n);

    for (int s = 0; s < n; ++s)
    {
        const float m = mixSm.getNextValue();
        const float dryG = std::cos (m * juce::MathConstants<float>::halfPi); // equal-power
        const float wetG = std::sin (m * juce::MathConstants<float>::halfPi);
        const float g = outSm.getNextValue();
        for (int c = 0; c < nCh; ++c)
        {
            float dry = buffer.getSample (c, s);
            float w = nCh == 1 ? 0.5f * (wet.getSample (0, s) + wet.getSample (1, s)) : wet.getSample (juce::jmin (c, 1), s);
            buffer.setSample (c, s, (dry * dryG + w * wetG) * g);
        }
    }

    // safety: NaN/Inf/denormal sanitizer + limiter + clipper
    limiter.process (buffer);
    if (limiter.lastBlockHadInvalid()) reverb.reset(); // recover from blown-up state
    limiterGain.store (limiter.getGainReduction());
}

namespace
{
    struct Preset { const char* name; float mix, size, decay, damping, predelay, width, output; };
    const Preset kPresets[] = {
        { "Default",     30.0f, 0.60f, 2.80f, 0.45f, 12.0f, 1.00f,  0.0f },
        { "Voz",         22.0f, 0.50f, 1.80f, 0.55f, 40.0f, 1.00f,  0.0f },
        { "Guitarra",    28.0f, 0.55f, 2.20f, 0.45f, 20.0f, 1.20f,  0.0f },
        { "Teclado",     32.0f, 0.70f, 3.20f, 0.40f, 15.0f, 1.30f,  0.0f },
        { "Sopro",       26.0f, 0.65f, 2.60f, 0.50f, 25.0f, 1.10f,  0.0f },
        { "Violino",     35.0f, 0.80f, 3.80f, 0.35f, 18.0f, 1.20f,  0.0f },
        { "Baixo",       12.0f, 0.35f, 1.20f, 0.75f,  5.0f, 0.40f,  0.0f },
        { "Bateria",     18.0f, 0.45f, 1.40f, 0.60f,  8.0f, 1.10f, -1.0f },
        { "Percussao",   24.0f, 0.55f, 1.90f, 0.40f, 10.0f, 1.30f, -1.0f },
        { "Violao",      25.0f, 0.50f, 2.00f, 0.50f, 15.0f, 1.10f,  0.0f },
    };
}

int ResonanzVerbProcessor::getNumPrograms() { return (int) std::size (kPresets); }

const juce::String ResonanzVerbProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (kPresets[index].name) : juce::String();
}

void ResonanzVerbProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentPreset = index;
    const auto& p = kPresets[index];
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    set ("mix", p.mix); set ("size", p.size); set ("decay", p.decay); set ("damping", p.damping);
    set ("predelay", p.predelay); set ("width", p.width); set ("output", p.output);
}

juce::AudioProcessorEditor* ResonanzVerbProcessor::createEditor() { return new ResonanzVerbEditor (*this); }

void ResonanzVerbProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}
void ResonanzVerbProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ResonanzVerbProcessor(); }
