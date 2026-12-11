#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

using juce::Colour;
using juce::Graphics;
using juce::Rectangle;

namespace
{

juce::Font makeFont (float size, bool bold, float spacingPx = 0.0f)
{
    juce::Font f (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    if (spacingPx != 0.0f)
        f.setExtraKerningFactor (spacingPx / size);
    return f;
}

void centredText (Graphics& g, const juce::String& t, float x, float y, float size, bool bold, float spacing, Colour col)
{
    g.setFont (makeFont (size, bold, spacing));
    g.setColour (col);
    g.drawText (t, Rectangle<float> (260.0f, 24.0f).withCentre ({ x, y }), juce::Justification::centred, false);
}

juce::Image img (const void* data, int size) { return juce::ImageCache::getFromMemory (data, size); }

// VU scale: needle deflection is proportional to voltage, 0 VU sits at 1.0 of a 1.4125 (+3 dB) full scale.
float vuToAngle (float vuDb)
{
    const float v = juce::jlimit (0.0f, 1.4125f, std::pow (10.0f, vuDb / 20.0f));
    return -50.0f + v / 1.4125f * 100.0f;
}

// Design geometry (logical px): knob centres and radii
constexpr float kInX = 190, kOutX = 410, kBigY = 128, kBigR = 46, kBigBezel = 58;
constexpr float kAtkX = 560, kAtkY = 78, kRelY = 174, kSmallR = 24, kSmallBezel = 36;
} // namespace

// ------------------------------------------------------------------ Editor
MaelEditor::MaelEditor (MaelProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    imgBg = img (BinaryData::bg_png, BinaryData::bg_pngSize);
    imgSheen = img (BinaryData::sheen_png, BinaryData::sheen_pngSize);
    imgKnobBig = img (BinaryData::knob_big_png, BinaryData::knob_big_pngSize);
    imgKnobSmall = img (BinaryData::knob_small_png, BinaryData::knob_small_pngSize);
    imgIndBig = img (BinaryData::ind_big_png, BinaryData::ind_big_pngSize);
    imgIndSmall = img (BinaryData::ind_small_png, BinaryData::ind_small_pngSize);
    imgBtnOff = img (BinaryData::btn_off_png, BinaryData::btn_off_pngSize);
    imgBtnOn = img (BinaryData::btn_on_png, BinaryData::btn_on_pngSize);
    imgSwOn = img (BinaryData::sw_on_png, BinaryData::sw_on_pngSize);
    imgSwOff = img (BinaryData::sw_off_png, BinaryData::sw_off_pngSize);
    imgLampOn = img (BinaryData::lamp_on_png, BinaryData::lamp_on_pngSize);
    imgLampOff = img (BinaryData::lamp_off_png, BinaryData::lamp_off_pngSize);
    imgMeter = img (BinaryData::meter_png, BinaryData::meter_pngSize);

    for (auto* k : { &inK, &outK, &atK, &reK })
    {
        addAndMakeVisible (*k);
        k->onValueChange = [this, k] { repaint (k->getBounds().expanded (45)); };
    }

    aIn  = std::make_unique<SA> (p.apvts, "input", inK);
    aOut = std::make_unique<SA> (p.apvts, "output", outK);
    aAtk = std::make_unique<SA> (p.apvts, "attack", atK);
    aRel = std::make_unique<SA> (p.apvts, "release", reK);

    static const char* ratioLabels[4] = { "20", "12", "8", "4" };
    static const int ratioIndex[4] = { 3, 2, 1, 0 };           // choice index: 0=4, 1=8, 2=12, 3=20
    static const char* meterLabels[4] = { "GR", "+8", "+6", "+4" };
    for (int i = 0; i < 4; ++i)
    {
        auto* rb = ratioB.add (new PadButton (ratioLabels[i]));
        addAndMakeVisible (rb);
        rb->onClick = [this, i] { setChoice ("ratio", ratioIndex[i]); };
        auto* mb = meterB.add (new PadButton (meterLabels[i]));
        addAndMakeVisible (mb);
        mb->onClick = [this, i] { setChoice ("meter", i); };
    }
    addAndMakeVisible (power);
    aPow = std::make_unique<BA> (p.apvts, "power", power);
    power.onStateChange = [this] { repaint (power.getBounds().expanded (40)); repaint (991, 39, 94, 94); };

    setResizable (false, false);
    setSize (1120, 280);   // last: resized() needs all children to exist
    startTimerHz (30);
}

MaelEditor::~MaelEditor() { stopTimer(); }

void MaelEditor::setChoice (const char* id, int index)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) index));
        prm->endChangeGesture();
    }
}

void MaelEditor::resized()
{
    if (ratioB.size() < 4 || meterB.size() < 4)
        return;
    const int big = (int) (kBigBezel * 2), small = (int) (kSmallBezel * 2);
    inK.setBounds  (Rectangle<int> (big, big).withCentre ({ (int) kInX, (int) kBigY }));
    outK.setBounds (Rectangle<int> (big, big).withCentre ({ (int) kOutX, (int) kBigY }));
    atK.setBounds  (Rectangle<int> (small, small).withCentre ({ (int) kAtkX, (int) kAtkY }));
    reK.setBounds  (Rectangle<int> (small, small).withCentre ({ (int) kAtkX, (int) kRelY }));
    const int ys[4] = { 76, 110, 144, 178 };
    for (int i = 0; i < 4; ++i)
    {
        ratioB[i]->setBounds (650, ys[i], 48, 32);
        meterB[i]->setBounds (952, ys[i], 48, 32);
    }
    power.setBounds (1021, 120, 34, 62);
}

void MaelEditor::timerCallback()
{
    if (ratioB.size() < 4 || meterB.size() < 4)
        return;
    const int ratioChoice = (int) std::lround (proc.apvts.getRawParameterValue ("ratio")->load());
    const int meterChoice = (int) std::lround (proc.apvts.getRawParameterValue ("meter")->load());
    for (int i = 0; i < 4; ++i)
    {
        const bool ra = (3 - i) == ratioChoice, ma = i == meterChoice;
        if (ratioB[i]->active != ra) { ratioB[i]->active = ra; repaint (ratioB[i]->getBounds().expanded (30)); }
        if (meterB[i]->active != ma) { meterB[i]->active = ma; repaint (meterB[i]->getBounds().expanded (30)); }
    }
    const bool on = proc.apvts.getRawParameterValue ("power")->load() > 0.5f;
    if (on != powerOn)
    {
        powerOn = on;
        for (auto* k : { &inK, &outK, &atK, &reK }) k->dim = ! on;
        repaint();
    }

    float target = -50.0f;
    if (on)
    {
        if (meterChoice == 0)   // gain reduction: rests at 0 VU, swings left as dB of reduction grows
            target = vuToAngle (-proc.grDb.load());
        else                    // output level; the 0 VU reference moves with the +4/+6/+8 setting
        {
            const float ref = -18.0f + (float) (meterChoice == 1 ? 4 : meterChoice == 2 ? 2 : 0);
            target = vuToAngle (proc.outLevelDb.load() - ref);
        }
    }
    needle += (target - needle) * 0.25f;
    repaint (726, 70, 204, 118);
}

void MaelEditor::drawSprite (Graphics& g, const juce::Image& im, float x, float y) const
{
    g.drawImageTransformed (im, juce::AffineTransform::scale (0.5f).translated (x, y), false);
}

void MaelEditor::drawKnob (Graphics& g, const Knob& k, float cx, float cy, bool big)
{
    const auto& body = big ? imgKnobBig : imgKnobSmall;
    drawSprite (g, body, cx - body.getWidth() * 0.25f, cy - body.getHeight() * 0.25f);
    const float r = big ? kBigR : kSmallR;
    const double prop = k.valueToProportionOfLength (k.getValue());
    const float angle = juce::degreesToRadians (-135.0f + 270.0f * (float) prop);
    const auto& ind = big ? imgIndBig : imgIndSmall;
    // indicator sits 4 px below the cap's top edge, 10 px of sprite padding, and turns about the knob centre
    g.drawImageTransformed (ind, juce::AffineTransform::scale (0.5f)
                                     .translated (cx - 2.0f - 10.0f, cy - r + 4.0f - 10.0f)
                                     .rotated (angle, cx, cy), false);
    if (k.dim)
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        const float rr = (big ? kBigBezel : kSmallBezel) + 4.0f;
        g.fillEllipse (Rectangle<float> (rr * 2, rr * 2).withCentre ({ cx, cy }));
    }
}

void MaelEditor::drawLabels (Graphics& g)
{
    const Colour pink (0xffffc2dd);
    static const char* bigLabels[9] = { "\xE2\x88\x9E", "48", "36", "30", "24", "18", "12", "6", "0" };
    static const char* smallLabels[7] = { "1", "2", "3", "4", "5", "6", "7" };
    struct Def { float cx, cy, r; bool big; };
    const Def defs[4] = { { kInX, kBigY, kBigR, true }, { kOutX, kBigY, kBigR, true },
                          { kAtkX, kAtkY, kSmallR, false }, { kAtkX, kRelY, kSmallR, false } };
    for (const auto& d : defs)
    {
        const int n = d.big ? 9 : 7;
        const float LR = d.r + (d.r > 30.0f ? 26.0f : 21.0f);
        for (int i = 0; i < n; ++i)
        {
            const float th = juce::degreesToRadians (-135.0f + (float) i * 270.0f / (float) (n - 1));
            centredText (g, juce::String (juce::CharPointer_UTF8 (d.big ? bigLabels[i] : smallLabels[i])),
                         d.cx + LR * std::sin (th), d.cy - LR * std::cos (th), 11.0f, false, 0.0f, pink);
        }
    }
    centredText (g, "RATIO", 674, 60, 11, true, 2, pink);
    centredText (g, "METER", 976, 60, 11, true, 2, pink);
    centredText (g, "POWER", 1038, 208, 11, true, 2, pink);
    centredText (g, "INPUT", 190, 208, 11, true, 2, pink);
    centredText (g, "OUTPUT", 410, 208, 11, true, 2, pink);
    centredText (g, "ATTACK", 560, 127, 10, true, 2, pink);
    centredText (g, "RELEASE", 560, 224, 10, true, 2, pink);
    centredText (g, "MAEL76 LIMITING AMPLIFIER", 828, 208, 10, false, 2, pink);
    g.setFont (makeFont (13.0f, true, 3.0f));
    g.setColour (Colour (0xfff2a58f));
    g.drawText ("MAEL76", Rectangle<float> (80.0f, 42.0f, 200.0f, 20.0f), juce::Justification::centredLeft, false);
    centredText (g, "3ael on Spotify", 560, 250, 12, true, 2, Colour (0xff5a1f40));
}

void MaelEditor::drawPads (Graphics& g)
{
    const int ys[4] = { 76, 110, 144, 178 };
    for (int group = 0; group < 2; ++group)
    {
        auto& arr = group == 0 ? ratioB : meterB;
        const float x = group == 0 ? 650.0f : 952.0f;
        for (int i = 0; i < 4; ++i)
        {
            const bool pressed = arr[i]->active || arr[i]->isDown();
            drawSprite (g, pressed ? imgBtnOn : imgBtnOff, x - 24.0f, (float) ys[i] - 24.0f);
            const float dy = pressed ? 4.0f : 0.0f;
            g.setFont (makeFont (12.0f, true, 1.0f));
            g.setColour (pressed ? juce::Colours::white : Colour (0xffff7cb8));
            g.drawText (arr[i]->getButtonText(), Rectangle<float> (x, (float) ys[i] + dy, 48.0f, 28.0f), juce::Justification::centred, false);
        }
    }
}

void MaelEditor::drawMeter (Graphics& g)
{
    drawSprite (g, imgMeter, 726.0f - 30.0f, 70.0f - 30.0f);
    g.saveState();
    g.addTransform (juce::AffineTransform::translation (726.0f, 70.0f));
    g.reduceClipRegion (Rectangle<int> (0, 0, 204, 118));
    const float cx = 102.0f, cy = 112.0f, R = 80.0f;
    const Colour ink (0xff6b3a54), red (0xffd81b7a);

    auto polar = [&] (float angleDeg, float rad)
    {
        const float a = juce::degreesToRadians (angleDeg);
        return juce::Point<float> (cx + rad * std::sin (a), cy - rad * std::cos (a));
    };

    {   // scale arc, with the +VU zone in red
        juce::Path arc, redArc;
        arc.addCentredArc (cx, cy, R, R, 0.0f, juce::degreesToRadians (-50.0f), juce::degreesToRadians (vuToAngle (0.0f)), true);
        redArc.addCentredArc (cx, cy, R, R, 0.0f, juce::degreesToRadians (vuToAngle (0.0f)), juce::degreesToRadians (50.0f), true);
        g.setColour (ink);
        g.strokePath (arc, juce::PathStrokeType (1.5f));
        g.setColour (red);
        g.strokePath (redArc, juce::PathStrokeType (3.0f));
    }
    static const float majors[9] = { -20, -10, -7, -5, -3, 0, 1, 2, 3 };
    static const char* majorText[9] = { "20", "10", "7", "5", "3", "0", "1", "2", "3" };
    static const float minors[7] = { -15, -9, -8, -6, -4, -2, -1 };
    for (float m : minors)
    {
        const float a = vuToAngle (m);
        g.setColour (ink);
        g.drawLine (juce::Line<float> (polar (a, R - 4.0f), polar (a, R)), 1.0f);
    }
    for (int i = 0; i < 9; ++i)
    {
        const float a = vuToAngle (majors[i]);
        const bool hot = majors[i] >= 0.0f;
        g.setColour (hot ? red : ink);
        g.drawLine (juce::Line<float> (polar (a, R - 8.0f), polar (a, R + 1.0f)), 1.8f);
        const auto p = polar (a, R + 10.0f);
        juce::String t = majorText[i];
        if (majors[i] < 0.0f) t = juce::String (juce::CharPointer_UTF8 ("\xE2\x88\x92")) + t;   // minus sign
        else if (majors[i] > 0.0f) t = "+" + t;
        centredText (g, t, p.x, p.y, 9.0f, true, 0.0f, hot ? red : ink);
    }
    centredText (g, "VU", 102, 96, 10, true, 0, Colour (0xff8a2c5e));

    g.setColour (Colour (0xff25102a));
    g.saveState();
    g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (needle), cx, cy));
    g.drawLine (cx, cy, cx, 26.0f, 1.8f);
    g.restoreState();
    g.fillEllipse (Rectangle<float> (14.0f, 14.0f).withCentre ({ cx, cy }));
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.5f), 0.0f, 0.0f,
                                             juce::Colours::transparentWhite, 0.0f, 59.0f, false));
    g.fillRect (Rectangle<float> (0.0f, 0.0f, 204.0f, 59.0f));
    g.restoreState();
}

void MaelEditor::paint (Graphics& g)
{
    g.setImageResampling (Graphics::highResamplingQuality);
    drawSprite (g, imgBg, 0.0f, 0.0f);
    drawKnob (g, inK, kInX, kBigY, true);
    drawKnob (g, outK, kOutX, kBigY, true);
    drawKnob (g, atK, kAtkX, kAtkY, false);
    drawKnob (g, reK, kAtkX, kRelY, false);
    drawLabels (g);
    drawPads (g);
    drawMeter (g);
    drawSprite (g, power.getToggleState() ? imgSwOn : imgSwOff, 1023.0f - 12.0f, 122.0f - 12.0f);
    drawSprite (g, powerOn ? imgLampOn : imgLampOff, 1021.0f - 30.0f, 69.0f - 30.0f);
    drawSprite (g, imgSheen, 0.0f, 0.0f);
}
