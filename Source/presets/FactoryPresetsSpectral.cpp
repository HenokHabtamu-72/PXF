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
    void spectrum (int a, float pos, int b, float target, float morph, float tilt, float scan)
    {
        set ("oscA_engine", engSpectral); set ("oscA_table", (float) a); set ("oscA_pos", pos);
        set ("oscA_sp_btable", (float) b); set ("oscA_sp_bpos", target); set ("oscA_sp_morph", morph);
        set ("oscA_sp_tilt", tilt); set ("oscA_sp_scan", scan);
        route (msLfo1, "oscA_sp_morph", .26f, true); route (msLfo2, "oscA_sp_bpos", .19f, true);
        route (msModWheel, "oscA_sp_fshift", .21f);
        route (msMacro1, "oscA_sp_morph", .65f); route (msMacro2, "oscA_sp_arr_amt", .45f);
        macroNames[0] = "Morph"; macroNames[1] = "Scatter";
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

    Patch tide ("Salt Cathedral", "Textures", 31, "A long vowel rises from bowed strings, held in place across the keys.",1.2f,2,.8f,3,4500,.075f);
    tide.spectrum (25,.18f,15,.47f,.41f,.12f,.14f);
    tide.set ("oscA_sp_formant",.77f); tide.set ("oscA_sp_stretch",.018f);
    tide.fx ("dimension",.47f); tide.fx ("atmos",.43f); tide.fx ("nebula",.13f);
    out.push_back (tide);

    Patch glass ("Europa Tines", "Keys", 8, "Bell partials fan out at the strike, then settle into a reed.",.002f,1.8f,.18f,1,6800,.3f);
    glass.spectrum (16,.35f,30,.21f,.36f,.03f,.25f);
    glass.set ("oscA_sp_decay",.6f); glass.set ("oscA_sp_attack",.49f);
    glass.route (msEnv1,"oscA_sp_arr_amt",.13f); glass.fx ("chorus",.21f);
    out.push_back (glass);

    Patch bow ("Cinnabar Solo", "Leads", 4, "A narrow reed swells into brass as the wheel raises the throat.",.025f,.45f,.8f,.21f,3400, .55f);
    bow.spectrum (30,.41f,24,.63f,.33f,.27f,-.08f);
    bow.set ("oscA_sp_formant",.46f); bow.set ("oscA_sp_oddeven",.48f);
    bow.fx ("delay",.25f); bow.route (msModWheel,"oscA_sp_tilt",.14f);
    out.push_back (bow);

    Patch ice ("Mirror Droplets", "Plucks", 13, "An inverted bank of glass harmonics evaporates over a hollow pluck.",.001f,.43f,.05f,.44f,5200,1.1f);
    ice.spectrum (23,.15f,28,.49f,.24f,.1f,.64f);
    ice.set ("oscA_sp_partials",17); ice.set ("oscA_sp_arrange",1); ice.set ("oscA_sp_arr_amt",.13f);
    ice.set ("oscA_sp_decay",.43f); ice.fx ("delay",.34f);
    out.push_back (ice);

    Patch dark ("Gravity Trench", "Basses", 29, "A comb opens against a steady sub. The wheel moves the notches.",.003f,.38f,.54f,.13f,920,1.35f);
    dark.spectrum (10,.34f,22,.48f,.27f,-.23f,.11f);
    dark.set ("sub_on",1); dark.set ("sub_level",.41f); dark.set ("oscA_sp_partials",26);
    dark.fx ("drive",.44f); dark.route (msEnv1,"oscA_sp_tilt",.26f);
    out.push_back (dark);

    Patch chime ("Daybreak Relay", "Arps", 2, "Sorted overtones trace a bright sequence over a ping-pong delay.",.005f,.27f,.35f,.14f,4700,.39f);
    chime.spectrum (9,.4f,13,.29f,.38f,.08f,.56f);
    chime.set ("oscA_sp_arrange",3); chime.set ("oscA_sp_arr_amt",.58f); chime.set ("arp_on",1);
    chime.set ("arp_oct",2); chime.set ("arp_mode",1); chime.fx ("delay",.26f);
    out.push_back (chime);

    Patch wind ("Debris Signal", "FX", 5, "Scattered metal harmonics climb through a frozen noise spectrum.",.32f,1.8f,.46f,1.8f,7400,.18f);
    wind.spectrum (17,.43f,26,.64f,.48f,-.26f,0);
    wind.set ("oscA_sp_freeze",1); wind.set ("oscA_sp_arrange",2); wind.set ("oscA_sp_arr_amt",.34f);
    wind.route (msLfo1,"oscA_sp_shift",.35f,true); wind.route (msLfo2,"oscA_sp_stretch",.4f,true);
    wind.fx ("redshift",.43f); wind.fx ("phaser",.28f);
    out.push_back (wind);

    Patch silk ("Velvet Transit", "Synths", 1, "A warm saw passes through a moving bank of vocal resonances.",.11f,.77f,.7f,.58f,2450,.24f);
    silk.spectrum (1,.31f,14,.42f,.39f,.14f,.17f);
    silk.layer (7,.39f,-1,.18f); silk.set ("oscA_sp_twarp",.48f);
    silk.fx ("chorus",.42f); silk.fx ("delay",.13f);
    out.push_back (silk);
}
} // namespace planets
