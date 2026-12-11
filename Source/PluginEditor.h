#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Invisible hit areas: everything is drawn by MaelEditor from sprites rendered out of the MAEL76 design.
class Knob : public juce::Slider
{
public:
    Knob()
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setMouseDragSensitivity (220);
    }
    void paint (juce::Graphics&) override {}
    bool dim = false;
};

class PadButton : public juce::Button
{
public:
    explicit PadButton (const juce::String& text) : juce::Button (text) {}
    void paintButton (juce::Graphics&, bool, bool) override {}
    void buttonStateChanged() override
    {
        if (auto* p = getParentComponent())
            p->repaint (getBounds().expanded (30));
    }
    bool active = false;
};

class PowerSwitch : public juce::Button
{
public:
    PowerSwitch() : juce::Button ("Power") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool, bool) override {}
};

class MaelEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MaelEditor (MaelProcessor&);
    ~MaelEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setChoice (const char* id, int index);
    void drawSprite (juce::Graphics& g, const juce::Image& img, float x, float y) const;
    void drawKnob (juce::Graphics& g, const Knob& k, float cx, float cy, bool big);
    void drawLabels (juce::Graphics& g);
    void drawPads (juce::Graphics& g);
    void drawMeter (juce::Graphics& g);

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    MaelProcessor& proc;
    Knob inK, outK, atK, reK;
    juce::OwnedArray<PadButton> ratioB, meterB;
    PowerSwitch power;
    std::unique_ptr<SA> aIn, aOut, aAtk, aRel;
    std::unique_ptr<BA> aPow;

    juce::Image imgBg, imgSheen, imgKnobBig, imgKnobSmall, imgIndBig, imgIndSmall, imgBtnOff, imgBtnOn,
                imgSwOn, imgSwOff, imgLampOn, imgLampOff, imgMeter;
    float needle = -50.0f;
    bool powerOn = true;
};
