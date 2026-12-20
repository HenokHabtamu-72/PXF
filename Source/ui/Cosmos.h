#pragma once

#include "Widgets.h"
#include "../planets/PlanetRenderer.h"
#include "../presets/Presets.h"

class PlanetsProcessor;

namespace planets
{
/** The COSMOS system: the selected world, its moons (the Orbit modulators) and the world's presets. */
/** Frees the world strip thumbnails (the last editor closing). */
void releaseCosmosCaches();

class CosmosView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CosmosView (PlanetsProcessor& p);
    ~CosmosView() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void visibilityChanged() override;
   #if defined (PLANETS_OFFLINE_TOOL)
    juce::Image fullScreenSnapshot();
   #endif
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** ~30 Hz while visible. */
    void refresh (double nowSeconds);
    void planetChanged();
    void themeChanged();
    void setReducedMotion (bool reduce);

    std::function<void (int)> onPlanetChosen;
    std::function<void (int)> onLoadFactoryPreset;
    std::function<void (int)> onThemeChosen;

private:
    class PlanetScreen;
    std::unique_ptr<PlanetScreen> screen;
    juce::TextButton expand { "Full screen" };
    void openScreen();
    void beginSpin();
    void dragSpin (const juce::MouseEvent&, float diameter);
    bool turning = false;
    double turns = 0, dragStart = 0, previousDrag = 0, lastDragTime = 0;
    double velocity = 0;
    float reveal = 1.0f;
    bool reducedMotion = false, spinPaused = false;
    int hoveredWorld = -1;
    std::array<float, kNumPlanets> hoverLevel {};
    void endSpin();
    int lastPlanet = -1;
    void buildStars();
    void scrollStrip (int delta);
    static constexpr int cell = 88, visibleRows = 8, rowH = 37;
    int firstRow = 0;
    bool draggingScroll = false;
    juce::TextButton orbitData { "Orbit data" };
    juce::TextButton scrollLeft { "<" }, scrollRight { ">" };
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

} // namespace planets
