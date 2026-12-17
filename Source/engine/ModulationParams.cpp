#include "ModulationParams.h"
#include "ParamBuilder.h"

namespace planets
{
namespace ModChoices
{
    const juce::StringArray& motionModes() { static const juce::StringArray a { "Loop", "Retrig", "One-shot" }; return a; }

    const juce::StringArray& motionInputs()
    {
        static const juce::StringArray a { "Pad X", "Pad Y", "Mod Wheel", "Pitch Bend", "Aftertouch",
                                           "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Macro 5", "Macro 6", "Macro 7", "Macro 8",
                                           "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "LFO 6", "LFO 7", "LFO 8",
                                           "Orbit 1", "Orbit 2", "Orbit 3", "Orbit 4",
                                           "Chaos X", "Chaos Y", "Follower", "Energy" };
        return a;
    }

    int motionInputSource (int input) noexcept
    {
        if (input <= 0) return -1;
        if (input == 1) return -2;
        if (input == 2) return msModWheel;
        if (input == 3) return msPitchBend;
        if (input == 4) return msAftertouch;
        if (input <= 12) return msMacro1 + (input - 5);
        if (input <= 20) return msLfo1 + (input - 13);
        if (input <= 24) return msOrb1 + (input - 21);
        if (input == 25) return msChaosX;
        if (input == 26) return msChaosY;
        if (input == 27) return msFollow;
        return msEnergy;
    }

    const juce::StringArray& followModes() { static const juce::StringArray a { "Voice", "Mix" }; return a; }

    const juce::StringArray& filterFmSources()
    {
        static const juce::StringArray a { "Off", "Osc A", "Osc B", "Osc C", "Osc D", "Sub", "Noise" };
        return a;
    }
}

void registerModulationParams (ParamBuilder& b, ModulationParamIdx& ix)
{
    // Chaos of the attractor, random-walk and evolving LFO types (ignored by the classic types).
    b.voice = true;
    for (int i = 0; i < kNumLfos; ++i)
    {
        b.group = "LFO " + juce::String (i + 1);
        ix.lfoChaos[(size_t) i] = b.F ("lfo" + juce::String (i + 1) + "_chaos", "LFO " + juce::String (i + 1) + " Chaos",
                                       0, 1, 0.5f, Disp::Percent);
    }

    // Motion lanes are read per voice (Retrig / One-shot play one copy per note).
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        const juce::String p = "mot" + juce::String (k + 1) + "_";
        const juce::String n = "Motion " + juce::String (k + 1) + " ";
        b.group = "MOTION " + juce::String (k + 1);
        auto& l = ix.lane[(size_t) k];
        l.mode   = b.C (p + "mode", n + "Mode", ModChoices::motionModes(), motLoop);
        l.input  = b.C (p + "input", n + "Input", ModChoices::motionInputs(), k == 0 ? 0 : 1);
        l.sync   = b.B (p + "sync", n + "Sync", true);
        l.div    = b.C (p + "div", n + "Length", TempoDiv::names(), k == 0 ? 16 : 15);   // 2 bars / 1 bar
        l.time   = b.F (p + "time", n + "Time", 0.25f, 32.0f, 4.0f, Disp::Seconds, 4.0f);
        l.smooth = b.F (p + "smooth", n + "Smooth", 0, 1, 0.15f, Disp::Percent);
    }

    // The gravity pair: a three-dimensional attractor whose one knob walks from a still point
    // through a clean loop and period doubling into chaos and, at the end, a wandering walk. Global.
    b.voice = false;
    b.group = "CHAOS";
    ix.chaosRate   = b.F ("chaos_rate", "Chaos Rate", 0.01f, 20.0f, 0.3f, Disp::Hz, 1.0f);
    ix.chaosSync   = b.B ("chaos_sync", "Chaos Sync", false);
    ix.chaosDiv    = b.C ("chaos_div", "Chaos Period", TempoDiv::names(), 15);
    ix.chaosAmount = b.F ("chaos_amount", "Chaos Gravity", 0, 1, 0.4f, Disp::Percent);
    ix.chaosSmooth = b.F ("chaos_smooth", "Chaos Smooth", 0, 1, 0.2f, Disp::Percent);

    b.group = "FOLLOWER";
    ix.followMode    = b.C ("follow_mode", "Follower Mode", ModChoices::followModes(), 0);
    ix.followAttack  = b.F ("follow_attack", "Follower Attack", 0.0005f, 0.5f, 0.01f, Disp::Seconds, 0.02f);
    ix.followRelease = b.F ("follow_release", "Follower Release", 0.005f, 4.0f, 0.25f, Disp::Seconds, 0.3f);
    ix.followGain    = b.F ("follow_gain", "Follower Gain", -24.0f, 36.0f, 6.0f, Disp::Db);

    b.group = "ENERGY";
    ix.energyRise  = b.F ("energy_rise", "Energy Per Note", 0, 1, 0.2f, Disp::Percent);
    ix.energyDecay = b.F ("energy_decay", "Energy Decay", 0.1f, 30.0f, 3.0f, Disp::Seconds, 3.0f);

    b.voice = true;
    b.group = "INTERVAL";
    ix.intervalRange = b.I ("interval_range", "Interval Range", 1, 48, 12, Disp::Semitones);

    // Audio-rate filter modulation: an oscillator's own signal sweeps the cutoff sample by sample.
    for (int f = 0; f < kNumFilters; ++f)
    {
        const juce::String p = "filt" + juce::String (f + 1) + "_";
        const juce::String n = "Filter " + juce::String (f + 1) + " ";
        b.group = "FILTER " + juce::String (f + 1);
        ix.filtFmSrc[(size_t) f] = b.C (p + "fm_src", n + "FM Source", ModChoices::filterFmSources(), 0);
        ix.filtFmAmt[(size_t) f] = b.F (p + "fm_amt", n + "FM Amount", 0, 1, 0, Disp::Percent);
    }
}

} // namespace planets
