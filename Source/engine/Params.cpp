#include "Params.h"
#include "Wavetables.h"
#include "Granular.h"

namespace planets
{
// ------------------------------------------------------------------------------------------
// Choice lists
// ------------------------------------------------------------------------------------------
namespace Choices
{
    const juce::StringArray& engines()      { static const juce::StringArray a { "Wavetable", "Analog", "FM", "Additive", "Granular" }; return a; }
    const juce::StringArray& warps()
    {
        static const juce::StringArray a { "Off", "Sync", "Sync Window", "Bend +", "Bend -", "PWM", "Asym", "Phase Dist",
                                           "Mirror", "Squeeze", "Flip", "Quantize", "Fold", "Drive", "Rectify",
                                           "FM", "AM", "RM" };
        return a;
    }
    const juce::StringArray& warpSources()  { static const juce::StringArray a { "Osc A", "Osc B", "Osc C", "Osc D", "Sub", "Noise", "Self" }; return a; }
    const juce::StringArray& unisonModes()  { static const juce::StringArray a { "Linear", "Super", "Octaves", "Fifths", "Oct + 5th", "Major", "Minor", "Sus4", "Random" }; return a; }
    const juce::StringArray& routes()       { static const juce::StringArray a { "Filter 1", "Filter 2", "Filter 3", "Direct" }; return a; }
    const juce::StringArray& fmWaves()      { static const juce::StringArray a { "Sine", "Triangle", "Saw", "Square", "Table" }; return a; }
    const juce::StringArray& subShapes()    { static const juce::StringArray a { "Sine", "Triangle", "Saw", "Square", "Pulse" }; return a; }
    const juce::StringArray& noiseTypes()   { static const juce::StringArray a { "White", "Pink", "Brown", "Crackle", "Digital", "Vinyl", "Wind", "Tonal" }; return a; }
    const juce::StringArray& filterTypes()
    {
        static const juce::StringArray a { "LP 12", "LP 24", "Ladder", "Diode", "MS-20 LP", "HP 12", "HP 24", "MS-20 HP",
                                           "BP 12", "BP 24", "Notch", "Peak", "All-Pass", "Formant", "Comb +", "Comb -",
                                           "Phaser", "Dual Peak", "Morph" };
        return a;
    }
    const juce::StringArray& lfoTypes()     { static const juce::StringArray a { "Shape", "S&H", "Smooth Random", "Drift" }; return a; }
    const juce::StringArray& lfoModes()     { static const juce::StringArray a { "Free", "Retrig", "Envelope" }; return a; }
    const juce::StringArray& orbitOutputs() { static const juce::StringArray a { "X", "Y", "Distance", "Speed", "Eclipse", "Depth" }; return a; }
    const juce::StringArray& orbitLocks()   { static const juce::StringArray a { "Free", "Laplace 1:2:4:8", "Harmonic 1:2:3:4", "Fifths 2:3:4:6", "Golden" }; return a; }
    const juce::StringArray& arpModes()     { static const juce::StringArray a { "Up", "Down", "Up/Down", "Down/Up", "Random", "As Played", "Chord" }; return a; }
    const juce::StringArray& driveTypes()
    {
        static const juce::StringArray a { "Tube", "Soft", "Hard", "Diode", "Fold", "Sine Fold", "Rectify", "Bitcrush",
                                           "Downsample", "Fuzz", "Tape", "Asym" };
        return a;
    }
    const juce::StringArray& delayModes()   { static const juce::StringArray a { "Stereo", "Ping-Pong", "Tape" }; return a; }
    const juce::StringArray& reverbModes()  { static const juce::StringArray a { "Plate", "Hall", "Space", "Room" }; return a; }
    const juce::StringArray& gatePatterns()
    {
        static const juce::StringArray a { "Straight", "Offbeat", "Trance 1", "Trance 2", "Trance 3", "Stutter", "Gallop",
                                           "Triplet", "Syncopate", "Half Time", "Pulse 3", "Broken", "Ramp", "Morse",
                                           "Euclid 5", "Euclid 7" };
        return a;
    }
}

const juce::StringArray& ParamRegistry::fxNames()
{
    static const juce::StringArray a { "DRIVE", "RINGS", "FILTER", "CHORUS", "FLANGER", "PHASER", "DIMENSION", "DELAY",
                                       "REDSHIFT", "NEBULA", "ATMOS", "COMP", "OTT", "EQ", "LO-FI", "SHIFT", "GATE", "UTILITY" };
    return a;
}

const juce::StringArray& ParamRegistry::fxIds()
{
    static const juce::StringArray a { "drive", "rings", "filter", "chorus", "flanger", "phaser", "dimension", "delay",
                                       "redshift", "nebula", "atmos", "comp", "ott", "eq", "lofi", "shift", "gate", "utility" };
    return a;
}

const juce::StringArray& ParamRegistry::modSourceNames()
{
    static const juce::StringArray a { "None", "Env 1", "Env 2", "Env 3", "Env 4",
                                       "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "LFO 6", "LFO 7", "LFO 8",
                                       "Orbit 1", "Orbit 2", "Orbit 3", "Orbit 4",
                                       "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Macro 5", "Macro 6", "Macro 7", "Macro 8",
                                       "Velocity", "Note", "Mod Wheel", "Pitch Bend", "Aftertouch", "Random", "Gate", "Constant" };
    return a;
}

const juce::StringArray& ParamRegistry::modSourceShortNames()
{
    static const juce::StringArray a { "-", "ENV1", "ENV2", "ENV3", "ENV4",
                                       "LFO1", "LFO2", "LFO3", "LFO4", "LFO5", "LFO6", "LFO7", "LFO8",
                                       "ORB1", "ORB2", "ORB3", "ORB4",
                                       "M1", "M2", "M3", "M4", "M5", "M6", "M7", "M8",
                                       "VEL", "NOTE", "MW", "PB", "AT", "RND", "GATE", "ONE" };
    return a;
}

// ------------------------------------------------------------------------------------------
// Value formatting
// ------------------------------------------------------------------------------------------
juce::String ParamDef::format (float v, int) const
{
    switch (disp)
    {
        case Disp::Choice:   return choices[juce::jlimit (0, choices.size() - 1, juce::roundToInt (v))];
        case Disp::Bool:     return v >= 0.5f ? "On" : "Off";
        case Disp::Percent:  return juce::String (juce::roundToInt (v * 100.0f)) + "%";
        case Disp::Bipolar:  { const int p = juce::roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + juce::String (p) + "%"; }
        case Disp::Hz:
            if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
            if (v >= 100.0f)  return juce::String (juce::roundToInt (v)) + " Hz";
            if (v >= 10.0f)   return juce::String (v, 1) + " Hz";
            return juce::String (v, 2) + " Hz";
        case Disp::Seconds:
            if (v < 0.001f)   return "0 ms";
            if (v < 0.1f)     return juce::String (v * 1000.0f, 1) + " ms";
            if (v < 1.0f)     return juce::String (juce::roundToInt (v * 1000.0f)) + " ms";
            return juce::String (v, 2) + " s";
        case Disp::Ms:       return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms";
        case Disp::Db:       return v <= minV + 0.01f && minV <= -47.0f ? juce::String ("-inf dB") : juce::String (v, 1) + " dB";
        case Disp::Semitones:
        {
            const bool whole = std::abs (v - std::round (v)) < 0.005f;
            const juce::String s = whole ? juce::String (juce::roundToInt (v)) : juce::String (v, 2);
            return (v > 0.0f ? "+" : "") + s + " st";
        }
        case Disp::Cents:    { const int c = juce::roundToInt (v); return (c > 0 ? "+" : "") + juce::String (c) + " ct"; }
        case Disp::Ratio:    return juce::String (v, v < 10.0f ? 3 : 2) + "x";
        case Disp::Pan:
        {
            const int p = juce::roundToInt (v * 100.0f);
            if (p == 0) return "C";
            return (p < 0 ? "L" : "R") + juce::String (std::abs (p));
        }
        case Disp::Int:      return juce::String (juce::roundToInt (v));
        case Disp::Octaves:  return juce::String (v, 2) + " oct";
        case Disp::Degrees:  return juce::String (juce::roundToInt (v * 360.0f)) + " deg";
        case Disp::Gain:     return juce::String (gainToDb (v), 1) + " dB";
        case Disp::Plain:    break;
    }
    return juce::String (v, 2);
}

// ------------------------------------------------------------------------------------------
// Registry construction
// ------------------------------------------------------------------------------------------
struct ParamBuilder
{
    ParamRegistry& r;
    juce::String group;
    bool voice = true;

    int add (ParamDef d)
    {
        d.group = group;
        d.voiceLevel = voice;
        jassert (r.byId.find (d.id.toStdString()) == r.byId.end());
        const int index = (int) r.defs.size();
        r.byId[d.id.toStdString()] = index;
        r.defs.push_back (std::move (d));
        return index;
    }

    static float skewFor (float minV, float maxV, float centre)
    {
        if (centre <= minV || centre >= maxV) return 1.0f;
        return (float) (std::log (0.5) / std::log ((centre - minV) / (maxV - minV)));
    }

    int F (const juce::String& id, const juce::String& name, float mn, float mx, float df, Disp disp, float centre = -1.0e9f, bool mod = true)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Float;
        d.minV = mn; d.maxV = mx; d.defV = df; d.disp = disp; d.modulatable = mod;
        d.skew = centre > -1.0e8f ? skewFor (mn, mx, centre) : 1.0f;
        return add (d);
    }

    int C (const juce::String& id, const juce::String& name, const juce::StringArray& choices, int df)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Choice;
        d.choices = choices; d.minV = 0; d.maxV = (float) (choices.size() - 1); d.defV = (float) df;
        d.disp = Disp::Choice;
        return add (d);
    }

    int B (const juce::String& id, const juce::String& name, bool df)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Bool;
        d.minV = 0; d.maxV = 1; d.defV = df ? 1.0f : 0.0f; d.disp = Disp::Bool;
        return add (d);
    }

    int I (const juce::String& id, const juce::String& name, int mn, int mx, int df, Disp disp = Disp::Int)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Int;
        d.minV = (float) mn; d.maxV = (float) mx; d.defV = (float) df; d.disp = disp;
        return add (d);
    }
};

ParamRegistry::ParamRegistry()
{
    defs.reserve (600);
    ParamBuilder b { *this };
    auto& ix = indices;

    // ---------------- Oscillators ----------------
    const char* letters[] = { "A", "B", "C", "D" };
    for (int i = 0; i < kNumOsc; ++i)
    {
        const juce::String p = juce::String ("osc") + letters[i] + "_";
        const juce::String n = juce::String ("Osc ") + letters[i] + " ";
        b.group = juce::String ("OSC ") + letters[i];
        b.voice = true;
        auto& o = ix.osc[(size_t) i];

        o.on        = b.B (p + "on", n + "On", i == 0);
        o.engine    = b.C (p + "engine", n + "Engine", Choices::engines(), 0);
        o.table     = b.C (p + "table", n + "Wavetable", WavetableBank::tableNames(), 0);
        o.pos       = b.F (p + "pos", n + "WT Position", 0, 1, 0.667f, Disp::Percent);
        o.warp1     = b.C (p + "warp1", n + "Warp 1", Choices::warps(), 0);
        o.warp1Amt  = b.F (p + "warp1_amt", n + "Warp 1 Amount", 0, 1, 0, Disp::Percent);
        o.warp2     = b.C (p + "warp2", n + "Warp 2", Choices::warps(), 0);
        o.warp2Amt  = b.F (p + "warp2_amt", n + "Warp 2 Amount", 0, 1, 0, Disp::Percent);
        o.modSrc    = b.C (p + "mod_src", n + "Warp Source", Choices::warpSources(), (i + 1) % 4);
        o.level     = b.F (p + "level", n + "Level", 0, 1, 0.75f, Disp::Percent);
        o.pan       = b.F (p + "pan", n + "Pan", -1, 1, 0, Disp::Pan);
        o.oct       = b.I (p + "oct", n + "Octave", -4, 4, 0);
        o.semi      = b.I (p + "semi", n + "Semitone", -24, 24, 0, Disp::Semitones);
        o.fine      = b.F (p + "fine", n + "Fine", -100, 100, 0, Disp::Cents);
        o.coarse    = b.F (p + "coarse", n + "Pitch", -48, 48, 0, Disp::Semitones);
        o.phase     = b.F (p + "phase", n + "Phase", 0, 1, 0, Disp::Degrees);
        o.phaseRand = b.F (p + "phase_rand", n + "Phase Random", 0, 1, 1, Disp::Percent);
        o.retrig    = b.B (p + "retrig", n + "Retrigger", true);
        o.uni       = b.I (p + "uni", n + "Unison", 1, kMaxUnison, 1);
        o.detune    = b.F (p + "detune", n + "Detune", 0, 1, 0.22f, Disp::Percent);
        o.blend     = b.F (p + "blend", n + "Blend", 0, 1, 0.75f, Disp::Percent);
        o.width     = b.F (p + "width", n + "Stereo Width", 0, 1, 0.8f, Disp::Percent);
        o.uniMode   = b.C (p + "uni_mode", n + "Unison Mode", Choices::unisonModes(), 0);
        o.route     = b.C (p + "route", n + "Route", Choices::routes(), 0);
        o.drift     = b.F (p + "drift", n + "Drift", 0, 1, 0, Disp::Percent);
        o.anShape   = b.F (p + "an_shape", n + "Analog Shape", 0, 1, 0.667f, Disp::Percent);
        o.anPw      = b.F (p + "an_pw", n + "Pulse Width", 0, 1, 0, Disp::Percent);
        o.fmRatio   = b.F (p + "fm_ratio", n + "FM Ratio", 0.25f, 16.0f, 1.0f, Disp::Ratio, 2.0f);
        o.fmIndex   = b.F (p + "fm_index", n + "FM Index", 0, 1, 0.3f, Disp::Percent);
        o.fmFb      = b.F (p + "fm_fb", n + "FM Feedback", 0, 1, 0, Disp::Percent);
        o.fmWave    = b.C (p + "fm_wave", n + "FM Mod Wave", Choices::fmWaves(), 0);
        o.addPartials = b.I (p + "add_partials", n + "Partials", 1, kMaxPartials, 32);
        o.addTilt   = b.F (p + "add_tilt", n + "Spectral Tilt", -1, 1, 0, Disp::Bipolar);
        o.addOddEven= b.F (p + "add_oddeven", n + "Odd / Even", -1, 1, 0, Disp::Bipolar);
        o.addStretch= b.F (p + "add_stretch", n + "Stretch", -1, 1, 0, Disp::Bipolar);
        o.addFormant= b.F (p + "add_formant", n + "Formant", 0, 1, 0.5f, Disp::Percent);
        o.addFWidth = b.F (p + "add_fwidth", n + "Formant Width", 0, 1, 0.5f, Disp::Percent);
        o.addFAmt   = b.F (p + "add_famt", n + "Formant Amount", 0, 1, 0, Disp::Percent);
        o.addComb   = b.F (p + "add_comb", n + "Comb", 0, 1, 0, Disp::Percent);
        o.addCombF  = b.F (p + "add_combf", n + "Comb Spacing", 0, 1, 0.3f, Disp::Percent);
        o.addShimmer= b.F (p + "add_shimmer", n + "Shimmer", 0, 1, 0, Disp::Percent);
        o.grSrc     = b.C (p + "gr_src", n + "Grain Source", GrainSourceBank::sourceNames(), 1);
        o.grPos     = b.F (p + "gr_pos", n + "Grain Position", 0, 1, 0.3f, Disp::Percent);
        o.grSize    = b.F (p + "gr_size", n + "Grain Size", 0.005f, 0.5f, 0.08f, Disp::Seconds, 0.08f);
        o.grDensity = b.F (p + "gr_density", n + "Grain Density", 1, 100, 20, Disp::Plain, 15.0f);
        o.grSpray   = b.F (p + "gr_spray", n + "Grain Spray", 0, 1, 0.1f, Disp::Percent);
        o.grScan    = b.F (p + "gr_scan", n + "Grain Scan", -1, 1, 0, Disp::Bipolar);
        o.grPitchRand = b.F (p + "gr_pitch_rand", n + "Grain Pitch Random", 0, 12, 0, Disp::Semitones);
        o.grShape   = b.F (p + "gr_shape", n + "Grain Shape", 0, 1, 0.3f, Disp::Percent);
        o.grReverse = b.F (p + "gr_reverse", n + "Grain Reverse", 0, 1, 0, Disp::Percent);
        o.grStereo  = b.F (p + "gr_stereo", n + "Grain Stereo", 0, 1, 0.5f, Disp::Percent);
    }

    // ---------------- Sub + Noise ----------------
    b.group = "SUB"; b.voice = true;
    ix.sub.on    = b.B ("sub_on", "Sub On", false);
    ix.sub.shape = b.C ("sub_shape", "Sub Shape", Choices::subShapes(), 0);
    ix.sub.oct   = b.C ("sub_oct", "Sub Octave", juce::StringArray { "-2", "-1", "0" }, 1);
    ix.sub.level = b.F ("sub_level", "Sub Level", 0, 1, 0.6f, Disp::Percent);
    ix.sub.pan   = b.F ("sub_pan", "Sub Pan", -1, 1, 0, Disp::Pan);
    ix.sub.route = b.C ("sub_route", "Sub Route", Choices::routes(), 3);

    b.group = "NOISE";
    ix.noise.on    = b.B ("noise_on", "Noise On", false);
    ix.noise.type  = b.C ("noise_type", "Noise Type", Choices::noiseTypes(), 0);
    ix.noise.level = b.F ("noise_level", "Noise Level", 0, 1, 0.3f, Disp::Percent);
    ix.noise.pan   = b.F ("noise_pan", "Noise Pan", -1, 1, 0, Disp::Pan);
    ix.noise.color = b.F ("noise_color", "Noise Color", -1, 1, 0, Disp::Bipolar);
    ix.noise.track = b.F ("noise_track", "Noise Key Track", 0, 1, 0, Disp::Percent);
    ix.noise.route = b.C ("noise_route", "Noise Route", Choices::routes(), 0);

    // ---------------- Filters ----------------
    for (int i = 0; i < kNumFilters; ++i)
    {
        const juce::String p = "filt" + juce::String (i + 1) + "_";
        const juce::String n = "Filter " + juce::String (i + 1) + " ";
        b.group = "FILTER " + juce::String (i + 1);
        auto& f = ix.filt[(size_t) i];
        const int defType = i == 0 ? 1 : (i == 1 ? 5 : 8);
        f.on     = b.B (p + "on", n + "On", false);
        f.type   = b.C (p + "type", n + "Type", Choices::filterTypes(), defType);
        f.cutoff = b.F (p + "cutoff", n + "Cutoff", 20.0f, 20000.0f, i == 1 ? 200.0f : 1200.0f, Disp::Hz, 1000.0f);
        f.res    = b.F (p + "res", n + "Resonance", 0, 1, 0.1f, Disp::Percent);
        f.drive  = b.F (p + "drive", n + "Drive", 0, 1, 0, Disp::Percent);
        f.aux    = b.F (p + "aux", n + "Morph", 0, 1, 0.5f, Disp::Percent);
        f.key    = b.F (p + "key", n + "Key Track", 0, 1, 0, Disp::Percent);
        f.mix    = b.F (p + "mix", n + "Mix", 0, 1, 1, Disp::Percent);
        f.stereo = b.F (p + "stereo", n + "Stereo", -1, 1, 0, Disp::Bipolar);
        f.gain   = b.F (p + "gain", n + "Gain", -24, 24, 0, Disp::Db);
    }

    // ---------------- Envelopes ----------------
    for (int i = 0; i < kNumEnvs; ++i)
    {
        const juce::String p = "env" + juce::String (i + 1) + "_";
        const juce::String n = "Env " + juce::String (i + 1) + " ";
        b.group = "ENV " + juce::String (i + 1);
        auto& e = ix.env[(size_t) i];
        e.delay   = b.F (p + "delay", n + "Delay", 0, 10, 0, Disp::Seconds, 0.5f);
        e.attack  = b.F (p + "attack", n + "Attack", 0, 20, i == 0 ? 0.002f : 0.01f, Disp::Seconds, 0.5f);
        e.hold    = b.F (p + "hold", n + "Hold", 0, 10, 0, Disp::Seconds, 0.5f);
        e.decay   = b.F (p + "decay", n + "Decay", 0, 30, 0.8f, Disp::Seconds, 1.0f);
        e.sustain = b.F (p + "sustain", n + "Sustain", 0, 1, i == 0 ? 0.8f : 0.5f, Disp::Percent);
        e.release = b.F (p + "release", n + "Release", 0, 30, i == 0 ? 0.15f : 0.5f, Disp::Seconds, 1.0f);
        e.aCurve  = b.F (p + "acurve", n + "Attack Curve", -1, 1, 0.3f, Disp::Bipolar);
        e.dCurve  = b.F (p + "dcurve", n + "Decay Curve", -1, 1, 0.6f, Disp::Bipolar);
        e.rCurve  = b.F (p + "rcurve", n + "Release Curve", -1, 1, 0.6f, Disp::Bipolar);
    }

    // ---------------- LFOs ----------------
    for (int i = 0; i < kNumLfos; ++i)
    {
        const juce::String p = "lfo" + juce::String (i + 1) + "_";
        const juce::String n = "LFO " + juce::String (i + 1) + " ";
        b.group = "LFO " + juce::String (i + 1);
        auto& l = ix.lfo[(size_t) i];
        l.type   = b.C (p + "type", n + "Type", Choices::lfoTypes(), 0);
        l.rate   = b.F (p + "rate", n + "Rate", 0.01f, 50.0f, 2.0f, Disp::Hz, 2.0f);
        l.sync   = b.B (p + "sync", n + "Sync", true);
        l.div    = b.C (p + "div", n + "Division", TempoDiv::names(), 10);
        l.mode   = b.C (p + "mode", n + "Mode", Choices::lfoModes(), 1);
        l.phase  = b.F (p + "phase", n + "Phase", 0, 1, 0, Disp::Degrees);
        l.delay  = b.F (p + "delay", n + "Delay", 0, 10, 0, Disp::Seconds, 1.0f);
        l.rise   = b.F (p + "rise", n + "Rise", 0, 10, 0, Disp::Seconds, 1.0f);
        l.smooth = b.F (p + "smooth", n + "Smooth", 0, 1, 0, Disp::Percent);
    }

    // ---------------- Orbits ----------------
    b.voice = false;
    for (int i = 0; i < kNumOrbits; ++i)
    {
        const juce::String p = "orb" + juce::String (i + 1) + "_";
        const juce::String n = "Orbit " + juce::String (i + 1) + " ";
        b.group = "ORBIT " + juce::String (i + 1);
        auto& o = ix.orbit[(size_t) i];
        const int divs[] = { 15, 16, 18, 20 };
        const int outs[] = { 0, 2, 3, 4 };
        o.rate  = b.F (p + "rate", n + "Rate", 0.01f, 10.0f, 0.25f, Disp::Hz, 0.5f);
        o.sync  = b.B (p + "sync", n + "Sync", true);
        o.div   = b.C (p + "div", n + "Period", TempoDiv::names(), divs[i]);
        o.ecc   = b.F (p + "ecc", n + "Eccentricity", 0, 0.95f, 0.15f + 0.2f * (float) i, Disp::Percent);
        o.tilt  = b.F (p + "tilt", n + "Tilt", 0, 1, 0.1f + 0.15f * (float) i, Disp::Percent);
        o.phase = b.F (p + "phase", n + "Phase", 0, 1, 0.25f * (float) i, Disp::Degrees);
        o.out   = b.C (p + "out", n + "Output", Choices::orbitOutputs(), outs[i]);
        o.size  = b.F (p + "size", n + "Planet Size", 0.05f, 0.6f, 0.25f, Disp::Percent);
    }

    // ---------------- Macros ----------------
    b.group = "MACROS";
    for (int i = 0; i < kNumMacros; ++i)
        ix.macro[(size_t) i] = b.F ("macro" + juce::String (i + 1), "Macro " + juce::String (i + 1), 0, 1, 0, Disp::Percent);

    // ---------------- Global ----------------
    b.group = "GLOBAL";
    auto& g = ix.g;
    g.master     = b.F ("master", "Master Volume", -48.0f, 6.0f, -3.0f, Disp::Db);
    g.poly       = b.I ("poly", "Polyphony", 1, kMaxVoices, 16);
    g.mono       = b.B ("mono", "Mono", false);
    g.legato     = b.B ("legato", "Legato", false);
    g.glide      = b.F ("glide", "Glide", 0, 5, 0, Disp::Seconds, 0.3f);
    g.glideMode  = b.C ("glide_mode", "Glide Mode", juce::StringArray { "Always", "Legato" }, 0);
    g.pbUp       = b.I ("pb_up", "Bend Up", 0, 24, 2, Disp::Semitones);
    g.pbDown     = b.I ("pb_down", "Bend Down", 0, 24, 2, Disp::Semitones);
    g.velSens    = b.F ("vel_sens", "Velocity Sensitivity", 0, 1, 0.5f, Disp::Percent);
    g.analog     = b.F ("analog", "Analog", 0, 1, 0.1f, Disp::Percent);
    g.tune       = b.F ("tune", "Master Tune", -100, 100, 0, Disp::Cents);
    g.filterMode = b.C ("filter_mode", "Filter Routing", juce::StringArray { "Parallel", "Serial" }, 0);
    g.orbitGravity = b.F ("orb_gravity", "Gravity", 0.25f, 4.0f, 1.0f, Disp::Ratio, 1.0f);
    g.orbitLock  = b.C ("orb_lock", "Orbit Resonance", Choices::orbitLocks(), 0);
    g.limiter    = b.B ("limiter", "Safety Limiter", true);

    b.group = "ARP";
    g.arpOn    = b.B ("arp_on", "Arp On", false);
    g.arpMode  = b.C ("arp_mode", "Arp Mode", Choices::arpModes(), 0);
    g.arpOct   = b.I ("arp_oct", "Arp Octaves", 1, 4, 1);
    g.arpRate  = b.C ("arp_rate", "Arp Rate", TempoDiv::names(), 4);
    g.arpGate  = b.F ("arp_gate", "Arp Gate", 0.05f, 1.0f, 0.6f, Disp::Percent);
    g.arpSwing = b.F ("arp_swing", "Arp Swing", 0, 0.75f, 0, Disp::Percent);
    g.arpHold  = b.B ("arp_hold", "Arp Hold", false);
    g.arpVel   = b.C ("arp_vel", "Arp Velocity", juce::StringArray { "As Played", "Fixed", "Accent" }, 0);

    // ---------------- FX ----------------
    const auto& ids = fxIds();
    const auto& names = fxNames();
    for (int f = 0; f < kNumFx; ++f)
    {
        const juce::String p = "fx_" + ids[f] + "_";
        const juce::String n = names[f].substring (0, 1) + names[f].substring (1).toLowerCase() + " ";
        b.group = "FX " + names[f];
        auto& x = ix.fx[(size_t) f];
        x.on = b.B (p + "on", n + "On", false);
        int k = 0;
        auto P = [&] (int index) { x.p[(size_t) k++] = index; };

        switch (f)
        {
            case fxDrive:
                P (b.C (p + "type", n + "Type", Choices::driveTypes(), 0));
                P (b.F (p + "amount", n + "Amount", 0, 1, 0.4f, Disp::Percent));
                P (b.F (p + "tone", n + "Tone", -1, 1, 0, Disp::Bipolar));
                P (b.F (p + "bias", n + "Bias", -1, 1, 0, Disp::Bipolar));
                P (b.F (p + "out", n + "Output", -24, 12, 0, Disp::Db));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 1, Disp::Percent);
                break;
            case fxRings:
                P (b.F (p + "tune", n + "Tune", -24, 24, 0, Disp::Semitones));
                P (b.F (p + "decay", n + "Decay", 0, 1, 0.6f, Disp::Percent));
                P (b.F (p + "bright", n + "Brightness", 0, 1, 0.6f, Disp::Percent));
                P (b.F (p + "struct", n + "Structure", 0, 1, 0.3f, Disp::Percent));
                P (b.C (p + "track", n + "Tracking", juce::StringArray { "Notes", "Fixed" }, 0));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.4f, Disp::Percent);
                break;
            case fxFilter:
                P (b.C (p + "type", n + "Type", Choices::filterTypes(), 0));
                P (b.F (p + "cutoff", n + "Cutoff", 20, 20000, 2000, Disp::Hz, 1000.0f));
                P (b.F (p + "res", n + "Resonance", 0, 1, 0.2f, Disp::Percent));
                P (b.F (p + "drive", n + "Drive", 0, 1, 0, Disp::Percent));
                P (b.F (p + "aux", n + "Morph", 0, 1, 0.5f, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 1, Disp::Percent);
                break;
            case fxChorus:
                P (b.F (p + "rate", n + "Rate", 0.01f, 10, 0.8f, Disp::Hz, 1.0f));
                P (b.F (p + "depth", n + "Depth", 0, 1, 0.4f, Disp::Percent));
                P (b.F (p + "delay", n + "Delay", 1, 40, 12, Disp::Ms));
                P (b.F (p + "feedback", n + "Feedback", 0, 0.95f, 0.1f, Disp::Percent));
                P (b.F (p + "width", n + "Width", 0, 1, 1, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.4f, Disp::Percent);
                break;
            case fxFlanger:
                P (b.F (p + "rate", n + "Rate", 0.01f, 10, 0.2f, Disp::Hz, 1.0f));
                P (b.F (p + "depth", n + "Depth", 0, 1, 0.6f, Disp::Percent));
                P (b.F (p + "feedback", n + "Feedback", -0.95f, 0.95f, 0.5f, Disp::Bipolar));
                P (b.F (p + "delay", n + "Delay", 0.5f, 10, 2, Disp::Ms));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.5f, Disp::Percent);
                break;
            case fxPhaser:
                P (b.F (p + "rate", n + "Rate", 0.01f, 10, 0.3f, Disp::Hz, 1.0f));
                P (b.F (p + "depth", n + "Depth", 0, 1, 0.7f, Disp::Percent));
                P (b.F (p + "feedback", n + "Feedback", -0.95f, 0.95f, 0.5f, Disp::Bipolar));
                P (b.I (p + "stages", n + "Stages", 2, 12, 6));
                P (b.F (p + "center", n + "Center", 100, 8000, 800, Disp::Hz, 800.0f));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.5f, Disp::Percent);
                break;
            case fxDimension:
                P (b.F (p + "size", n + "Size", 0, 1, 0.5f, Disp::Percent));
                P (b.F (p + "rate", n + "Rate", 0.05f, 5, 0.5f, Disp::Hz, 0.7f));
                P (b.F (p + "detune", n + "Detune", 0, 1, 0.3f, Disp::Percent));
                P (b.F (p + "width", n + "Width", 0, 1, 1, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.5f, Disp::Percent);
                break;
            case fxDelay:
                P (b.C (p + "mode", n + "Mode", Choices::delayModes(), 1));
                P (b.B (p + "sync", n + "Sync", true));
                P (b.C (p + "div", n + "Division", TempoDiv::names(), 8));
                P (b.F (p + "time", n + "Time", 1, 2000, 375, Disp::Ms, 300.0f));
                P (b.F (p + "feedback", n + "Feedback", 0, 1, 0.4f, Disp::Percent));
                P (b.F (p + "lp", n + "High Cut", 200, 20000, 8000, Disp::Hz, 3000.0f));
                P (b.F (p + "hp", n + "Low Cut", 20, 2000, 120, Disp::Hz, 200.0f));
                P (b.F (p + "wow", n + "Wow", 0, 1, 0, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.25f, Disp::Percent);
                break;
            case fxRedshift:
                P (b.B (p + "sync", n + "Sync", true));
                P (b.C (p + "div", n + "Division", TempoDiv::names(), 10));
                P (b.F (p + "time", n + "Time", 10, 2000, 400, Disp::Ms, 300.0f));
                P (b.F (p + "shift", n + "Shift", -12, 12, -5, Disp::Semitones));
                P (b.F (p + "feedback", n + "Feedback", 0, 0.98f, 0.6f, Disp::Percent));
                P (b.F (p + "diffuse", n + "Diffusion", 0, 1, 0.3f, Disp::Percent));
                P (b.F (p + "tone", n + "Tone", 200, 20000, 6000, Disp::Hz, 3000.0f));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.3f, Disp::Percent);
                break;
            case fxNebula:
                P (b.F (p + "size", n + "Grain Size", 0.01f, 0.5f, 0.12f, Disp::Seconds, 0.1f));
                P (b.F (p + "density", n + "Density", 1, 60, 20, Disp::Plain, 15.0f));
                P (b.F (p + "spray", n + "Spray", 0, 1, 0.5f, Disp::Percent));
                P (b.F (p + "pitch", n + "Pitch", -24, 24, 0, Disp::Semitones));
                P (b.F (p + "pitch_rand", n + "Pitch Random", 0, 12, 0, Disp::Semitones));
                P (b.F (p + "feedback", n + "Feedback", 0, 0.9f, 0.2f, Disp::Percent));
                P (b.B (p + "freeze", n + "Freeze", false));
                P (b.F (p + "reverse", n + "Reverse", 0, 1, 0.2f, Disp::Percent));
                P (b.F (p + "width", n + "Width", 0, 1, 0.8f, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.35f, Disp::Percent);
                break;
            case fxAtmos:
                P (b.C (p + "mode", n + "Mode", Choices::reverbModes(), 1));
                P (b.F (p + "size", n + "Size", 0, 1, 0.6f, Disp::Percent));
                P (b.F (p + "decay", n + "Decay", 0.1f, 30, 3, Disp::Seconds, 3.0f));
                P (b.F (p + "predelay", n + "Pre-Delay", 0, 250, 10, Disp::Ms, 40.0f));
                P (b.F (p + "damp", n + "High Cut", 1000, 20000, 8000, Disp::Hz, 6000.0f));
                P (b.F (p + "lowcut", n + "Low Cut", 20, 1000, 80, Disp::Hz, 150.0f));
                P (b.F (p + "mod", n + "Modulation", 0, 1, 0.3f, Disp::Percent));
                P (b.F (p + "width", n + "Width", 0, 1, 1, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.25f, Disp::Percent);
                break;
            case fxComp:
                P (b.F (p + "threshold", n + "Threshold", -60, 0, -18, Disp::Db));
                P (b.F (p + "ratio", n + "Ratio", 1, 20, 4, Disp::Ratio, 4.0f));
                P (b.F (p + "attack", n + "Attack", 0.1f, 100, 5, Disp::Ms, 10.0f));
                P (b.F (p + "release", n + "Release", 10, 1000, 120, Disp::Ms, 150.0f));
                P (b.F (p + "makeup", n + "Makeup", 0, 24, 3, Disp::Db));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 1, Disp::Percent);
                break;
            case fxOtt:
                P (b.F (p + "time", n + "Time", 0, 1, 0.3f, Disp::Percent));
                P (b.F (p + "up", n + "Upward", 0, 1, 0.6f, Disp::Percent));
                P (b.F (p + "down", n + "Downward", 0, 1, 1.0f, Disp::Percent));
                P (b.F (p + "low", n + "Low Gain", -12, 12, 0, Disp::Db));
                P (b.F (p + "mid", n + "Mid Gain", -12, 12, 0, Disp::Db));
                P (b.F (p + "high", n + "High Gain", -12, 12, 0, Disp::Db));
                P (b.F (p + "out", n + "Output", -12, 12, 0, Disp::Db));
                x.mix = b.F (p + "mix", n + "Depth", 0, 1, 0.5f, Disp::Percent);
                break;
            case fxEq:
                P (b.F (p + "low_freq", n + "Low Freq", 20, 1000, 100, Disp::Hz, 150.0f));
                P (b.F (p + "low_gain", n + "Low Gain", -18, 18, 0, Disp::Db));
                P (b.F (p + "mid_freq", n + "Mid Freq", 100, 10000, 1000, Disp::Hz, 1000.0f));
                P (b.F (p + "mid_gain", n + "Mid Gain", -18, 18, 0, Disp::Db));
                P (b.F (p + "mid_q", n + "Mid Q", 0.1f, 10, 0.7f, Disp::Plain, 1.0f));
                P (b.F (p + "high_freq", n + "High Freq", 1000, 20000, 6000, Disp::Hz, 5000.0f));
                P (b.F (p + "high_gain", n + "High Gain", -18, 18, 0, Disp::Db));
                break;
            case fxLofi:
                P (b.F (p + "bits", n + "Bits", 2, 16, 10, Disp::Plain));
                P (b.F (p + "rate", n + "Sample Rate", 1000, 48000, 16000, Disp::Hz, 12000.0f));
                P (b.F (p + "wow", n + "Wow", 0, 1, 0.2f, Disp::Percent));
                P (b.F (p + "flutter", n + "Flutter", 0, 1, 0.2f, Disp::Percent));
                P (b.F (p + "noise", n + "Hiss", 0, 1, 0.1f, Disp::Percent));
                P (b.F (p + "crackle", n + "Crackle", 0, 1, 0.1f, Disp::Percent));
                P (b.F (p + "tone", n + "Tone", 500, 20000, 9000, Disp::Hz, 5000.0f));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 1, Disp::Percent);
                break;
            case fxShift:
                P (b.C (p + "mode", n + "Mode", juce::StringArray { "Shift Up", "Shift Down", "Ring Mod" }, 0));
                P (b.F (p + "freq", n + "Frequency", 0, 2000, 20, Disp::Hz, 100.0f));
                P (b.F (p + "stereo", n + "Stereo", 0, 1, 0, Disp::Percent));
                P (b.F (p + "feedback", n + "Feedback", 0, 0.95f, 0, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 0.5f, Disp::Percent);
                break;
            case fxGate:
                P (b.C (p + "pattern", n + "Pattern", Choices::gatePatterns(), 2));
                P (b.C (p + "div", n + "Step", TempoDiv::names(), 4));
                P (b.F (p + "depth", n + "Depth", 0, 1, 1, Disp::Percent));
                P (b.F (p + "smooth", n + "Smooth", 0, 1, 0.2f, Disp::Percent));
                P (b.F (p + "swing", n + "Swing", 0, 0.75f, 0, Disp::Percent));
                x.mix = b.F (p + "mix", n + "Mix", 0, 1, 1, Disp::Percent);
                break;
            case fxUtility:
                P (b.F (p + "width", n + "Width", 0, 2, 1, Disp::Percent));
                P (b.F (p + "bass_mono", n + "Bass Mono", 0, 500, 0, Disp::Hz, 120.0f));
                P (b.F (p + "pan", n + "Pan", -1, 1, 0, Disp::Pan));
                P (b.F (p + "gain", n + "Gain", -24, 24, 0, Disp::Db));
                break;
            default: break;
        }
        x.numP = k;
    }
}

const ParamRegistry& ParamRegistry::get()
{
    static const ParamRegistry instance;
    return instance;
}

int ParamRegistry::find (const juce::String& id) const
{
    auto it = byId.find (id.toStdString());
    return it == byId.end() ? -1 : it->second;
}

juce::AudioProcessorValueTreeState::ParameterLayout ParamRegistry::createLayout() const
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < size(); ++i)
    {
        const ParamDef* d = &defs[(size_t) i];
        const juce::ParameterID pid { d->id, 1 };

        auto toText = [d] (float v, int) { return d->format (v); };
        auto fromText = [d] (const juce::String& s)
        {
            const float v = s.retainCharacters ("-0123456789.").getFloatValue();
            if (d->disp == Disp::Hz && s.containsIgnoreCase ("k")) return v * 1000.0f;
            if (d->disp == Disp::Seconds && s.containsIgnoreCase ("ms")) return v * 0.001f;
            if (d->disp == Disp::Percent || d->disp == Disp::Bipolar) return v * 0.01f;
            return v;
        };

        switch (d->kind)
        {
            case PKind::Float:
            {
                juce::NormalisableRange<float> range (d->minV, d->maxV, 0.0f, d->skew);
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d->name, range, d->defV,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction (toText).withValueFromStringFunction (fromText)));
                break;
            }
            case PKind::Choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d->name, d->choices, (int) d->defV));
                break;
            case PKind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, d->name, d->defV >= 0.5f));
                break;
            case PKind::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, d->name, (int) d->minV, (int) d->maxV, (int) d->defV,
                    juce::AudioParameterIntAttributes().withStringFromValueFunction ([d] (int v, int) { return d->format ((float) v); })));
                break;
        }
    }
    return layout;
}

} // namespace planets
