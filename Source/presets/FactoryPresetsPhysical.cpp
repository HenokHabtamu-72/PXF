#include "FactoryPresetsExt.h"
#include "../engine/ModMatrix.h"
#include "../engine/PhysicalParams.h"

namespace planets
{
namespace
{
    /** Small builder for the Modal showcase presets. */
    struct Phys
    {
        Preset p;
        Phys (const char* name, const char* cat, int planet, const char* desc)
        {
            p.name = name; p.category = cat; p.planet = planet; p.description = desc; p.factory = true;
        }
        Phys& v (const juce::String& id, float value) { p.set (id, value); return *this; }
        Phys& m (int src, const juce::String& dest, float amt, bool bi = false, int aux = msNone, float curve = 0.0f)
        {
            PresetMod pm; pm.src = src; pm.dest = dest; pm.amount = amt; pm.bipolar = bi; pm.aux = aux; pm.curve = curve;
            p.mods.push_back (pm);
            return *this;
        }
        Phys& lfo (int i, int shape) { p.lfo[(size_t) i] = LfoShapes::library (shape); return *this; }
        Phys& macro (int i, const char* name) { p.macroNames[(size_t) i] = name; return *this; }

        /** Oscillator A as a Modal object. */
        Phys& modal (int material, int exciter, float decay, float bright, float pos, float hard)
        {
            return v ("oscA_engine", (float) engModal).v ("oscA_md_material", (float) material).v ("oscA_md_exciter", (float) exciter)
                  .v ("oscA_md_decay", decay).v ("oscA_md_bright", bright).v ("oscA_md_pos", pos).v ("oscA_md_hard", hard);
        }
        /** Amplitude envelope that lets the object ring on its own: the release only damps it. */
        Phys& ring (float release, float attack = 0.0f)
        {
            return v ("env1_attack", attack).v ("env1_hold", 0.0f).v ("env1_decay", 1.0f).v ("env1_sustain", 1.0f).v ("env1_release", release);
        }
        Phys& body (int type, int tuning, float memory, float feed, float mix, float bloom = 0.3f, float bright = 0.5f)
        {
            return v ("body_on", 1).v ("body_type", (float) type).v ("body_tune", (float) tuning).v ("body_decay", memory)
                  .v ("body_feed", feed).v ("body_mix", mix).v ("body_bloom", bloom).v ("body_bright", bright);
        }
    };
}

void addPhysicalPresets (std::vector<Preset>& out)
{
    auto add = [&] (Phys& b) { out.push_back (b.p); };

    {
        Phys b ("Glass Harmonica", "Keys", 8, "Wet fingers on spinning glass. Hold a chord: the shared body keeps the old notes singing.");
        b.modal (matGlass, exRub, 0.82f, 0.62f, 0.22f, 0.35f).v ("oscA_md_texture", 0.25f).v ("oscA_md_force", 0.8f).v ("oscA_md_width", 0.8f)
         .ring (1.6f, 0.02f)
         .body (bodyGlass, bodyFollow, 9.0f, 0.35f, 0.32f, 0.45f, 0.6f)
         .v ("lfo1_sync", 0).v ("lfo1_rate", 0.13f).v ("lfo1_mode", 0)
         .v ("lfo2_sync", 0).v ("lfo2_rate", 4.8f).v ("lfo2_mode", 0)
         .m (msLfo1, "oscA_md_pos", 0.18f, true)
         .m (msLfo2, "oscA_md_texture", 0.08f, true, msModWheel)
         .m (msVelocity, "oscA_md_force", 0.2f)
         .m (msMacro1, "oscA_md_morph", 0.6f)
         .m (msMacro2, "body_mix", 0.5f)
         .macro (0, "Melt").macro (1, "Halo")
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.28f).v ("fx_atmos_size", 0.7f)
         .v ("master", -2.0f);
        add (b);
    }
    {
        Phys b ("Callisto Marimba", "Plucks", 11, "Rosewood bars over tuned tubes. Velocity hardens the mallet; the second body adds the octave tube.");
        b.modal (matMarimba, exMallet, 0.5f, 0.45f, 0.18f, 0.4f).v ("oscA_md_couple", 0.22f).v ("oscA_md_body2", 12.0f).v ("oscA_md_texture", 0.08f)
         .ring (0.35f)
         .m (msVelocity, "oscA_md_hard", 0.45f)
         .m (msVelocity, "oscA_md_bright", 0.2f)
         .m (msRandom, "oscA_md_pos", 0.1f, true)
         .m (msMacro1, "oscA_md_morph", 0.5f)
         .m (msMacro2, "oscA_md_decay", 0.35f)
         .macro (0, "Wood to steel").macro (1, "Sustain")
         .v ("fx_delay_on", 1).v ("fx_delay_mix", 0.16f).v ("fx_delay_feedback", 0.3f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.15f)
         .v ("master", -1.0f);
        add (b);
    }
    {
        Phys b ("Bowed Ring", "Textures", 13, "A bow on a singing bowl that slowly turns to glass. The strings behind it answer in D minor.");
        b.modal (matBowl, exBow, 0.78f, 0.55f, 0.3f, 0.45f).v ("oscA_md_texture", 0.3f).v ("oscA_md_force", 0.75f)
         .ring (2.8f, 0.4f)
         .body (bodyStrings, bodyFixed, 12.0f, 0.28f, 0.35f, 0.5f, 0.45f).v ("body_root", 2).v ("body_scale", 1)
         .v ("oscA_oct", -1)
         .v ("lfo1_sync", 0).v ("lfo1_rate", 0.05f).v ("lfo1_mode", 0)
         .m (msLfo1, "oscA_md_morph", 0.7f)
         .m (msOrb1, "oscA_md_pos", 0.25f, true)
         .m (msOrb2, "oscA_md_stiff", 0.2f, true)
         .m (msModWheel, "oscA_md_force", 0.25f)
         .m (msMacro1, "oscA_md_bright", 0.4f, true)
         .macro (0, "Bow tone")
         .v ("fx_nebula_on", 1).v ("fx_nebula_mix", 0.25f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.3f).v ("fx_atmos_size", 0.85f)
         .v ("master", -5.0f);
        add (b);
    }
    {
        Phys b ("Steel Drum Moon", "Plucks", 16, "A hammered pan that bends between steel and bowl as the orbit swings.");
        b.modal (matSteel, exStrike, 0.55f, 0.6f, 0.35f, 0.6f).v ("oscA_md_morph", 0.4f).v ("oscA_md_stiff", -0.35f).v ("oscA_md_texture", 0.2f)
         .ring (0.6f)
         .m (msOrb1, "oscA_md_morph", 0.3f, true)
         .m (msVelocity, "oscA_md_hard", 0.35f)
         .m (msNote, "oscA_md_decay", -0.25f)
         .m (msMacro1, "oscA_md_stiff", 0.6f, true)
         .macro (0, "Tension")
         .v ("fx_chorus_on", 1).v ("fx_chorus_mix", 0.2f)
         .v ("fx_delay_on", 1).v ("fx_delay_mix", 0.18f)
         .v ("master", -1.5f);
        add (b);
    }
    {
        Phys b ("Kalimba Drift", "Plucks", 21, "Thumb-plucked tines in a hollow wooden box that rings with the last few notes.");
        b.modal (matSteel, exPluck, 0.6f, 0.55f, 0.12f, 0.55f).v ("oscA_md_stiff", 0.45f).v ("oscA_level", 0.9f).v ("oscA_md_couple", 0.12f).v ("oscA_md_body2", 0.08f)
         .ring (0.5f)
         .body (bodyHollow, bodyFollow, 2.5f, 0.45f, 0.35f, 0.2f, 0.35f)
         .v ("lfo1_sync", 1).v ("lfo1_div", 13).v ("lfo1_mode", 0)
         .m (msLfo1, "oscA_md_pos", 0.08f, true)
         .m (msVelocity, "oscA_md_hard", 0.3f)
         .m (msMacro1, "body_mix", 0.6f)
         .macro (0, "Box")
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.18f)
         .v ("master", -1.0f);
        add (b);
    }
    {
        Phys b ("Skin Bass", "Basses", 4, "A tuned drum head with a sub under it. Hit harder for more slap.");
        b.modal (matMembrane, exStrike, 0.42f, 0.4f, 0.08f, 0.45f).v ("oscA_md_texture", 0.12f).v ("oscA_md_modes", 16)
         .ring (0.18f)
         .v ("sub_on", 1).v ("sub_level", 0.42f).v ("sub_shape", 0)
         .v ("filt1_on", 1).v ("filt1_type", 1).v ("filt1_cutoff", 900.0f).v ("filt1_res", 0.2f).v ("filt1_drive", 0.35f)
         .v ("env2_attack", 0.0f).v ("env2_decay", 0.22f).v ("env2_sustain", 0.0f)
         .m (msEnv2, "filt1_cutoff", 0.4f)
         .m (msVelocity, "oscA_md_hard", 0.4f)
         .m (msVelocity, "oscA_md_force", 0.2f)
         .m (msMacro1, "oscA_md_decay", 0.35f)
         .macro (0, "Ring")
         .v ("fx_drive_on", 1).v ("fx_drive_amount", 0.3f)
         .v ("master", -1.0f);
        add (b);
    }
    {
        Phys b ("Sympathetic Moon", "Keys", 17, "Plucked strings in a room of open strings. Everything you played keeps humming under the next chord.");
        b.modal (matString, exPluck, 0.62f, 0.5f, 0.15f, 0.42f).v ("oscA_md_width", 0.7f).v ("oscA_level", 0.9f)
         .ring (0.9f)
         .body (bodyStrings, bodyFollow, 14.0f, 0.5f, 0.45f, 0.65f, 0.55f)
         .m (msVelocity, "oscA_md_hard", 0.4f)
         .m (msLfo1, "oscA_md_pos", 0.05f, true)
         .m (msMacro1, "body_decay", 0.5f)
         .m (msMacro2, "oscA_md_stiff", 0.5f)
         .macro (0, "Memory").macro (1, "Piano wire")
         .v ("fx_chorus_on", 1).v ("fx_chorus_mix", 0.12f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.2f)
         .v ("master", -2.0f);
        add (b);
    }
    {
        Phys b ("Golden Ratio Bells", "Keys", 25, "Bells built from powers of the golden ratio, coupled to a twin a fifth above.");
        b.modal (matGolden, exMallet, 0.74f, 0.6f, 0.27f, 0.65f).v ("oscA_md_couple", 0.35f).v ("oscA_md_body2", 7.0f)
         .ring (2.0f)
         .m (msVelocity, "oscA_md_hard", 0.3f)
         .m (msOrb1, "oscA_md_couple", 0.25f, true)
         .m (msMacro1, "oscA_md_morph", 0.8f)
         .macro (0, "Golden to prime")
         .v ("fx_delay_on", 1).v ("fx_delay_mix", 0.22f).v ("fx_delay_feedback", 0.42f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.28f)
         .v ("master", -3.0f);
        add (b);
    }
    {
        Phys b ("Prime Scrape", "FX", 29, "A coin dragged across a plate tuned to prime numbers. The mod wheel presses harder.");
        b.modal (matPrime, exScrape, 0.7f, 0.65f, 0.4f, 0.6f).v ("oscA_md_texture", 0.45f).v ("oscA_md_force", 0.6f)
         .ring (1.2f, 0.05f)
         .body (bodyPlate, bodyFixed, 6.0f, 0.4f, 0.3f, 0.4f, 0.6f).v ("body_scale", 3)
         .v ("lfo1_type", 1).v ("lfo1_sync", 1).v ("lfo1_div", 4).v ("lfo1_mode", 0)
         .v ("lfo2_sync", 0).v ("lfo2_rate", 0.3f).v ("lfo2_mode", 0)
         .m (msLfo1, "oscA_md_pos", 0.35f, true)
         .m (msLfo2, "oscA_md_texture", 0.4f, true)
         .m (msModWheel, "oscA_md_force", 0.35f)
         .m (msMacro1, "oscA_md_morph", 0.7f)
         .macro (0, "Material")
         .v ("fx_redshift_on", 1).v ("fx_redshift_mix", 0.25f)
         .v ("master", -3.0f);
        add (b);
    }
    {
        Phys b ("Crystal Lattice", "Arps", 31, "A sixteenth-note mallet run over crystal pairs that drift apart as they climb.");
        b.modal (matCrystal, exMallet, 0.6f, 0.62f, 0.3f, 0.55f).v ("oscA_md_texture", 0.1f)
         .ring (0.4f)
         .body (bodyPlate, bodyFixed, 4.0f, 0.3f, 0.3f, 0.3f, 0.6f).v ("body_scale", 3).v ("body_root", 9)
         .v ("arp_on", 1).v ("arp_mode", 2).v ("arp_oct", 2).v ("arp_rate", 4).v ("arp_gate", 0.5f)
         .v ("lfo1_sync", 1).v ("lfo1_div", 15).v ("lfo1_mode", 0)
         .m (msLfo1, "oscA_md_bright", 0.25f, true)
         .m (msOrb1, "oscA_md_pos", 0.2f, true)
         .m (msVelocity, "oscA_md_hard", 0.3f)
         .m (msMacro1, "oscA_md_morph", 0.6f)
         .macro (0, "Shatter")
         .v ("fx_delay_on", 1).v ("fx_delay_mix", 0.2f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.2f)
         .v ("master", -2.0f);
        add (b);
    }
    {
        Phys b ("Resonant Comet", "Leads", 7, "A saw playing straight into a bank of glass resonators. Strike position walks with the mod wheel.");
        b.modal (matGlass, exAudio, 0.55f, 0.6f, 0.3f, 0.6f).v ("oscA_md_force", 0.85f).v ("oscA_md_morph", 0.25f).v ("oscA_mod_src", 1)
         .ring (0.35f, 0.01f)
         .v ("oscB_on", 1).v ("oscB_engine", 1).v ("oscB_an_shape", 0.667f).v ("oscB_level", 0.0f)
         .v ("glide", 0.06f)
         .v ("lfo1_sync", 0).v ("lfo1_rate", 5.2f).v ("lfo1_mode", 1).v ("lfo1_delay", 0.35f).v ("lfo1_rise", 0.5f)
         .m (msModWheel, "oscA_md_pos", 0.5f)
         .m (msLfo1, "oscA_coarse", 0.004f, true)
         .m (msEnv2, "oscA_md_bright", 0.25f)
         .m (msMacro1, "oscA_md_stiff", 0.6f, true)
         .macro (0, "Stretch")
         .v ("fx_delay_on", 1).v ("fx_delay_mix", 0.2f)
         .v ("master", -2.0f);
        add (b);
    }
}

} // namespace planets
