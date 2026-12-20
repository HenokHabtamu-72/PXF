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
        { "Auto (follow world)", C (0xff090c14), C (0xff1b2130), C (0xff343d51), C (0xfff3f5ff), C (0xffb1bed7), C (0xffffa06f), C (0xffb8cbff), C (0xffffa06f), C (0xff111626), C (0xff101521), C (0xffb6c2de), C (0xfff3f5ff), 0.14f, false, false, true },
        { "Deep Space",     C (0xff090c14), C (0xff1b2130), C (0xff343d51), C (0xfff3f5ff), C (0xffb1bed7), C (0xffffa06f), C (0xffb8cbff), C (0xffffa06f), C (0xff111626), C (0xff101521), C (0xffb6c2de), C (0xfff3f5ff), 0.14f, false, false, true },
        { "Mars Dust",      C (0xff190f16), C (0xff362329), C (0xff583c41), C (0xfffff1e6), C (0xffdcb7ac), C (0xffff845f), C (0xffffcba5), C (0xffff845f), C (0xff25181e), C (0xff1b1219), C (0xffe9a183), C (0xfffff1e6), 0.14f, false, false, true },
        { "Europa Ice",     C (0xff0a1a33), C (0xffdceaf6), C (0xffb5cde1), C (0xff122d49), C (0xff3c556d), C (0xff125eca), C (0xff8be0ff), C (0xff125eca), C (0xffc4dbef), C (0xff1b3551), C (0xff1b3551), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Jovian Storm",   C (0xff201922), C (0xffefe1d3), C (0xffcfb9ac), C (0xff3b2325), C (0xff65453e), C (0xffa8412d), C (0xffffbf97), C (0xffa8412d), C (0xffdac7b6), C (0xff452d32), C (0xff452d32), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Saturn Gold",    C (0xff0e0c16), C (0xff252234), C (0xff433e54), C (0xfffff4da), C (0xffd3c6bc), C (0xffffb64d), C (0xffffe1a1), C (0xffffb64d), C (0xff191727), C (0xff151323), C (0xffe4ba77), C (0xfffff4da), 0.14f, false, false, true },
        { "Neptune Abyss",  C (0xff060c20), C (0xff152448), C (0xff314570), C (0xffedf5ff), C (0xffb0ccf1), C (0xff57d5ff), C (0xff86b9ff), C (0xff57d5ff), C (0xff0d1834), C (0xff0a1229), C (0xffb5cef8), C (0xffedf5ff), 0.14f, false, false, true },
        { "Venus Haze",     C (0xff241525), C (0xfff5dcd5), C (0xffdcbcb8), C (0xff402132), C (0xff683b43), C (0xffa32b52), C (0xffffa3bb), C (0xffa32b52), C (0xffeac4bd), C (0xff482b3c), C (0xff482b3c), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Titan Smog",     C (0xff12131d), C (0xff292a39), C (0xff494a5b), C (0xfffff2d8), C (0xffc6bdb1), C (0xffffab4c), C (0xffffd59a), C (0xffffab4c), C (0xff181c29), C (0xff0f1623), C (0xffde9351), C (0xfffff2d8), 0.14f, false, false, true },
        { "Io Sulfur",      C (0xff11151a), C (0xff262c32), C (0xff444e54), C (0xfff7f6e6), C (0xffbdcac9), C (0xfff8d249), C (0xfffff295), C (0xfff8d249), C (0xff191f26), C (0xff13171a), C (0xffefd268), C (0xfff7f6e6), 0.14f, false, false, true },
        { "Lunar Grey",     C (0xff141920), C (0xffe4e6eb), C (0xffc0c6d0), C (0xff192131), C (0xff4f5c70), C (0xffb8392d), C (0xfff8cdba), C (0xffb8392d), C (0xffcfd4dc), C (0xff292f3a), C (0xff292f3a), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Solar Flare",    C (0xff180f16), C (0xff31202e), C (0xff59384c), C (0xfffff2e7), C (0xffdab6c4), C (0xffff7859), C (0xffffac78), C (0xffff7859), C (0xff1d141d), C (0xff18121b), C (0xfff37956), C (0xfffff2e7), 0.14f, false, false, true },
        { "Aurora",         C (0xff061624), C (0xff102f3b), C (0xff245065), C (0xffe2fff7), C (0xffa0d5d1), C (0xff73e8b9), C (0xffb8acff), C (0xff73e8b9), C (0xff0d1c30), C (0xff0b1724), C (0xff74ccbf), C (0xffe2fff7), 0.14f, false, false, true },
        { "Nebula Pink",    C (0xff160e22), C (0xff322440), C (0xff533e66), C (0xfffff1f8), C (0xffd4bbdc), C (0xffff91bf), C (0xffe8b7ff), C (0xffff91bf), C (0xff23182f), C (0xff1b1127), C (0xffe8a2be), C (0xfffff1f8), 0.14f, false, false, true },
        { "Supernova",      C (0xff1d1230), C (0xffede5fc), C (0xffcfc0e6), C (0xff30194c), C (0xff62517c), C (0xff8140b2), C (0xffe6bbff), C (0xff8140b2), C (0xffdcd0f3), C (0xff3c2c5f), C (0xff3c2c5f), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Event Horizon",  C (0xff05060c), C (0xff121521), C (0xff292e41), C (0xfff8f6ff), C (0xffa8b0c8), C (0xffff8c66), C (0xffc0b4ff), C (0xffff8c66), C (0xff0b0d15), C (0xff090b14), C (0xffb5aacb), C (0xfff8f6ff), 0.14f, false, false, true },
        { "Pulsar",         C (0xff100d28), C (0xff201b47), C (0xff403769), C (0xfff7f6ff), C (0xffc3bcea), C (0xffb698ff), C (0xff84e7f3), C (0xffb698ff), C (0xff151333), C (0xff0b0a23), C (0xffb4abee), C (0xfff7f6ff), 0.14f, false, false, true },
        { "Kuiper Frost",   C (0xff0e222d), C (0xffd7eae9), C (0xffafcfcc), C (0xff123438), C (0xff3c6267), C (0xff006e77), C (0xff81ece5), C (0xff006e77), C (0xffbcdad9), C (0xff143c42), C (0xff143c42), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Cosmic Latte",   C (0xff1b1b24), C (0xfff7eedc), C (0xffd6c8b2), C (0xff322b27), C (0xff5d5247), C (0xffa94b2d), C (0xffffd8a4), C (0xffa94b2d), C (0xffe7dbc6), C (0xff323039), C (0xff323039), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Red Dwarf",      C (0xff160c18), C (0xff351c2b), C (0xff563246), C (0xfffff1ef), C (0xffe1b3be), C (0xffff6e86), C (0xffffaa99), C (0xffff6e86), C (0xff241321), C (0xff180f19), C (0xffeb7e83), C (0xfffff1ef), 0.14f, false, false, true },
        { "Blue Giant",     C (0xff101539), C (0xffdce2ff), C (0xffb7c3ef), C (0xff192853), C (0xff435680), C (0xff354dc3), C (0xff98c5ff), C (0xff354dc3), C (0xffc6d2fb), C (0xff22346a), C (0xff22346a), C (0xfff6f8ff), 0.14f, true,  false, true },
        { "Dark Matter",    C (0xff07070e), C (0xff1d1a26), C (0xff383145), C (0xfff1effe), C (0xffbdb6d3), C (0xffbf9ffe), C (0xffd5caff), C (0xffbf9ffe), C (0xff110f1a), C (0xff13121b), C (0xff8474a5), C (0xfff1effe), 0.14f, false, false, true },
        { "Quasar",         C (0xff0d0f29), C (0xff242542), C (0xff414568), C (0xfff9f7ff), C (0xffbcbfe8), C (0xffff9a62), C (0xff96ddff), C (0xffff9a62), C (0xff161933), C (0xff14162d), C (0xffdcad86), C (0xfff9f7ff), 0.14f, false, false, true },
        { "Exo Teal",       C (0xff051819), C (0xff103736), C (0xff275855), C (0xffe5fff8), C (0xffa8d4c9), C (0xff68e0c7), C (0xffa7ffe5), C (0xff68e0c7), C (0xff0b2428), C (0xff08181a), C (0xff8ed9c9), C (0xffe5fff8), 0.14f, false, false, true },
        { "Eclipse",        C (0xff0a0b10), C (0xff1d2028), C (0xff383d49), C (0xfff5f3f2), C (0xffb5bbc9), C (0xffff6d59), C (0xffffc2af), C (0xffff6d59), C (0xff0d1018), C (0xff10141b), C (0xff9ca5ba), C (0xfff5f3f2), 0.14f, false, false, true },
        { "Terra",          C (0xff061123), C (0xff162a40), C (0xff304961), C (0xffeef8ff), C (0xffabc8df), C (0xff63e2c6), C (0xff8bd9ff), C (0xff63e2c6), C (0xff0d1d30), C (0xff091626), C (0xff98d7d9), C (0xffeef8ff), 0.14f, false, false, true },
        { "Obsidian",       C (0xff07080a), C (0xff17181b), C (0xff343539), C (0xfff7f7f5), C (0xffb3b5bc), C (0xffff704d), C (0xffffcab6), C (0xffff704d), C (0xff101113), C (0xff0d0e10), C (0xffb3b6bc), C (0xffffffff), 0.08f, false, false, true },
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
    // Keep the print scale consistent across the panel and the displays.
    constexpr float kScale = 0.98f;

    juce::Typeface::Ptr face (const char* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
    // held until the last editor closes (releaseFaces), never until the host unloads the plugin
    struct Faces { juce::Typeface::Ptr regular, medium, semi, heading, mono; };
    Faces& faces() { static Faces f; return f; }
    juce::Typeface::Ptr get (juce::Typeface::Ptr& slot, const char* data, int size)
    {
        if (slot == nullptr) slot = face (data, size);
        return slot;
    }
    juce::Typeface::Ptr regularFace()  { return get (faces().regular, BinaryData::PublicSansRegular_ttf, BinaryData::PublicSansRegular_ttfSize); }
    juce::Typeface::Ptr mediumFace()   { return get (faces().medium, BinaryData::PublicSansMedium_ttf, BinaryData::PublicSansMedium_ttfSize); }
    juce::Typeface::Ptr semiFace()     { return get (faces().semi, BinaryData::PublicSansBold_ttf, BinaryData::PublicSansBold_ttfSize); }
    juce::Typeface::Ptr headingFace()  { return get (faces().heading, BinaryData::InterBold_ttf, BinaryData::InterBold_ttfSize); }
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
    return juce::Font (juce::FontOptions (headingFace()).withHeight (height));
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
