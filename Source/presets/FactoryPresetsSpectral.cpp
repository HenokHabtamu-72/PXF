#include "FactoryPresetsExt.h"
#include "../engine/Params.h"

namespace planets
{
namespace
{
struct Patch : Preset
{
    Patch (const char* title, const char* group, int world, const char* text,
           float attack, float decay, float sustain, float release, float cutoff, float rate)
    {
        name = title; category = group; planet = world; description = text;
        set ("oscA_level", 0.48f);
        set ("env1_attack", attack); set ("env1_decay", decay);
        set ("env1_sustain", sustain); set ("env1_release", release);
        set ("lfo1_sync", 0); set ("lfo1_rate", rate);
        set ("lfo2_sync", 0); set ("lfo2_rate", rate * 0.63f); set ("lfo2_type", 3);
        set ("filt1_on", 1); set ("filt1_cutoff", cutoff); set ("filt1_res", 0.19f);
        route (msLfo2, "filt1_cutoff", 0.12f, true);
        route (msVelocity, "filt1_cutoff", 0.08f);
        fx ("atmos", category == "Basses" ? 0.04f : 0.19f);
        macroNames[2] = "Air"; macroNames[3] = "Space";
        route (msMacro3, "filt1_cutoff", 0.36f); route (msMacro4, "fx_atmos_mix", 0.5f);
    }

    void route (int src, const char* dest, float depth, bool bi = false)
    {
        mods.push_back ({ src, dest, depth, bi });
    }
    void fx (const juce::String& id, float mix)
    {
        set ("fx_" + id + "_on", 1); set ("fx_" + id + "_mix", mix);
    }
    void layer (int table, float position, int oct, float level)
    {
        set ("oscB_on", 1); set ("oscB_table", (float) table); set ("oscB_pos", position);
        set ("oscB_oct", (float) oct); set ("oscB_level", level);
        route (msLfo2, "oscB_pos", 0.11f, true);
    }
    void chaos (int system, float order, float proj, float couple, float ratio, float fb)
    {
        set ("oscA_engine", engChaos); set ("oscA_ch_system", (float) system);
        set ("oscA_ch_order", order); set ("oscA_ch_proj", proj);
        set ("oscA_ch_couple", couple); set ("oscA_ch_ratio", ratio); set ("oscA_ch_feedback", fb);
        route (msLfo1, "oscA_ch_proj", 0.21f, true);
        route (msLfo2, "oscA_ch_order", 0.095f, true);
        route (msModWheel, "oscA_ch_drive", 0.58f);
        route (msMacro1, "oscA_ch_order", 0.6f); route (msMacro2, "oscA_ch_couple", 0.56f);
        macroNames[0] = "Chaos"; macroNames[1] = "Twins";
    }
};
}

void addSpectralPresets (std::vector<Preset>& out)
{
    Patch bass ("Sulfur Vent", "Basses", 7, "A Rössler reed over a deep sine. Push the wheel to bite.", .002f,.32f,.68f,.13f,780,1.7f);
    bass.chaos (1,.34f,.21f,.25f,.14f,-.25f);
    bass.set ("sub_on", 1); bass.set ("sub_level", .43f);
    bass.route (msEnv1, "filt1_cutoff", .26f); bass.fx ("drive", .27f);
    out.push_back (bass);

    Patch pad ("Folded Horizon", "Textures", 21, "Two weakly linked pendulums tumble over a string bed.", .84f,2,.76f,2.8f,3200,.08f);
    pad.chaos (4,.49f,.56f,.42f,7,.08f);
    pad.layer (25,.41f,0,.23f); pad.fx ("chorus", .35f); pad.fx ("nebula", .21f);
    pad.route (msLfo1, "oscA_pan", .41f, true);
    out.push_back (pad);

    Patch key ("Oblique Piano", "Keys", 3, "A soft hammer opens a double well. Glass rings above the note.", .004f,1.3f,.22f,.6f,2800,.42f);
    key.chaos (3,.14f,.37f,.26f,.06f,.1f);
    key.layer (16,.12f,1,.105f); key.route (msEnv1, "oscA_ch_force", .47f); key.fx ("dimension",.28f);
    out.push_back (key);

    Patch lead ("Solar Whistle", "Leads", 0, "A narrow spiral blooms into a wide fifth on the twins control.", .03f,.38f,.81f,.24f,4700,4.9f);
    lead.chaos (2,.25f,.59f,.12f,7,.16f);
    lead.fx ("delay", .23f); lead.route (msModWheel, "oscA_ch_feedback", .24f);
    out.push_back (lead);

    Patch pluck ("Skipping Stones", "Plucks", 8, "A plucked cycle breaks into uneven pairs of echoes.", .001f,.35f,.035f,.3f,5200,2.2f);
    pluck.chaos (5,.63f,.47f,.34f,12,-.4f); pluck.fx ("delay", .28f);
    pluck.route (msEnv1, "oscA_ch_order", .26f); pluck.layer (23,.6f,0,.25f);
    out.push_back (pluck);

    Patch arp ("Tidal Ratchet", "Arps", 9, "Chua pulses with a changing accent and a short metallic tail.", .002f,.15f,.23f,.12f,1950,.61f);
    arp.chaos (2,.4f,.35f,.23f,-12,.17f); arp.set ("arp_on",1); arp.set ("arp_oct",2);
    arp.set ("arp_mode",2); arp.fx ("delay",.17f); arp.fx ("rings",.09f);
    out.push_back (arp);

    Patch storm ("Red Spot Radio", "FX", 6, "A turbulent Lorenz transmission dragged down by a shifting echo.", .19f,1.5f,.48f,1.2f,3900,.31f);
    storm.chaos (0,.8f,.69f,.44f,-5,.51f); storm.fx ("redshift",.38f);
    storm.set ("oscA_ch_noise",.43f); storm.route (msLfo1,"oscA_coarse",.21f,true);
    out.push_back (storm);

    Patch brass ("Copper Wake", "Synths", 12, "A bent brass chord drives the second well into motion.", .078f,.86f,.71f,.44f,1650,.25f);
    brass.chaos (3,.32f,.72f,.35f,-.11f,-.28f); brass.layer (24,.4f,0,.26f);
    brass.set ("oscA_ch_force", .66f); brass.fx ("phaser", .33f); brass.fx ("chorus",.25f);
    out.push_back (brass);
}
} // namespace planets
