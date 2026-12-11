#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"

class MaelProcessor : public juce::AudioProcessor
{
public:
    MaelProcessor();
    ~MaelProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MAEL76"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> grDb { 0.0f };          // current gain reduction in dB (positive)
    std::atomic<float> outLevelDb { -100.0f }; // output peak in dBFS

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    mael76::Compressor comp;
    float outPeak = 0.0f;
};
