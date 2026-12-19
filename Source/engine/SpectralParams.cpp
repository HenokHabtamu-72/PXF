#include "ParamBuilder.h"
#include "Wavetables.h"

namespace planets
{
namespace SpectralChoices
{
    const juce::StringArray& systems()
    {
        static const juce::StringArray a { "Lorenz", "Rossler", "Chua", "Duffing", "Pendulum", "Logistic" };
        return a;
    }
    const juce::StringArray& arrange()
    {
        static const juce::StringArray a { "Spread", "Mirror", "Shuffle", "Sort" };
        return a;
    }
}

void registerSpectralParams (ParamBuilder& b, SpectralParamIdx& ix)
{
    const auto savedGroup = b.group;
    const bool savedVoice = b.voice;
    b.voice = true;

    const char* letters[] = { "A", "B", "C", "D" };
    for (int i = 0; i < kNumOsc; ++i)
    {
        const juce::String p = juce::String ("osc") + letters[i] + "_";
        const juce::String n = juce::String ("Osc ") + letters[i] + " ";
        b.group = juce::String ("OSC ") + letters[i];
        auto& o = ix.osc[(size_t) i];

        // ---- Chaos engine ----
        o.chSystem   = b.C (p + "ch_system", n + "Chaos System", SpectralChoices::systems(), 1);
        o.chOrder    = b.F (p + "ch_order", n + "Chaos", 0, 1, 0.3f, Disp::Percent);
        o.chCouple   = b.F (p + "ch_couple", n + "Chaos Coupling", 0, 1, 0.15f, Disp::Percent);
        o.chRatio    = b.F (p + "ch_ratio", n + "Chaos Twin Detune", -12, 12, 0.07f, Disp::Semitones);
        o.chFeedback = b.F (p + "ch_feedback", n + "Chaos Feedback", -1, 1, 0, Disp::Bipolar);
        o.chDrive    = b.F (p + "ch_drive", n + "Chaos Drive", 0, 1, 0.2f, Disp::Percent);
        o.chNoise    = b.F (p + "ch_noise", n + "Chaos Noise", 0, 1, 0, Disp::Percent);
        o.chProj     = b.F (p + "ch_proj", n + "Chaos Projection", 0, 1, 0, Disp::Percent);
        o.chForce    = b.F (p + "ch_force", n + "Chaos Force", 0, 1, 0, Disp::Percent);

        // ---- Spectral engine ----
        o.spPartials = b.I (p + "sp_partials", n + "Spectral Partials", 1, kMaxPartials, 48);
        o.spStretch  = b.F (p + "sp_stretch", n + "Spectral Stretch", -1, 1, 0, Disp::Bipolar);
        o.spShift    = b.F (p + "sp_shift", n + "Spectral Shift", -1, 1, 0, Disp::Bipolar);
        o.spOddEven  = b.F (p + "sp_oddeven", n + "Spectral Odd / Even", -1, 1, 0, Disp::Bipolar);
        o.spTilt     = b.F (p + "sp_tilt", n + "Partial Tilt", -1, 1, 0, Disp::Bipolar);
        o.spNoise    = b.F (p + "sp_noise", n + "Spectral Noise", -1, 1, 0, Disp::Bipolar);
        o.spFormant  = b.F (p + "sp_formant", n + "Formant Lock", 0, 1, 0, Disp::Percent);
        o.spFShift   = b.F (p + "sp_fshift", n + "Formant Shift", -2, 2, 0, Disp::Octaves);
        o.spArrange  = b.C (p + "sp_arrange", n + "Partial Arrangement", SpectralChoices::arrange(), 0);
        o.spArrAmt   = b.F (p + "sp_arr_amt", n + "Arrangement Amount", 0, 1, 0, Disp::Percent);
        o.spScan     = b.F (p + "sp_scan", n + "Spectral Scan", -1, 1, 0, Disp::Bipolar);
        o.spTWarp    = b.F (p + "sp_twarp", n + "Time Warp", -1, 1, 0, Disp::Bipolar);
        o.spDecay    = b.F (p + "sp_decay", n + "Spectral Decay", -1, 1, 0, Disp::Bipolar);
        o.spFreeze   = b.B (p + "sp_freeze", n + "Spectral Freeze", false);
        o.spMorph    = b.F (p + "sp_morph", n + "Timbre Morph", 0, 1, 0, Disp::Percent);
        o.spBTable   = b.C (p + "sp_btable", n + "Morph Target", WavetableBank::tableNames(), 15);
        o.spBPos     = b.F (p + "sp_bpos", n + "Morph Target Position", 0, 1, 0.5f, Disp::Percent);
    }

    for (int i = 0; i < kNumOsc; ++i)
    {
        b.group = juce::String ("OSC ") + letters[i];
        ix.osc[(size_t) i].spAttack = b.F (juce::String ("osc") + letters[i] + "_sp_attack",
                                            b.group + " Transients", -1, 1, 0, Disp::Bipolar);
    }
    for (int i = 0; i < kNumOsc; ++i)
    {
        b.group = juce::String ("OSC ") + letters[i];
        ix.osc[(size_t) i].spSeed = b.I (juce::String ("osc") + letters[i] + "_sp_seed",
                                         juce::String ("Osc ") + letters[i] + " Shuffle Seed", 1, 999, 1);
    }
    b.group = savedGroup;
    b.voice = savedVoice;
}

} // namespace planets
