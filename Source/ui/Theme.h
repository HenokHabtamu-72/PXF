#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace planets
{
/** A finish for the whole instrument: panel material, silkscreen print, knob caps and one accent. */
struct Theme
{
    const char* name;
    juce::Colour bg;        // recessed wells: displays, inputs, screens
    juce::Colour panel;     // panel surface
    juce::Colour outline;   // hairlines, grooves
    juce::Colour text;      // silkscreen print: labels, ticks
    juce::Colour dim;       // secondary print
    juce::Colour accent;    // the one accent: LEDs, selection, modulation
    juce::Colour accent2;   // traces in displays
    juce::Colour mod;       // modulation rings
    juce::Colour frame;     // outer frame: header bar and keyboard bed
    juce::Colour cap;       // knob body
    juce::Colour capTop;    // knob top insert (same as cap for plain knobs)
    juce::Colour pointer;   // pointer line on the knob body
    float grain;            // panel texture, 0..1
    bool light;             // light panel with dark print
    bool capMetal;          // knob body is metal (spun aluminium look)
    bool knurl;             // knurled knob edge
};

/** Theme 0 is "Auto" (follows the selected world); 1..numThemes()-1 are fixed finishes. */
int numThemes();
const Theme& themeAt (int index);
juce::StringArray themeNames();

/** Resolves "Auto" to the finish that suits a world. */
int resolveTheme (int themeIndex, int planetIndex);

/** The finish the UI is currently drawn with. */
const Theme& theme();
void setCurrentTheme (int resolvedIndex);
int currentThemeIndex();

namespace Fonts
{
    /** Drops the embedded typefaces; they load again on next use. Called when the last editor closes. */
    void releaseFaces();
    /** Interface text (Geist). bold = semibold. */
    juce::Font ui (float height, bool bold = false);
    /** Regular weight for longer text. */
    juce::Font regular (float height);
    /** The wordmark and large headings. */
    juce::Font title (float height);
    /** Figures and values (Geist Mono). */
    juce::Font mono (float height);
}

/** "OSC A ANALOG" -> "Osc A analog": sentence case that keeps acronyms (LFO, FM, FX...). */
juce::String sentenceCase (const juce::String& s);

} // namespace planets
