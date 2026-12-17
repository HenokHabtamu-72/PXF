#include "ParamBuilder.h"

namespace planets
{
namespace PhysicalChoices
{
    const juce::StringArray& materials()
    {
        static const juce::StringArray a { "Steel", "Bowl", "Glass", "Wood", "Marimba", "Membrane", "String", "Bell", "Plate",
                                           "Golden", "Prime", "Crystal" };
        return a;
    }
    const juce::StringArray& exciters()
    {
        static const juce::StringArray a { "Strike", "Mallet", "Pluck", "Burst", "Scrape", "Bow", "Rub", "Audio in" };
        return a;
    }
    const juce::StringArray& bodyTypes()   { static const juce::StringArray a { "Strings", "Plate", "Bell", "Glass", "Hollow" }; return a; }
    const juce::StringArray& bodyTunings() { static const juce::StringArray a { "Follow notes", "Fixed scale" }; return a; }
    const juce::StringArray& roots()
    {
        static const juce::StringArray a { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return a;
    }
    const juce::StringArray& scales()
    {
        static const juce::StringArray a { "Major", "Minor", "Dorian", "Pentatonic", "Fifths", "Octaves", "Whole tone", "Harmonic" };
        return a;
    }
}

void registerPhysicalParams (ParamBuilder& b, PhysicalParamIdx& ix)
{
    const char* letters[] = { "A", "B", "C", "D" };
    for (int i = 0; i < kNumOsc; ++i)
    {
        const juce::String p = juce::String ("osc") + letters[i] + "_md_";
        const juce::String n = juce::String ("Osc ") + letters[i] + " ";
        b.group = juce::String ("MODAL ") + letters[i];
        b.voice = true;
        auto& o = ix.osc[(size_t) i];
        o.material = b.C (p + "material", n + "Material", PhysicalChoices::materials(), matGlass);
        o.exciter  = b.C (p + "exciter", n + "Exciter", PhysicalChoices::exciters(), exMallet);
        o.morph    = b.F (p + "morph", n + "Material Morph", 0, 1, 0, Disp::Percent);
        o.stiff    = b.F (p + "stiff", n + "Stiffness", -1, 1, 0, Disp::Bipolar);
        o.decay    = b.F (p + "decay", n + "Decay", 0, 1, 0.55f, Disp::Percent);
        o.bright   = b.F (p + "bright", n + "Brightness", 0, 1, 0.5f, Disp::Percent);
        o.pos      = b.F (p + "pos", n + "Strike Position", 0, 1, 0.3f, Disp::Percent);
        o.width    = b.F (p + "width", n + "Pickup Width", 0, 1, 0.5f, Disp::Percent);
        o.hard     = b.F (p + "hard", n + "Hardness", 0, 1, 0.5f, Disp::Percent);
        o.texture  = b.F (p + "texture", n + "Texture", 0, 1, 0.15f, Disp::Percent);
        o.force    = b.F (p + "force", n + "Force", 0, 1, 0.7f, Disp::Percent);
        o.couple   = b.F (p + "couple", n + "Coupling", 0, 1, 0, Disp::Percent);
        o.body2    = b.F (p + "body2", n + "Body 2 Tune", -24, 24, 7, Disp::Semitones);
        o.modes    = b.I (p + "modes", n + "Modes", 4, 32, 24);
    }

    b.group = "BODY";
    b.voice = false;
    ix.bodyOn     = b.B ("body_on", "Body On", false);
    ix.bodyType   = b.C ("body_type", "Body Type", PhysicalChoices::bodyTypes(), bodyStrings);
    ix.bodyTune   = b.C ("body_tune", "Body Tuning", PhysicalChoices::bodyTunings(), bodyFollow);
    ix.bodyRoot   = b.C ("body_root", "Body Root", PhysicalChoices::roots(), 0);
    ix.bodyScale  = b.C ("body_scale", "Body Scale", PhysicalChoices::scales(), 1);
    ix.bodyFeed   = b.F ("body_feed", "Body Feed", 0, 1, 0.4f, Disp::Percent);
    ix.bodyDecay  = b.F ("body_decay", "Body Memory", 0.2f, 30.0f, 5.0f, Disp::Seconds, 4.0f);
    ix.bodyBright = b.F ("body_bright", "Body Brightness", 0, 1, 0.5f, Disp::Percent);
    ix.bodyBloom  = b.F ("body_bloom", "Body Bloom", 0, 1, 0.3f, Disp::Percent);
    ix.bodyWidth  = b.F ("body_width", "Body Width", 0, 1, 0.7f, Disp::Percent);
    ix.bodyMix    = b.F ("body_mix", "Body Mix", 0, 1, 0.35f, Disp::Percent);
}

} // namespace planets
