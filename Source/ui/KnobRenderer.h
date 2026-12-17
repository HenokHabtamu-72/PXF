#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

namespace planets
{
/** Material of a knob, taken from the current theme. */
struct KnobLook
{
    juce::Colour cap, capTop, panel;
    bool metal = false;     // spun-metal body (silver knobs)
    bool insert = false;    // separate metal top insert ("silver top")
    bool knurl = true;      // knurled edge
    bool light = false;     // light panel: softer shadow

    static KnobLook fromTheme (const Theme& t);
    bool operator== (const KnobLook& o) const noexcept;
};

/** The static part of a hardware knob (body, edge, insert, contact shadow), lit from the upper left.
    Rendered per pixel once per size and finish, then cached. Everything that moves (pointer, scale,
    modulation) is drawn on top by the caller. */
class KnobRenderer
{
public:
    /** Image for a knob body of the given diameter in physical pixels. The image is larger than the
        knob by pad() on every side, to hold the shadow; its centre is the knob's centre. */
    static juce::Image body (int diameterPx, const KnobLook& look);
    /** Frees every cached body image (the last editor closing). */
    static void releaseCache();
    static int pad (int diameterPx) noexcept { return (int) std::ceil ((float) diameterPx * 0.22f) + 2; }

    /** Radius of the top insert as a fraction of the body radius (0 when there is none). */
    static float insertRadius (const KnobLook& look) noexcept { return look.insert ? 0.64f : 0.0f; }

    /** Draws a complete knob into r (the body's bounds): cached body, then the pointer at angle (radians,
        0 = up, clockwise). The body is snapped to the device pixel grid so it is copied, not resampled;
        returns the centre it was drawn at. */
    static juce::Point<float> draw (juce::Graphics& g, juce::Rectangle<float> r, float angle, const KnobLook& look,
                                    juce::Colour pointerColour, float opacity = 1.0f);
};

} // namespace planets
