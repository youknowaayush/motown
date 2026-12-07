#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class MoTownEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MoTownEditor (MoTownProcessor&);
    ~MoTownEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0e0603)); }
private:
    void timerCallback() override;
    void sendAllParams();
    MoTownProcessor& proc;
#if MOTOWN_WEBVIEW
    std::unique_ptr<juce::WebBrowserComponent> web;
    std::vector<float> sent; bool ready = false; std::unique_ptr<juce::FileChooser> chooser;
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MoTownEditor)
};
