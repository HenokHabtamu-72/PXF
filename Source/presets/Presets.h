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
    std::array<juce::String, 8> tablePaths;
    std::array<juce::String, kNumOsc> samplePaths;   // user samples of the oscillators
    juce::String fxOrder;
    juce::String motion;                                     // recorded motion lanes (MotionStore::toString)
    bool factory = true;
    juce::File file;
    juce::String pack, slot;                                 // where a pack sound comes from
    bool editable() const { return ! factory && pack.isEmpty(); }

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

/** A bank of sounds in one .planetspack file. */
struct SoundPack
{
    juce::String name;                       // the file name: part of the favourites key, never change it
    juce::File file;
    juce::int64 bytes = 0, stamp = 0;
    std::vector<Preset> sounds;

    /** The name to show: a leading order number such as "02 " only sorts the files. */
    juce::String label() const { return labelFor (name); }
    static juce::String labelFor (const juce::String& packName);
};
using SoundPacks = std::vector<std::shared_ptr<const SoundPack>>;

/** Factory banks (one per planet) plus the user's saved presets. */
class PresetLibrary
{
public:
    static const std::vector<Preset>& factory();
    static const juce::StringArray& categories();

    static juce::File userFolder();
    static juce::File packFolder();
    /** Every pack in the folder. A file is read again only after it changed. Message thread only. */
    static SoundPacks packs (const juce::File& folder);
    static std::vector<Preset> loadPacks (const juce::File& folder);
    static juce::Result createPack (const juce::File& folder, const juce::String& name,
                                    const std::vector<const Preset*>& sounds);
    static std::vector<Preset> loadUserPresets();
    static bool saveUserPreset (const Preset& p, juce::String& error);

    /** The file a user preset called 'name' is saved to. */
    static juce::File userPresetFile (const juce::String& name);
    /** Renames a saved user preset (file and the name stored in it). Updates p on success. */
    static bool renameUserPreset (Preset& p, const juce::String& newName, juce::String& error);
    /** Moves a saved user preset to the trash. */
    static bool deleteUserPreset (const Preset& p);

    /** Maps any category name (including the older singular ones) onto categories(). */
    static juce::String normaliseCategory (const juce::String& category);

    /** Stable identity of a preset, used for favorites and preview caching. */
    static juce::String keyFor (const Preset& p);
};

/** Every parameter's plain value for this preset (defaults where the preset sets nothing). */
std::vector<float> resolvePresetValues (const Preset& p);

/** Applies everything except parameter values: modulation matrix, LFO shapes, FX order. */
void applyPresetEngineState (const Preset& p, SynthEngine& engine);

} // namespace planets
