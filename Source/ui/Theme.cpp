#include "Theme.h"
#include "../planets/PlanetCatalog.h"
#include <BinaryData.h>

namespace planets
{
namespace
{
using C = juce::Colour;

const std::vector<Theme>& themes()
{
    static const std::vector<Theme> t = {
        { "Auto (follow world)", C (0xff07090f), C (0xff0f1420), C (0xff1e2638), C (0xffe6ecf5), C (0xff7c88a0), C (0xff5ac8fa), C (0xffa78bfa), C (0xffff9f43) },
        { "Deep Space",     C (0xff07090f), C (0xff0f1420), C (0xff1e2638), C (0xffe6ecf5), C (0xff7c88a0), C (0xff5ac8fa), C (0xffa78bfa), C (0xffff9f43) },
        { "Mars Dust",      C (0xff120806), C (0xff1e0f0b), C (0xff3a1e15), C (0xfff5e6dc), C (0xffa88675), C (0xffff6a3d), C (0xffffc46b), C (0xff4fd1c5) },
        { "Europa Ice",     C (0xff0a1016), C (0xff111c26), C (0xff22384a), C (0xffe8f4fa), C (0xff86a2b5), C (0xff8fe3ff), C (0xffd9f3ff), C (0xffff7aa8) },
        { "Jovian Storm",   C (0xff110c09), C (0xff1c1510), C (0xff3a2a1e), C (0xfff6ebdd), C (0xffae957b), C (0xffe8a26a), C (0xfff2d3a2), C (0xff6fb7ff) },
        { "Saturn Gold",    C (0xff0f0d08), C (0xff1a170f), C (0xff383020), C (0xfff7f0dc), C (0xffada27e), C (0xfff2c14e), C (0xfff7e3a1), C (0xff9b8cff) },
        { "Neptune Abyss",  C (0xff050a1a), C (0xff0b1430), C (0xff1a2a58), C (0xffe2ebff), C (0xff7d8fc0), C (0xff4c7dff), C (0xff7fe0ff), C (0xffff5da2) },
        { "Venus Haze",     C (0xff14100a), C (0xff221a10), C (0xff443420), C (0xfffff4e0), C (0xffc2a982), C (0xffffb347), C (0xffffe08a), C (0xff6ad3a8) },
        { "Titan Smog",     C (0xff120d06), C (0xff1d160c), C (0xff3d2e18), C (0xfff5e9d2), C (0xffa89270), C (0xffd98b2b), C (0xffe8c07a), C (0xff57c7e3) },
        { "Io Sulfur",      C (0xff100f05), C (0xff1b1a0a), C (0xff3a3714), C (0xfffbf8de), C (0xffb3ae7a), C (0xffe8dc3a), C (0xffff7b30), C (0xff47d4ff) },
        { "Lunar Grey",     C (0xff0b0b0c), C (0xff161618), C (0xff2e2e32), C (0xffededf0), C (0xff8e8e96), C (0xffc9ccd6), C (0xffffffff), C (0xffff8a3d) },
        { "Solar Flare",    C (0xff140604), C (0xff220c07), C (0xff45170c), C (0xffffede3), C (0xffc38c74), C (0xffff4d1a), C (0xffffd23f), C (0xff3de0ff) },
        { "Aurora",         C (0xff04100e), C (0xff0a1c19), C (0xff163a33), C (0xffe3fff6), C (0xff7db3a4), C (0xff3df5a6), C (0xffb072ff), C (0xffff6bd6) },
        { "Nebula Pink",    C (0xff12061a), C (0xff1e0c2a), C (0xff3b1a52), C (0xfffbe8ff), C (0xffb48bc7), C (0xffff5fd2), C (0xff8b7bff), C (0xff5fffe0) },
        { "Supernova",      C (0xff0e0614), C (0xff190b22), C (0xff351846), C (0xfffff0fa), C (0xffba8fb4), C (0xffff3b6b), C (0xffffc93b), C (0xff3bb8ff) },
        { "Event Horizon",  C (0xff030303), C (0xff0c0b0a), C (0xff241f1a), C (0xfff2e9df), C (0xff8a7d70), C (0xffff8a00), C (0xffffd9a0), C (0xff8c6bff) },
        { "Pulsar",         C (0xff06081a), C (0xff0d1130), C (0xff1e2660), C (0xffe6e9ff), C (0xff8088c8), C (0xff6a7bff), C (0xffff6ae6), C (0xff6affb8) },
        { "Kuiper Frost",   C (0xff0a0e12), C (0xff121a21), C (0xff26343f), C (0xffedf6fa), C (0xff8fa3ae), C (0xffa7c7d9), C (0xffe2f1f8), C (0xffff9566) },
        { "Cosmic Latte",   C (0xff17130e), C (0xff241e17), C (0xff463a2c), C (0xfffff8e7), C (0xffc2b08f), C (0xfff5d9a8), C (0xffe9a86b), C (0xff79c2ff) },
        { "Red Dwarf",      C (0xff120505), C (0xff1f0909), C (0xff401414), C (0xffffe6e6), C (0xffc08080), C (0xffff3b3b), C (0xffff9e7a), C (0xff57e3d4) },
        { "Blue Giant",     C (0xff050b14), C (0xff0b1626), C (0xff193052), C (0xffe6f2ff), C (0xff7e9cc2), C (0xff3fa9ff), C (0xffffffff), C (0xffffb03f) },
        { "Dark Matter",    C (0xff050505), C (0xff0e0e10), C (0xff232329), C (0xffd8d8e0), C (0xff6e6e7c), C (0xff8e7cff), C (0xff4ae3b5), C (0xffff5a7a) },
        { "Quasar",         C (0xff08040f), C (0xff120a20), C (0xff2a1748), C (0xfff1e8ff), C (0xff9e88c0), C (0xffb44bff), C (0xff4be1ff), C (0xffffe14b) },
        { "Exo Teal",       C (0xff041012), C (0xff0a1d20), C (0xff173c40), C (0xffe1fbfc), C (0xff7db0b4), C (0xff22d3c5), C (0xfff4a261), C (0xffe76fff) },
        { "Eclipse",        C (0xff000000), C (0xff0b0b0b), C (0xff262626), C (0xfff5f5f5), C (0xff8c8c8c), C (0xffffffff), C (0xffffb300), C (0xffff3d8b) },
        { "Terra",          C (0xff06100a), C (0xff0d1a12), C (0xff1c3826), C (0xffe8f7ec), C (0xff86ad92), C (0xff4cc97a), C (0xff4ca8ff), C (0xffffb547) },
    };
    return t;
}

// the palette each world suggests (indices into themes())
const int kPlanetTheme[kNumPlanets] = {
    10, 7, 25, 10, 2, 21, 4, 9, 3, 17, 15, 5, 8, 3, 23, 10, 6, 13, 18, 17, 19,
    20, 25, 19, 13, 18, 11, 20, 14, 24, 15, 12, 16
};

int currentTheme = 1;
} // namespace

int numThemes() { return (int) themes().size(); }

const Theme& themeAt (int index) { return themes()[(size_t) juce::jlimit (0, numThemes() - 1, index)]; }

juce::StringArray themeNames()
{
    juce::StringArray s;
    for (auto& t : themes()) s.add (t.name);
    return s;
}

int resolveTheme (int themeIndex, int planetIndex)
{
    if (themeIndex <= 0)
        return kPlanetTheme[juce::jlimit (0, kNumPlanets - 1, planetIndex)];
    return juce::jlimit (1, numThemes() - 1, themeIndex);
}

const Theme& theme() { return themeAt (currentTheme); }
void setCurrentTheme (int resolvedIndex) { currentTheme = juce::jlimit (1, numThemes() - 1, resolvedIndex); }

namespace Fonts
{
namespace
{
    juce::Typeface::Ptr face (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
    juce::Typeface::Ptr medium() { static auto t = face (BinaryData::RajdhaniSemiBold_ttf, BinaryData::RajdhaniSemiBold_ttfSize); return t; }
    juce::Typeface::Ptr bold()   { static auto t = face (BinaryData::RajdhaniBold_ttf, BinaryData::RajdhaniBold_ttfSize); return t; }
    juce::Typeface::Ptr wide()   { static auto t = face (BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize); return t; }
}

juce::Font ui (float height, bool isBold)
{
    return juce::Font (juce::FontOptions (isBold ? bold() : medium()).withHeight (height));
}

juce::Font title (float height)
{
    return juce::Font (juce::FontOptions (wide()).withHeight (height));
}
} // namespace Fonts
} // namespace planets
