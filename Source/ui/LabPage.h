#pragma once
#include "Pages.h"
#include "../lab/Session.h"

namespace planets
{
/** Evolve a sound, morph up to four sounds, or match a recording. The work itself lives in lab::Session. */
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
    void fileDragMove (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void evolveCurrent();

private:
    static constexpr int numSlots = lab::Session::numSlots;
    enum class Drop { none, match, morph };

    Preset current() const;
    void capture (int slot);
    void choose (int slot);
    void load (int slot);
    void apply (const Preset&);
    void hoverResult (int);
    void hoverSlot (int);
    void updateControls();
    void updateDrag (const juce::StringArray&, juce::Point<int>);
    juce::Rectangle<int> row (int) const;
    juce::Rectangle<int> slotRow (int) const;
    int slotAt (juce::Point<int>) const;

    lab::Session& session;
    juce::TextButton evolve { "Generate family" }, stop { "Cancel" }, match { "Choose audio" }, matchClear { "x" },
                     save { "Save sound" }, clearList { "Clear list" };
    juce::OwnedArray<juce::TextButton> captures, chooses, clears;
    juce::Slider amount, seed, mix;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String notice;                    // a short message that replaces the hint until the next action
    juce::StringArray dragged;
    Drop drop = Drop::none;
    int dropSlot = -1, hovered = -1, hoveredSlot = -1, seenVersion = -1;
};
}
