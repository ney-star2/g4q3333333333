#pragma once

#include <atomic>
#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include "ConsoleParamTable.h"

// Values the audio thread publishes for the editor (atomics, read at ~20 Hz).
struct ConsoleLive
{
    enum Index { ChGain, ChLow, ChHigh, Xtalk, RoomDb, Count };
    std::array<std::atomic<float>, Count> v;
    ConsoleLive() { for (auto& x : v) x.store (0.0f); v[RoomDb] = -120.0f; }
    float get (Index i) const { return v[(size_t) i].load(); }
};

class BoomBapConsoleProcessor : public juce::AudioProcessor
{
public:
    BoomBapConsoleProcessor();
    ~BoomBapConsoleProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Boom Bap Console"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }     // the room rings out

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    double currentSampleRate() const { return sampleRateNow; }

    juce::AudioProcessorValueTreeState apvts;
    ConsoleLive live;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    bbc::Params readParams() const;

    bbc::ConsoleChain chain;
    std::vector<std::atomic<float>*> raw;
    double sampleRateNow = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoomBapConsoleProcessor)
};
