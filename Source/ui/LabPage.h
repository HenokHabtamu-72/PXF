#pragma once
#include "Pages.h"
#include "../lab/Lab.h"
#include <thread>

namespace planets
{
class LabPage final : public Page, public juce::FileDragAndDropTarget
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
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void start (juce::File = {});
   #if defined (PLANETS_OFFLINE_TOOL)
    int resultCount() const { return (int) results.size(); }
   #endif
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
    juce::String dragName;
    int hovered = -1, selected = -1;
};
}
