#pragma once
#include "../planets/MoonOrbit.h"
#include "../planets/PlanetRenderer.h"

namespace planets
{
// One view per window. Geometric paths and textured discs are cached on resize.
class MoonView
{
public:
    float prepare (int world, juce::Rectangle<int> area, float radius, bool linear);
    void update (double seconds, juce::Point<float> cursor);
    void draw (juce::Graphics&, bool foreground, bool showTracks);
    juce::String countLabel() const;
    juce::String readout() const;
    bool isHovering() const { return hovered != nullptr; }
    bool empty() const { return bodies.empty(); }
    bool linearScale() const { return linear; }

private:
    struct Body
    {
        explicit Body (const astronomy::Orbit& path) : orbit (path) {}
        astronomy::Orbit orbit;
        float axis = 0, size = 0;
        juce::Image image;
        juce::Path front, back;
        juce::Point<float> pos;
        double depth = 0;
        bool primary = false;
        void buildTrack();
    };
    std::vector<Body> bodies;
    std::vector<Body*> order;
    juce::Point<float> centre;
    int planet = -1;
    bool linear = false;
    float globeRadius = 0;
    PlanetRenderer lunarDisc;
    double lunarTurns = 0;
    const Body* hovered = nullptr;
};
} // namespace planets
