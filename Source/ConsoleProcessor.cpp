#include "ConsoleProcessor.h"
#include "ConsoleEditor.h"

namespace
{
    using Float  = juce::AudioParameterFloat;
    using Bool   = juce::AudioParameterBool;
    using Choice = juce::AudioParameterChoice;
    using Range  = juce::NormalisableRange<float>;
    using FloatAttr = juce::AudioParameterFloatAttributes;

    juce::ParameterID pid (const char* id) { return juce::ParameterID { id, 1 }; }

    FloatAttr attrFor (const bcp::Def& d)
    {
        const juce::String unit (d.unit);
        const int decimals = d.decimals;
        if (unit == "%")
            return FloatAttr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; });
        return FloatAttr().withStringFromValueFunction ([unit, decimals] (float v, int)
        {
            return unit.isEmpty() ? juce::String (v, decimals) : juce::String (v, decimals) + " " + unit;
        });
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout BoomBapConsoleProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    size_t n = 0;
    const bcp::Def* defs = bcp::defs (n);
    for (size_t i = 0; i < n; ++i)
    {
        const auto& d = defs[i];
        switch (d.kind)
        {
            case bcp::kFloat:
                layout.add (std::make_unique<Float> (pid (d.id), d.name, Range (d.lo, d.hi, d.step, d.skew), d.def, attrFor (d)));
                break;
            case bcp::kBool:
                layout.add (std::make_unique<Bool> (pid (d.id), d.name, d.def > 0.5f));
                break;
            case bcp::kChoice:
                layout.add (std::make_unique<Choice> (pid (d.id), d.name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
                break;
        }
    }
    return layout;
}

BoomBapConsoleProcessor::BoomBapConsoleProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    size_t n = 0;
    const bcp::Def* defs = bcp::defs (n);
    raw.reserve (n);
    for (size_t i = 0; i < n; ++i)
        raw.push_back (apvts.getRawParameterValue (defs[i].id));

    // every new copy gets its own channel number, so no two channels in a project are identical (a saved project restores its own)
    if (auto* ch = apvts.getParameter ("channel"))
        ch->setValueNotifyingHost (ch->convertTo0to1 ((float) (juce::Random::getSystemRandom().nextInt (99) + 1)));
}

bbc::Params BoomBapConsoleProcessor::readParams() const
{
    bbc::Params p;
    size_t n = 0;
    const bcp::Def* defs = bcp::defs (n);
    for (size_t i = 0; i < n; ++i)
        bcp::applyValue (p, defs[i], raw[i]->load());
    return p;
}

void BoomBapConsoleProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRateNow = sampleRate;
    chain.prepare (sampleRate);
    chain.setParams (readParams());
    setLatencySamples (chain.latencySamples());
}

bool BoomBapConsoleProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BoomBapConsoleProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2)
        return;

    chain.setParams (readParams());
    chain.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples());

    using L = ConsoleLive;
    auto set = [this] (L::Index i, double x) { live.v[(size_t) i].store ((float) x, std::memory_order_relaxed); };
    set (L::ChGain, chain.channelGainDb()); set (L::ChLow, chain.channelLowDb()); set (L::ChHigh, chain.channelHighDb());
    set (L::Xtalk, chain.crosstalkDb());    set (L::RoomDb, chain.roomLevelDb());
}

juce::AudioProcessorEditor* BoomBapConsoleProcessor::createEditor()
{
    return new BoomBapConsoleEditor (*this);
}

void BoomBapConsoleProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BoomBapConsoleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BoomBapConsoleProcessor();
}
