#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "engine/SynthEngine.h"
#include "presets/Presets.h"
#include "presets/PreviewPlayer.h"
#include "lab/Session.h"

class PlanetsProcessor : public juce::AudioProcessor
{
public:
    PlanetsProcessor();
    ~PlanetsProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Planets"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return currentPresetName; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---------------------------------------------------------------------------------------
    /** Message thread. Loads a preset (factory or user). */
    void applyPreset (const planets::Preset& p);
    /** Captures the current sound as a preset. */
    planets::Preset captureState (const juce::String& name, const juce::String& category) const;
    void initSound();
    juce::String currentPackKey;              // the pack sound that is loaded, if it came from a pack

    juce::String getMacroName (int i) const;
    void setMacroName (int i, const juce::String& n);

    juce::AudioProcessorValueTreeState apvts;
    planets::SynthEngine engine;
    juce::MidiKeyboardState keyboardState;
    planets::PreviewPlayer preview;           // preset browser hover audition, mixed into the output

    planets::lab::Session lab;                // the Lab page: morph slots, searches and results

    juce::String currentPresetName { "Init" };
    juce::String currentPresetCategory { "Synths" };
    int currentFactoryIndex = -1;
    std::atomic<int> planetIndex { 2 };
    std::atomic<int> themeIndex { 0 };
    std::atomic<int> presetVersion { 0 };     // bumped whenever a preset/state is loaded
    float uiScale = 0.0f;                     // 0 = pick a size that fits the screen
    std::atomic<int> uiBend { -1 }, uiModWheel { -1 };   // wheel moves from the editor, -1 = none pending
    int lastTab = 0;
    bool cosmosView = true;

private:
    juce::ValueTree extraState() const;
    void loadExtraState (const juce::ValueTree& t);

    std::array<juce::String, planets::kNumMacros> macroNames;
    mutable juce::CriticalSection nameLock;
    double internalPpq = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlanetsProcessor)
};
