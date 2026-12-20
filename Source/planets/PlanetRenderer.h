#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>
#include "PlanetCatalog.h"

namespace planets
{
/** Decoded surface maps of one world. */
struct PlanetMaps
{
    int w = 0, h = 0;                 // albedo, packed 0x00RRGGBB
    std::vector<uint32_t> albedo;
    int cw = 0, ch = 0;               // cloud cover 0..255
    std::vector<uint8_t> clouds;
    int ew = 0, eh = 0;               // emission 0..255
    std::vector<uint8_t> emission;
};

/** Message thread: decodes (and caches a few of) the bundled maps. */
std::shared_ptr<const PlanetMaps> loadPlanetMaps (int planetIndex);

/**
    Renders a rotating, lit planet on the CPU.

    Everything that doesn't change while the world turns (the sphere mapping, lighting, ring shadows,
    rings and atmosphere) is precomputed once per planet and size. A frame only scrolls the surface
    and cloud maps under the fixed lighting, so a 400 px world costs a couple of milliseconds.
*/
class PlanetRenderer
{
public:
    /** Rebuilds caches when the planet or diameter changed. */
    void setup (int planetIndex, int diameterPx);

    /** Square canvas size (pixels) that the planet, rings and halo occupy. */
    int canvasSize() const noexcept { return canvas; }
    int diameter() const noexcept { return diam; }
    int planet() const noexcept { return index; }

    /** Draws centred at c. time (seconds) turns the world; glow 0..1 brightens the atmosphere. */
    void draw (juce::Graphics& g, juce::Point<float> c, double time, float glow = 0.0f, double turns = 0.0);

    /** A still image of a world (thumbnails). */
    static juce::Image snapshot (int planetIndex, int diameterPx, double time = 0.0);

private:
    struct Px
    {
        int x, y;
        float u0, v;           // texel coordinates of the albedo map at zero rotation
        float light;           // diffuse light incl. ring shadow
        float night;           // 1 on the night side (emission visibility)
        float spec;            // specular highlight weight
        float rim;             // atmosphere tint near the limb
        float cover;           // anti-aliased edge coverage
    };

    void build();
    void renderSurface (double time, double turns);

    int index = -1, diam = 0, canvas = 0;
    std::shared_ptr<const PlanetMaps> maps;
    std::vector<Px> pix;
    juce::Image surface, ringBack, ringFront, halo;
    double lastTime = -1.0, lastTurns = 0.0;
    juce::Colour atmo;
    float spinRate = 0.02f, cloudRate = 0.03f, emissionAmt = 0.0f;
};

} // namespace planets
