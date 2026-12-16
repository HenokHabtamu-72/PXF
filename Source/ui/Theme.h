#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace planets
{
struct Theme
{
    const char* name;
    juce::Colour bg, panel, outline, text, dim, accent, accent2, mod;
};

/** Theme 0 is "Auto" (follows the selected world); 1..numThemes()-1 are fixed palettes. */
int numThemes();
const Theme& themeAt (int index);
juce::StringArray themeNames();

/** Resolves "Auto" to the palette that suits a world. */
int resolveTheme (int themeIndex, int planetIndex);

/** The palette the UI is currently drawn with. */
const Theme& theme();
void setCurrentTheme (int resolvedIndex);

namespace Fonts
{
    juce::Font ui (float height, bool bold = false);
    juce::Font title (float height);
}
} // namespace planets
