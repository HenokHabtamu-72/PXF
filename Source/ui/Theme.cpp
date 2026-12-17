#include "Theme.h"
#include "../planets/PlanetCatalog.h"
#include <BinaryData.h>

namespace planets
{
namespace
{
using C = juce::Colour;

//   name                  well           panel          hairline       print          print dim      accent         trace          mod            frame          cap            cap top        pointer      grain  light  metal  knurl
const std::vector<Theme>& themes()
{
    static const std::vector<Theme> t = {
        { "Auto (follow world)", C (0xff0c0d0f), C (0xff1b1c1f), C (0xff2b2d31), C (0xffe8e4dc), C (0xff8d8a84), C (0xffff7b29), C (0xfff0ebe2), C (0xffff7b29), C (0xff121315), C (0xff141416), C (0xffb9bcc2), C (0xfff4f1ea), 0.35f, false, false, true },
        { "Deep Space",     C (0xff0c0d0f), C (0xff1b1c1f), C (0xff2b2d31), C (0xffe8e4dc), C (0xff8d8a84), C (0xffff7b29), C (0xfff0ebe2), C (0xffff7b29), C (0xff121315), C (0xff141416), C (0xffb9bcc2), C (0xfff4f1ea), 0.35f, false, false, true },
        { "Mars Dust",      C (0xff160b08), C (0xff3a1f17), C (0xff4f2c21), C (0xfff3e2d3), C (0xffb08a76), C (0xffff8a3d), C (0xfff6dcc8), C (0xffff8a3d), C (0xff26140f), C (0xff1a110e), C (0xffc9a48a), C (0xfff8eadf), 0.45f, false, false, true },
        { "Europa Ice",     C (0xff1f2a33), C (0xffdfe5e8), C (0xffb7c1c8), C (0xff22303a), C (0xff5a6670), C (0xff2f6bff), C (0xffbfe3ff), C (0xff2f6bff), C (0xffc9d1d6), C (0xff2f3a42), C (0xff2f3a42), C (0xfff2f6f8), 0.22f, true,  false, true },
        { "Jovian Storm",   C (0xff2a2119), C (0xffd8c7ae), C (0xffbba78a), C (0xff3a2b1e), C (0xff605141), C (0xffd9541e), C (0xfff2c89a), C (0xffd9541e), C (0xffc4b195), C (0xff2b231d), C (0xff2b231d), C (0xfff2e6d6), 0.38f, true,  false, true },
        { "Saturn Gold",    C (0xff100e0b), C (0xff2a2620), C (0xff3d372d), C (0xffefe3c6), C (0xffa39577), C (0xffe8b33a), C (0xfff3e3b8), C (0xffe8b33a), C (0xff1b1814), C (0xff15130f), C (0xffd4b26a), C (0xfff6ecd2), 0.35f, false, false, true },
        { "Neptune Abyss",  C (0xff070c15), C (0xff142033), C (0xff22324b), C (0xffdfe8f5), C (0xff7f90aa), C (0xff46a7ff), C (0xffcfe6ff), C (0xff46a7ff), C (0xff0d1625), C (0xffaab2bc), C (0xffd2d7de), C (0xff10151d), 0.30f, false, true,  true },
        { "Venus Haze",     C (0xff2c261c), C (0xffe7dcc5), C (0xffccbea1), C (0xff4a3b28), C (0xff6a5e4b), C (0xffc8501f), C (0xfff2d4a0), C (0xffc8501f), C (0xffd6c9ae), C (0xff3a3d42), C (0xff3a3d42), C (0xffefe6d4), 0.38f, true,  false, true },
        { "Titan Smog",     C (0xff13110c), C (0xff2f2a1f), C (0xff433c2d), C (0xffeee1c2), C (0xffa2967a), C (0xffe39a2e), C (0xfff0dcae), C (0xffe39a2e), C (0xff211d15), C (0xff1a1712), C (0xff1a1712), C (0xfff2e8cf), 0.42f, false, false, true },
        { "Io Sulfur",      C (0xff121108), C (0xff34321a), C (0xff4a472b), C (0xfff4efc9), C (0xffaaa47c), C (0xfff0d23a), C (0xfff6eeb2), C (0xffff7b29), C (0xff22210f), C (0xff15140b), C (0xffc9c08a), C (0xfffbf6db), 0.42f, false, false, true },
        { "Lunar Grey",     C (0xff1d1f22), C (0xffc9cacc), C (0xffaeb0b3), C (0xff1f2124), C (0xff515458), C (0xffe5402a), C (0xffe8eaec), C (0xffe5402a), C (0xffb3b5b8), C (0xff1b1c1e), C (0xff1b1c1e), C (0xfff2f2f2), 0.20f, true,  false, true },
        { "Solar Flare",    C (0xff0f0706), C (0xff2b1410), C (0xff42221b), C (0xfffbe4d8), C (0xffb6877a), C (0xffff5a24), C (0xffffd7c2), C (0xffff5a24), C (0xff1c0d0a), C (0xff140a08), C (0xffc8a08e), C (0xfffff1e8), 0.36f, false, false, true },
        { "Aurora",         C (0xff050c0a), C (0xff10221e), C (0xff1e3732), C (0xffe0f1ea), C (0xff7fa197), C (0xff3fe0a5), C (0xffd4f6e8), C (0xff3fe0a5), C (0xff0a1714), C (0xffe6dfcf), C (0xffe6dfcf), C (0xff1b1f1d), 0.30f, false, false, true },
        { "Nebula Pink",    C (0xff0e0811), C (0xff2a1830), C (0xff3f2747), C (0xfff6e6f7), C (0xffad8bb2), C (0xffff6ad5), C (0xfff7d3f2), C (0xffff6ad5), C (0xff1c1021), C (0xff140c17), C (0xffb9a7c2), C (0xfffff0fb), 0.36f, false, false, true },
        { "Supernova",      C (0xff1c1a1d), C (0xfff0ece6), C (0xffd6d0c7), C (0xff1c1a1d), C (0xff6d686e), C (0xffff3b5c), C (0xfff5d8de), C (0xffff3b5c), C (0xffe2ddd5), C (0xff1c1a1d), C (0xff1c1a1d), C (0xffffffff), 0.18f, true,  false, true },
        { "Event Horizon",  C (0xff000000), C (0xff0d0d0d), C (0xff232323), C (0xffece7df), C (0xff8b857c), C (0xffff8a00), C (0xfff5ede0), C (0xffff8a00), C (0xff070707), C (0xff1a1a1a), C (0xffa8a8a8), C (0xfff5f5f5), 0.25f, false, false, true },
        { "Pulsar",         C (0xff080915), C (0xff171a33), C (0xff282c4f), C (0xffe5e7ff), C (0xff8a8fc4), C (0xff7c8cff), C (0xffdfe2ff), C (0xff7c8cff), C (0xff0f1124), C (0xffb4b8c8), C (0xffd9dbe5), C (0xff12142a), 0.30f, false, true,  true },
        { "Kuiper Frost",   C (0xff1e252b), C (0xffd4dde3), C (0xffb7c2c9), C (0xff1f2a33), C (0xff55616a), C (0xffff7a45), C (0xffcfe2ee), C (0xffff7a45), C (0xffc1cbd2), C (0xffe9edf0), C (0xffe9edf0), C (0xff1f2a33), 0.20f, true,  false, true },
        { "Cosmic Latte",   C (0xff2a2723), C (0xffd9d5cd), C (0xffc0bab0), C (0xff3c3833), C (0xff5f5b54), C (0xffd45a2a), C (0xfff0c7a8), C (0xffd45a2a), C (0xffc7c2b8), C (0xff3d4247), C (0xff3d4247), C (0xfff1ede6), 0.55f, true,  false, true },
        { "Red Dwarf",      C (0xff140707), C (0xff3a1414), C (0xff4f2020), C (0xfff8e1dc), C (0xffb88880), C (0xffff4d3d), C (0xffffd6cf), C (0xffff4d3d), C (0xff270d0d), C (0xffe5dccb), C (0xffe5dccb), C (0xff2a1010), 0.36f, false, false, true },
        { "Blue Giant",     C (0xff16202e), C (0xffc6d3e6), C (0xffacbbd1), C (0xff15202e), C (0xff4c5a70), C (0xff1f5bff), C (0xffd0ddf2), C (0xff1f5bff), C (0xffb2c1d8), C (0xfff2f4f8), C (0xfff2f4f8), C (0xff15202e), 0.20f, true,  false, true },
        { "Dark Matter",    C (0xff08080a), C (0xff161618), C (0xff27272b), C (0xffdcdce2), C (0xff80808a), C (0xffa08bff), C (0xffe2ddff), C (0xffa08bff), C (0xff0e0e10), C (0xff0d0d0f), C (0xff0d0d0f), C (0xffe8e8ee), 0.20f, false, false, false },
        { "Quasar",         C (0xff0b0714), C (0xff22163a), C (0xff352452), C (0xffefe6ff), C (0xffa08cc2), C (0xff4be1ff), C (0xffdff8ff), C (0xff4be1ff), C (0xff170f28), C (0xff120c1d), C (0xffb3a6cc), C (0xfff6f0ff), 0.30f, false, false, true },
        { "Exo Teal",       C (0xff051011), C (0xff0f2a2b), C (0xff1d4042), C (0xffdef4f3), C (0xff7eaaa8), C (0xfff4a261), C (0xffd8f1ef), C (0xfff4a261), C (0xff0a1c1d), C (0xff0a1415), C (0xffa9b9b8), C (0xffeefaf9), 0.30f, false, false, true },
        { "Eclipse",        C (0xff000000), C (0xff060606), C (0xff1e1e1e), C (0xfff2f2f2), C (0xff8a8a8a), C (0xffffffff), C (0xffffffff), C (0xffffb300), C (0xff000000), C (0xff141414), C (0xff141414), C (0xffffffff), 0.10f, false, false, false },
        { "Terra",          C (0xff0a0f09), C (0xff1f2a1c), C (0xff31402c), C (0xffe6efdc), C (0xff8fa287), C (0xffffb347), C (0xffe8f2d8), C (0xffffb347), C (0xff151d13), C (0xffe8e0cc), C (0xffe8e0cc), C (0xff1f2a1c), 0.36f, false, false, true },
    };
    return t;
}

// the finish each world suggests (indices into themes())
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
int currentThemeIndex() { return currentTheme; }

namespace Fonts
{
namespace
{
    // Geist runs larger than the faces the layouts were first drawn with; one factor keeps every size in step.
    constexpr float kScale = 0.86f;

    juce::Typeface::Ptr face (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
    // held until the last editor closes (releaseFaces), never until the host unloads the plugin
    struct Faces { juce::Typeface::Ptr regular, medium, semi, mono; };
    Faces& faces() { static Faces f; return f; }
    juce::Typeface::Ptr get (juce::Typeface::Ptr& slot, const char* data, int size)
    {
        if (slot == nullptr) slot = face (data, size);
        return slot;
    }
    juce::Typeface::Ptr regularFace()  { return get (faces().regular, BinaryData::GeistRegular_ttf, BinaryData::GeistRegular_ttfSize); }
    juce::Typeface::Ptr mediumFace()   { return get (faces().medium, BinaryData::GeistMedium_ttf, BinaryData::GeistMedium_ttfSize); }
    juce::Typeface::Ptr semiFace()     { return get (faces().semi, BinaryData::GeistSemiBold_ttf, BinaryData::GeistSemiBold_ttfSize); }
    juce::Typeface::Ptr monoFace()     { return get (faces().mono, BinaryData::GeistMonoMedium_ttf, BinaryData::GeistMonoMedium_ttfSize); }
}

void releaseFaces() { faces() = {}; }

juce::Font ui (float height, bool isBold)
{
    return juce::Font (juce::FontOptions (isBold ? semiFace() : mediumFace()).withHeight (height * kScale));
}

juce::Font regular (float height)
{
    return juce::Font (juce::FontOptions (regularFace()).withHeight (height * kScale));
}

juce::Font title (float height)
{
    return juce::Font (juce::FontOptions (semiFace()).withHeight (height));
}

juce::Font mono (float height)
{
    return juce::Font (juce::FontOptions (monoFace()).withHeight (height * kScale));
}
} // namespace Fonts

juce::String sentenceCase (const juce::String& s)
{
    static const juce::StringArray keep { "LFO", "LFOS", "FM", "AM", "RM", "FX", "EQ", "OTT", "ADSR", "LP", "HP", "BP", "PW",
                                          "PWM", "MS-20", "WT", "MIDI", "CPU", "XY", "UI", "AT", "MW", "PB", "LR" };
    juce::StringArray words;
    words.addTokens (s, " ", "");
    for (auto& w : words)
    {
        const auto core = w.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-");
        const auto up = core.toUpperCase();
        if (up == "HZ")       w = w.replace (core, "Hz");
        else if (up == "KHZ") w = w.replace (core, "kHz");
        else if (up == "DB")  w = w.replace (core, "dB");
        else if (up == "MS")  w = w.replace (core, "ms");
        else if (keep.contains (up) || core.length() <= 1 || core.containsAnyOf ("0123456789")) {}
        else w = w.toLowerCase();
    }
    auto out = words.joinIntoString (" ");
    for (int i = 0; i < out.length(); ++i)
        if (juce::CharacterFunctions::isLetter (out[i]))
        {
            out = out.substring (0, i) + out.substring (i, i + 1).toUpperCase() + out.substring (i + 1);
            break;
        }
    return out;
}

} // namespace planets
