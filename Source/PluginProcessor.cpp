#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout MaelProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input", NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack", NormalisableRange<float> (1.0f, 7.0f), 3.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release", NormalisableRange<float> (1.0f, 7.0f), 4.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "ratio", 1 }, "Ratio", StringArray { "4", "8", "12", "20" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "meter", 1 }, "Meter", StringArray { "GR", "+8", "+6", "+4" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "power", 1 }, "Power", true));
    return l;
}

MaelProcessor::MaelProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MAEL76", createLayout())
{
}

void MaelProcessor::prepareToPlay (double sampleRate, int)
{
    comp.prepare (sampleRate);
    outPeak = 0.0f;
}

bool MaelProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void MaelProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int ch = buffer.getNumChannels();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    const bool power = apvts.getRawParameterValue ("power")->load() > 0.5f;
    if (! power || ch < 1)
    {
        grDb.store (0.0f);
        outLevelDb.store (-100.0f);
        return;
    }

    comp.setParams ((int) std::lround (apvts.getRawParameterValue ("ratio")->load()),
                    apvts.getRawParameterValue ("attack")->load(),
                    apvts.getRawParameterValue ("release")->load(),
                    apvts.getRawParameterValue ("input")->load(),
                    apvts.getRawParameterValue ("output")->load());

    float* l = buffer.getWritePointer (0);
    float* r = ch > 1 ? buffer.getWritePointer (1) : nullptr;
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        double a = l[i], b = r != nullptr ? (double) r[i] : a;
        comp.processFrame (a, b);
        l[i] = (float) a;
        if (r != nullptr) r[i] = (float) b;
        peak = std::max (peak, std::max (std::abs ((float) a), std::abs ((float) b)));
    }
    outPeak = std::max (peak, outPeak * 0.9f);
    grDb.store ((float) comp.getGainReductionDb());
    outLevelDb.store (20.0f * std::log10 (outPeak + 1.0e-6f));
}

juce::AudioProcessorEditor* MaelProcessor::createEditor() { return new MaelEditor (*this); }

void MaelProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MaelProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MaelProcessor(); }
