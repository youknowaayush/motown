#pragma once
#include <JuceHeader.h>
#include "Engine.h"
#include "ParamTable.h"

class MoTownProcessor : public juce::AudioProcessor
{
public:
    MoTownProcessor();
    void prepareToPlay (double sr, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "The Mo-Town"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Sharma's Personal"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    struct Ev { int n = 0; float v = 0; bool on = false; };
    void uiNote (int n, float v, bool on);          // message thread -> audio
    void uiZip() { zipReq = true; }
    bool popHostEv (Ev& e);                          // audio -> message thread (host MIDI shown on the keys)
    std::atomic<float> lvlL { 0 }, lvlR { 0 }, lvlB { 0 };
    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    motown::EP readParams() const;
    void hostNote (int n, float v, bool on);

    motown::Engine eng;
    std::vector<std::atomic<float>*> raw;
    std::atomic<float> *pModel, *pFeel, *pTape, *pIps, *pMlb, *pMlw;
    juce::AbstractFifo uiFifo { 256 }, hostFifo { 256 };
    Ev uiBuf[256], hostBuf[256];
    std::atomic<bool> zipReq { false };
    bool sustain = false; bool sustained[128] = {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MoTownProcessor)
};
