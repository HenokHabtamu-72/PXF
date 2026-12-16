#pragma once

#include "Widgets.h"
#include "../planets/PlanetRenderer.h"
#include "../presets/Presets.h"

class PlanetsProcessor;

namespace planets
{
/** The COSMOS system: the selected world, its moons (the Orbit modulators) and the world's presets. */
class CosmosView : public juce::Component
{
public:
    explicit CosmosView (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** ~30 Hz while visible. */
    void refresh (double nowSeconds);
    void planetChanged();
    void themeChanged();

    std::function<void (int)> onPlanetChosen;
    std::function<void (int)> onLoadFactoryPreset;
    std::function<void (int)> onThemeChosen;

private:
    void buildStars();
    void paintOrbits (juce::Graphics&, bool front);

    PlanetsProcessor& proc;
    PlanetRenderer big;
    juce::Image stars;
    int starsTheme = -1;
    juce::Rectangle<int> sky, infoR, stripR, presetListR;
    juce::Point<float> centre;
    float radius = 100.0f;
    std::vector<int> worldPresets;
    std::vector<juce::Rectangle<int>> presetRows;
    std::vector<juce::Rectangle<int>> thumbRects;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };
    juce::ComboBox themeBox;
    double time = 0.0, lastNow = 0.0;
    float energy = 0.0f, flash = 0.0f;
    int lastEclipses = 0, stripOffset = 0, hoverPreset = -1, frame = 0;
    std::array<std::vector<juce::Point<float>>, 4> trails;
    std::array<float, 4> mx {}, my {}, mz {};
};

/** Factory + user preset browser (overlay). */
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void reload();

    std::function<void (const Preset&, int factoryIndex)> onLoad;
    std::function<void()> onClose;

private:
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void filter();
    void showSaveRow (bool show);
    void confirmSave();

    PlanetsProcessor& proc;
    juce::ListBox list { "presets", this };
    juce::TextEditor search;
    juce::ComboBox categoryBox, worldBox;
    juce::TextButton userBtn { "USER" }, saveBtn { "SAVE CURRENT" }, closeBtn { "CLOSE" }, folderBtn { "FOLDER" };
    juce::TextEditor saveName;
    juce::ComboBox saveCategory;
    juce::TextButton saveOk { "SAVE" }, saveCancel { "CANCEL" };
    juce::String status;
    bool saving = false;
    std::vector<Preset> user;
    struct Entry { const Preset* p; int factoryIndex; };
    std::vector<Entry> shown;
    int selectedRow = -1;
};
} // namespace planets
