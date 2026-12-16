#include "Presets.h"
#include "FactoryPresetsExt.h"
#include "../engine/ModMatrix.h"

namespace planets
{
namespace
{
    struct PB
    {
        Preset p;
        PB (const char* name, const char* cat, int planet, const char* desc = "")
        {
            p.name = name; p.category = cat; p.planet = planet; p.description = desc; p.factory = true;
        }
        PB& v (const juce::String& id, float value) { p.set (id, value); return *this; }
        PB& m (int src, const juce::String& dest, float amt, bool bi = false, int aux = msNone, float curve = 0.0f)
        {
            PresetMod pm; pm.src = src; pm.dest = dest; pm.amount = amt; pm.bipolar = bi; pm.aux = aux; pm.curve = curve;
            p.mods.push_back (pm);
            return *this;
        }
        PB& lfo (int i, int shape) { p.lfo[(size_t) i] = LfoShapes::library (shape); return *this; }
        PB& macro (int i, const char* name) { p.macroNames[(size_t) i] = name; return *this; }
    };

    std::vector<Preset> build()
    {
        std::vector<Preset> out;
        auto add = [&] (PB& b) { out.push_back (b.p); };

        {
            PB b ("Init", "Synths", 2, "A plain saw. Start here.");
            add (b);
        }
        {
            PB b ("Red Dust Bass", "Basses", 4, "test");
            b.v ("oscA_engine", 1).v ("oscA_an_shape", 0.667f).v ("oscA_uni", 3).v ("oscA_detune", 0.15f)
             .v ("sub_on", 1).v ("sub_level", 0.5f)
             .v ("filt1_on", 1).v ("filt1_type", 2).v ("filt1_cutoff", 300.0f).v ("filt1_res", 0.35f).v ("filt1_drive", 0.3f)
             .v ("env2_attack", 0.001f).v ("env2_decay", 0.35f).v ("env2_sustain", 0.1f)
             .m (msEnv2, "filt1_cutoff", 0.35f)
             .m (msLfo1, "oscA_pos", 0.2f, true)
             .v ("fx_drive_on", 1).v ("fx_drive_amount", 0.35f);
            add (b);
        }
        {
            PB b ("Choir of Titan", "Textures", 12, "test");
            b.v ("oscA_engine", 4).v ("oscA_gr_src", 1).v ("oscA_gr_density", 30.0f).v ("oscA_gr_size", 0.12f)
             .v ("oscB_on", 1).v ("oscB_engine", 3).v ("oscB_add_famt", 0.6f).v ("oscB_level", 0.5f)
             .v ("env1_attack", 0.8f).v ("env1_release", 2.5f)
             .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.35f)
             .m (msOrb1, "oscA_gr_pos", 0.3f, true)
             .m (msLfo2, "oscB_add_formant", 0.25f, true);
            add (b);
        }
        {
            PB b ("FM Glass", "Keys", 8, "test");
            b.v ("oscA_engine", 2).v ("oscA_pos", 0.0f).v ("oscA_fm_ratio", 3.5f).v ("oscA_fm_index", 0.5f)
             .v ("env1_attack", 0.001f).v ("env1_decay", 1.5f).v ("env1_sustain", 0.0f).v ("env1_release", 1.2f)
             .m (msEnv2, "oscA_fm_index", 0.4f)
             .v ("fx_delay_on", 1).v ("fx_atmos_on", 1);
            add (b);
        }
        addPhysicalPresets (out);
        addSpectralPresets (out);
        addModulationPresets (out);
        return out;
    }
}

const std::vector<Preset>& PresetLibrary::factory()
{
    static const std::vector<Preset> presets = build();
    return presets;
}

} // namespace planets
