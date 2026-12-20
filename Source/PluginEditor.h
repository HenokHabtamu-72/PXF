#pragma once

#include "PluginProcessor.h"
#include "ui/Widgets.h"

namespace planets { class MainView; }

class PlanetsEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PlanetsEditor (PlanetsProcessor&);
    ~PlanetsEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Offline screenshots (planets_render shot). */
   #if defined (PLANETS_OFFLINE_TOOL)
    juce::Image fullScreenSnapshot();
   #endif
    int getNumScreenshotViews() const;
    void showScreenshotView (int v);
    void advanceForScreenshot();

    static constexpr int kWidth = 1280, kHeight = 820;

private:
    void timerCallback() override;
    void setScale (float s);

    PlanetsProcessor& proc;
    planets::PlanetsLookAndFeel lnf;
    std::unique_ptr<planets::MainView> view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlanetsEditor)
};
