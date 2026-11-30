#include "ConsoleEditor.h"

namespace
{
    constexpr int kW = 760, kH = 360, kHeader = 62, kGap = 10, kPanelH = 200, kPad = 12;
    constexpr int kWeights[3] = { 4, 4, 2 };
}

BoomBapConsoleEditor::BoomBapConsoleEditor (BoomBapConsoleProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    buildControls();
    setSize (kW, kH);
    startTimerHz (10);
}

BoomBapConsoleEditor::~BoomBapConsoleEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BoomBapConsoleEditor::buildControls()
{
    size_t n = 0;
    const bcp::Def* defs = bcp::defs (n);
    for (size_t i = 0; i < n; ++i)
    {
        const auto& d = defs[i];
        auto c = std::make_unique<Control>();
        c->def = &d;

        if (d.kind == bcp::kFloat)
        {
            c->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            c->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
            c->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
            c->slider.setTooltip (d.tip);
            addAndMakeVisible (c->slider);
            c->sAtt = std::make_unique<SliderAtt> (proc.apvts, d.id, c->slider);
        }
        else if (d.kind == bcp::kBool)
        {
            c->toggle.setButtonText (d.caption);
            c->toggle.setTooltip (d.tip);
            addAndMakeVisible (c->toggle);
            c->bAtt = std::make_unique<ButtonAtt> (proc.apvts, d.id, c->toggle);
        }
        else
        {
            c->combo.addItemList (juce::StringArray::fromTokens (d.choices, "|", ""), 1);
            c->combo.setTooltip (d.tip);
            addAndMakeVisible (c->combo);
            c->cAtt = std::make_unique<ComboAtt> (proc.apvts, d.id, c->combo);
        }
        if (d.kind != bcp::kBool)
        {
            c->caption.setText (d.caption, juce::dontSendNotification);
            c->caption.setJustificationType (d.kind == bcp::kFloat ? juce::Justification::centred : juce::Justification::centredLeft);
            c->caption.setFont (juce::Font (juce::FontOptions (10.5f)));
            addAndMakeVisible (c->caption);
        }

        Section* sec = nullptr;
        for (auto& s : sections) if (s.title == d.section) { sec = &s; break; }
        if (sec == nullptr) { sections.push_back ({}); sec = &sections.back(); sec->title = d.section; }
        sec->controls.push_back (c.get());
        controls.push_back (std::move (c));
    }
}

void BoomBapConsoleEditor::layoutSection (Section& s)
{
    auto r = s.bounds.reduced (kPad, 0);
    r.removeFromTop (26);
    std::vector<Control*> toggles, combos, knobs;
    for (auto* c : s.controls)
        (c->def->kind == bcp::kBool ? toggles : c->def->kind == bcp::kChoice ? combos : knobs).push_back (c);

    if (! toggles.empty())
    {
        auto row = r.removeFromTop (28);
        const int w = row.getWidth() / (int) toggles.size();
        for (auto* c : toggles) c->toggle.setBounds (row.removeFromLeft (w));
    }
    if (! combos.empty())
    {
        auto row = r.removeFromTop (44);
        const int w = row.getWidth() / (int) combos.size();
        for (auto* c : combos)
        {
            auto cell = row.removeFromLeft (w).reduced (3, 0);
            c->caption.setBounds (cell.removeFromTop (15));
            c->combo.setBounds (cell.removeFromTop (24));
        }
    }
    if (! knobs.empty())
    {
        auto row = r.removeFromBottom (juce::jmin (100, r.getHeight()));
        const int w = row.getWidth() / (int) knobs.size();
        for (auto* c : knobs)
        {
            auto cell = row.removeFromLeft (w);
            c->caption.setBounds (cell.removeFromTop (14));
            c->slider.setBounds (cell);
        }
    }
}

void BoomBapConsoleEditor::resized()
{
    auto area = getLocalBounds().withTrimmedTop (kHeader).reduced (kPad, 0);
    int total = 0; for (int w : kWeights) total += w;
    const int usable = area.getWidth() - 2 * kGap;
    int x = area.getX();
    for (size_t i = 0; i < sections.size() && i < 3; ++i)
    {
        const int w = (int) (usable * kWeights[i] / (double) total);
        sections[i].bounds = { x, area.getY(), w, kPanelH };
        layoutSection (sections[i]);
        x += w + kGap;
    }
    liveArea = { area.getX(), area.getY() + kPanelH + kGap, area.getWidth(), getHeight() - (area.getY() + kPanelH + kGap) - kGap };
}

void BoomBapConsoleEditor::timerCallback() { repaint(); }

void BoomBapConsoleEditor::paintHeader (juce::Graphics& g)
{
    g.setColour (colours::cream);
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawText ("BOOM BAP CONSOLE", 16, 12, 320, 30, juce::Justification::centredLeft);
    g.setColour (colours::dim);
    g.setFont (juce::Font (juce::FontOptions (11.5f)));
    g.drawText ("put it on every channel  |  desk character  |  one shared room  |  zero latency", 16, 38, 560, 16, juce::Justification::centredLeft);
}

void BoomBapConsoleEditor::paintLive (juce::Graphics& g, juce::Rectangle<int> area)
{
    using L = ConsoleLive;
    drawPanelBox (g, area, "THIS CHANNEL  (its own tolerances, different on every channel)");
    auto r = area.reduced (kPad, 0);
    r.removeFromTop (30);

    auto sgn = [] (float v, int d) { return (v >= 0 ? "+" : "") + juce::String (v, d); };
    struct Item { const char* label; juce::String value; };
    const float room = proc.live.get (L::RoomDb);
    const Item items[] =
    {
        { "LEVEL",      sgn (proc.live.get (L::ChGain), 2) + " dB" },
        { "LOW TILT",   sgn (proc.live.get (L::ChLow), 2) + " dB" },
        { "HIGH TILT",  sgn (proc.live.get (L::ChHigh), 2) + " dB" },
        { "CROSSTALK",  juce::String (proc.live.get (L::Xtalk), 1) + " dB" },
        { "ROOM LEVEL", room <= -100.0f ? juce::String ("--") : juce::String (room, 1) + " dB" },
    };
    const int w = r.getWidth() / 5;
    for (const auto& it : items)
    {
        auto cell = r.removeFromLeft (w);
        g.setColour (colours::dim);
        g.setFont (juce::Font (juce::FontOptions (9.5f)));
        g.drawText (it.label, cell.removeFromTop (14), juce::Justification::centredLeft);
        g.setColour (colours::cream);
        g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
        g.drawText (it.value, cell.removeFromTop (22), juce::Justification::centredLeft);
    }
}

void BoomBapConsoleEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    paintHeader (g);
    for (const auto& s : sections)
        drawPanelBox (g, s.bounds, s.title);
    paintLive (g, liveArea);
}
