#pragma once

#include <memory>
#include <vector>
#include "ConsoleProcessor.h"
#include "Look.h"

// One small page: Console, Room, Output.
class BoomBapConsoleEditor : public juce::AudioProcessorEditor,
                           private juce::Timer
{
public:
    explicit BoomBapConsoleEditor (BoomBapConsoleProcessor&);
    ~BoomBapConsoleEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Control
    {
        const bcp::Def* def = nullptr;
        juce::Slider slider;
        juce::ToggleButton toggle;
        juce::ComboBox combo;
        juce::Label caption;
        std::unique_ptr<SliderAtt> sAtt;     // attachments last, so they are destroyed first
        std::unique_ptr<ButtonAtt> bAtt;
        std::unique_ptr<ComboAtt> cAtt;
    };

    struct Section
    {
        juce::String title;
        std::vector<Control*> controls;
        juce::Rectangle<int> bounds;
    };

    void buildControls();
    void layoutSection (Section&);
    void timerCallback() override;
    void paintHeader (juce::Graphics&);
    void paintLive (juce::Graphics&, juce::Rectangle<int>);

    BoomBapConsoleProcessor& proc;
    BoomBapLookAndFeel laf;
    juce::TooltipWindow tooltip { this, 500 };

    std::vector<std::unique_ptr<Control>> controls;
    std::vector<Section> sections;
    juce::Rectangle<int> liveArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoomBapConsoleEditor)
};
