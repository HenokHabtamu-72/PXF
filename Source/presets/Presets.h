#pragma once

#include "../engine/Common.h"
#include "../engine/Params.h"
#include "../engine/Modulators.h"

namespace planets
{
class SynthEngine;

struct PresetMod
{
    int src = msNone;
    juce::String dest;
    float amount = 0.0f;
    bool bipolar = false;
    int aux = msNone;
    float curve = 0.0f;
};

struct Preset
{
    juce::String name, category, description;
    int planet = 0;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> plain value
    std::vector<PresetMod> mods;
    std::array<std::vector<LfoPoint>, kNumLfos> lfo;         // empty = default sine
    std::array<juce::String, kNumMacros> macroNames;
    juce::String fxOrder;
    juce::String motion;                                     // recorded motion lanes (MotionStore::toString)
    bool factory = true;
    juce::File file;

    void set (const juce::String& id, float v)
    {
        for (auto& p : values)
            if (p.first == id) { p.second = v; return; }
        values.emplace_back (id, v);
    }

    float get (const juce::String& id, float fallback) const
    {
        for (auto& p : values)
            if (p.first == id) return p.second;
        return fallback;
    }

    juce::ValueTree toTree() const;
    static Preset fromTree (const juce::ValueTree& t);
};

/** Factory banks (one per planet) plus the user's saved presets. */
class PresetLibrary
{
public:
    static const std::vector<Preset>& factory();
    static const juce::StringArray& categories();

    static juce::File userFolder();
    static std::vector<Preset> loadUserPresets();
    static bool saveUserPreset (const Preset& p, juce::String& error);
};

/** Every parameter's plain value for this preset (defaults where the preset sets nothing). */
std::vector<float> resolvePresetValues (const Preset& p);

/** Applies everything except parameter values: modulation matrix, LFO shapes, FX order. */
void applyPresetEngineState (const Preset& p, SynthEngine& engine);

} // namespace planets
