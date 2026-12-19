#pragma once
#include "Pages.h"
#include "../lab/Lab.h"
#include <thread>

namespace planets
{
class LabPage final : public Page
{
public:
    explicit LabPage (PlanetsProcessor&);
    ~LabPage() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh() override;
    void visibilityChanged() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void start (juce::File = {});
    bool busy() const { return search != nullptr; }
private:
    void capture();
    void hover (int);
    void apply (const Preset&);
    juce::Rectangle<int> row (int) const;
    juce::TextButton evolve { "Generate family" }, match { "Choose audio" }, stop { "Cancel" },
                     store { "Capture A" }, save { "Save sound" };
    juce::Slider amount, seed, mix;
    juce::ComboBox target;
    Preset anchor;
    std::vector<Preset> users;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<lab::Search> search;
    std::thread worker;
    std::vector<lab::Result> results;
    juce::String summary { "Hover to listen. Click to load a sound." }, source;
    int hovered = -1, selected = -1;
};
}
