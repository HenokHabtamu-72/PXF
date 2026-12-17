#include "FactoryPresetsExt.h"
#include "../engine/ModMatrix.h"
#include "../engine/ModulationEngine.h"

namespace planets
{
namespace
{
    struct MB
    {
        Preset p;
        MB (const char* name, const char* cat, int planet, const char* desc)
        {
            p.name = name; p.category = cat; p.planet = planet; p.description = desc; p.factory = true;
        }
        MB& v (const juce::String& id, float value) { p.set (id, value); return *this; }
        MB& m (int src, const juce::String& dest, float amt, bool bi = false, int aux = msNone, float curve = 0.0f)
        {
            PresetMod pm; pm.src = src; pm.dest = dest; pm.amount = amt; pm.bipolar = bi; pm.aux = aux; pm.curve = curve;
            p.mods.push_back (pm);
            return *this;
        }
        MB& lfo (int i, int shape) { p.lfo[(size_t) i] = LfoShapes::library (shape); return *this; }
        MB& macro (int i, const char* name) { p.macroNames[(size_t) i] = name; return *this; }
    };

    /** A recorded-motion string: each lane is drawn by a function of loop time 0..1. */
    template <typename F>
    std::vector<float> drawLane (F f)
    {
        std::vector<float> pts ((size_t) MotionStore::kPoints);
        for (int i = 0; i < MotionStore::kPoints; ++i)
            pts[(size_t) i] = clamp01 (f ((float) i / (float) (MotionStore::kPoints - 1)));
        return pts;
    }

    template <typename F1>
    juce::String motion (F1 lane1)
    {
        MotionStore store;
        store.setLane (0, drawLane (lane1));
        return store.toString();
    }

    template <typename F1, typename F2>
    juce::String motion (F1 lane1, F2 lane2)
    {
        MotionStore store;
        store.setLane (0, drawLane (lane1));
        store.setLane (1, drawLane (lane2));
        return store.toString();
    }

    float smoothstep (float a, float b, float x) { const float t = clamp01 ((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
    float bump (float c, float w, float x) { const float d = (x - c) / w; return std::exp (-d * d); }
}

void addModulationPresets (std::vector<Preset>& out)
{
    auto add = [&] (MB& b) { out.push_back (b.p); };

    {
        MB b ("Lorenz Cathedral", "Textures", 12,
              "Choir table and an additive formant voice drifting on two strange attractors. Macro 1 raises their chaos.");
        b.v ("oscA_table", 15).v ("oscA_pos", 0.3f).v ("oscA_uni", 4).v ("oscA_detune", 0.16f).v ("oscA_level", 0.3f)
         .v ("oscB_on", 1).v ("oscB_engine", 3).v ("oscB_add_partials", 48).v ("oscB_add_famt", 0.55f).v ("oscB_add_tilt", -0.25f)
         .v ("oscB_level", 0.22f)
         .v ("filt1_on", 1).v ("filt1_type", 1).v ("filt1_cutoff", 2400.0f).v ("filt1_res", 0.18f)
         .v ("env1_attack", 1.4f).v ("env1_decay", 2.0f).v ("env1_sustain", 0.85f).v ("env1_release", 3.8f)
         .v ("lfo1_type", 4).v ("lfo1_sync", 0).v ("lfo1_rate", 0.14f).v ("lfo1_mode", 0).v ("lfo1_chaos", 0.55f).v ("lfo1_smooth", 0.3f)
         .v ("lfo2_type", 5).v ("lfo2_sync", 0).v ("lfo2_rate", 0.07f).v ("lfo2_mode", 0).v ("lfo2_chaos", 0.7f).v ("lfo2_smooth", 0.25f)
         .v ("lfo3_type", 6).v ("lfo3_sync", 0).v ("lfo3_rate", 0.6f).v ("lfo3_mode", 0).v ("lfo3_chaos", 0.35f).v ("lfo3_smooth", 0.5f)
         .m (msLfo1, "oscA_pos", 0.32f, true).m (msLfo1, "oscB_add_formant", 0.3f, true)
         .m (msLfo2, "filt1_cutoff", 0.16f, true).m (msLfo2, "oscB_add_tilt", 0.25f, true)
         .m (msLfo3, "oscA_pan", 0.45f, true).m (msLfo3, "oscB_pan", -0.45f, true)
         .m (msMacro1, "lfo1_chaos", 0.45f).m (msMacro1, "lfo2_chaos", 0.3f).m (msMacro1, "lfo1_rate", 0.12f)
         .macro (0, "Chaos")
         .v ("fx_chorus_on", 1).v ("fx_chorus_mix", 0.22f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mode", 1).v ("fx_atmos_decay", 6.0f).v ("fx_atmos_mix", 0.34f);
        add (b);
    }
    {
        MB b ("Gravity Pair", "Synths", 18,
              "Two moons pulling on each other sweep the tables. Macro 1 walks them from a clean loop into chaos.");
        b.v ("oscA_table", 19).v ("oscA_pos", 0.25f).v ("oscA_uni", 3).v ("oscA_detune", 0.14f).v ("oscA_level", 0.6f)
         .v ("oscB_on", 1).v ("oscB_table", 31).v ("oscB_oct", -1).v ("oscB_level", 0.45f)
         .v ("filt1_on", 1).v ("filt1_type", 1).v ("filt1_cutoff", 1900.0f).v ("filt1_res", 0.24f)
         .v ("env1_attack", 0.04f).v ("env1_decay", 1.5f).v ("env1_sustain", 0.8f).v ("env1_release", 1.3f)
         .v ("chaos_rate", 0.45f).v ("chaos_amount", 0.12f).v ("chaos_smooth", 0.25f)
         .m (msChaosX, "oscA_pos", 0.5f, true).m (msChaosY, "filt1_cutoff", 0.22f, true).m (msChaosX, "oscB_pos", -0.35f, true)
         .m (msChaosY, "oscA_pan", 0.3f, true)
         .m (msMacro1, "chaos_amount", 0.8f).m (msMacro2, "chaos_rate", 0.45f)
         .macro (0, "Gravity").macro (1, "Speed")
         .v ("fx_dimension_on", 1).v ("fx_dimension_mix", 0.4f)
         .v ("fx_delay_on", 1).v ("fx_delay_mode", 1).v ("fx_delay_div", 8).v ("fx_delay_mix", 0.18f);
        add (b);
    }
    {
        MB b ("Motion Sketch", "Leads", 7,
              "A recorded two-bar filter gesture and a per-note pitch scoop. Record your own on the Lab page.");
        b.v ("oscA_engine", 1).v ("oscA_an_shape", 0.667f).v ("oscA_uni", 3).v ("oscA_detune", 0.1f).v ("oscA_level", 0.65f)
         .v ("oscB_on", 1).v ("oscB_table", 18).v ("oscB_level", 0.22f).v ("oscB_oct", 1)
         .v ("filt1_on", 1).v ("filt1_type", 2).v ("filt1_cutoff", 750.0f).v ("filt1_res", 0.42f).v ("filt1_drive", 0.25f)
         .v ("env1_attack", 0.004f).v ("env1_decay", 0.6f).v ("env1_sustain", 0.85f).v ("env1_release", 0.35f)
         .v ("mono", 1).v ("legato", 1).v ("glide", 0.06f)
         .v ("mot1_mode", 0).v ("mot1_div", 16).v ("mot1_smooth", 0.12f)
         .v ("mot2_mode", 2).v ("mot2_div", 13).v ("mot2_smooth", 0.05f)
         .m (msMotion1, "filt1_cutoff", 0.42f).m (msMotion1, "oscB_level", 0.35f)
         .m (msMotion2, "oscA_coarse", -0.026f).m (msMotion2, "oscB_coarse", -0.026f)
         .m (msModWheel, "filt1_res", 0.3f)
         .v ("fx_delay_on", 1).v ("fx_delay_div", 8).v ("fx_delay_mix", 0.2f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mode", 0).v ("fx_atmos_mix", 0.16f);
        b.p.motion = motion ([] (float t)
                             {
                                 // a hand-drawn swell with two flicks and a fall
                                 return 0.08f + 0.7f * smoothstep (0.0f, 0.55f, t) - 0.55f * smoothstep (0.8f, 1.0f, t)
                                        + 0.22f * bump (0.32f, 0.025f, t) + 0.18f * bump (0.68f, 0.02f, t);
                             },
                             [] (float t) { return 1.0f - smoothstep (0.0f, 0.12f, t) + 0.06f * bump (0.16f, 0.03f, t); });
        add (b);
    }
    {
        MB b ("Follower Tines", "Keys", 3,
              "Each note's own loudness drives its brightness, so the tone blooms and fades with the playing.");
        b.v ("oscA_engine", 2).v ("oscA_fm_ratio", 1.0f).v ("oscA_fm_index", 0.18f).v ("oscA_level", 0.7f)
         .v ("oscB_on", 1).v ("oscB_engine", 2).v ("oscB_fm_ratio", 14.0f).v ("oscB_fm_index", 0.12f).v ("oscB_level", 0.16f)
         .v ("filt1_on", 1).v ("filt1_type", 0).v ("filt1_cutoff", 2600.0f).v ("filt1_res", 0.1f).v ("filt1_key", 0.5f)
         .v ("env1_attack", 0.002f).v ("env1_decay", 2.6f).v ("env1_sustain", 0.25f).v ("env1_release", 0.7f)
         .v ("vel_sens", 0.75f)
         .v ("follow_mode", 0).v ("follow_attack", 0.004f).v ("follow_release", 0.35f).v ("follow_gain", 14.0f)
         .v ("energy_rise", 0.12f).v ("energy_decay", 6.0f)
         .m (msFollow, "oscA_fm_index", 0.32f).m (msFollow, "filt1_cutoff", 0.18f).m (msFollow, "oscB_level", 0.2f)
         .m (msEnergy, "fx_chorus_mix", 0.3f).m (msEnergy, "fx_atmos_mix", 0.18f)
         .v ("fx_chorus_on", 1).v ("fx_chorus_mix", 0.15f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mode", 3).v ("fx_atmos_mix", 0.14f);
        add (b);
    }
    {
        MB b ("Energy Arp", "Arps", 21,
              "The more you play, the brighter and hotter it gets; let go and it cools down.");
        b.v ("arp_on", 1).v ("arp_mode", 0).v ("arp_rate", 4).v ("arp_oct", 2).v ("arp_gate", 0.5f)
         .v ("oscA_table", 2).v ("oscA_pos", 0.35f).v ("oscA_level", 0.6f)
         .v ("oscB_on", 1).v ("oscB_engine", 1).v ("oscB_an_shape", 0.667f).v ("oscB_oct", -1).v ("oscB_level", 0.35f)
         .v ("filt1_on", 1).v ("filt1_type", 1).v ("filt1_cutoff", 520.0f).v ("filt1_res", 0.34f)
         .v ("env1_attack", 0.001f).v ("env1_decay", 0.28f).v ("env1_sustain", 0.0f).v ("env1_release", 0.16f)
         .v ("env2_attack", 0.001f).v ("env2_decay", 0.18f).v ("env2_sustain", 0.0f)
         .v ("energy_rise", 0.07f).v ("energy_decay", 4.0f)
         .m (msEnv2, "filt1_cutoff", 0.28f)
         .m (msEnergy, "filt1_cutoff", 0.32f).m (msEnergy, "oscA_pos", 0.45f).m (msEnergy, "fx_drive_amount", 0.4f)
         .m (msEnergy, "env1_decay", 0.12f)
         .v ("fx_drive_on", 1).v ("fx_drive_amount", 0.08f)
         .v ("fx_delay_on", 1).v ("fx_delay_div", 8).v ("fx_delay_feedback", 0.35f).v ("fx_delay_mix", 0.24f);
        add (b);
    }
    {
        MB b ("Interval Glass", "Plucks", 16,
              "Leaps up brighten the strike, leaps down darken it: the melody shapes its own tone.");
        b.v ("oscA_engine", 3).v ("oscA_add_partials", 40).v ("oscA_add_tilt", -0.3f).v ("oscA_level", 0.6f)
         .v ("oscB_on", 1).v ("oscB_table", 16).v ("oscB_level", 0.3f)
         .v ("filt1_on", 1).v ("filt1_type", 1).v ("filt1_cutoff", 1500.0f).v ("filt1_res", 0.2f).v ("filt1_key", 0.4f)
         .v ("env1_attack", 0.001f).v ("env1_decay", 0.9f).v ("env1_sustain", 0.0f).v ("env1_release", 0.6f)
         .v ("env2_attack", 0.001f).v ("env2_decay", 0.32f).v ("env2_sustain", 0.0f)
         .v ("interval_range", 12)
         .v ("lfo1_type", 7).v ("lfo1_div", 7).v ("lfo1_mode", 0).v ("lfo1_chaos", 0.6f)
         .lfo (0, 10)
         .m (msEnv2, "filt1_cutoff", 0.32f)
         .m (msInterval, "filt1_cutoff", 0.34f, true).m (msInterval, "oscB_level", 0.25f, true).m (msInterval, "oscA_add_tilt", 0.3f, true)
         .m (msLfo1, "oscA_pan", 0.5f, true).m (msLfo1, "oscB_pan", -0.4f, true)
         .v ("fx_delay_on", 1).v ("fx_delay_mode", 1).v ("fx_delay_div", 7).v ("fx_delay_mix", 0.24f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mode", 0).v ("fx_atmos_mix", 0.2f);
        add (b);
    }
    {
        MB b ("Markov Garden", "Synths", 9,
              "A Markov chain hops through the drawn steps while a random walk and an evolving shape tend the filter and formants.");
        b.v ("oscA_table", 39).v ("oscA_pos", 0.2f).v ("oscA_level", 0.6f).v ("oscA_uni", 2).v ("oscA_detune", 0.08f)
         .v ("oscB_on", 1).v ("oscB_engine", 3).v ("oscB_add_partials", 24).v ("oscB_add_famt", 0.6f).v ("oscB_level", 0.35f)
         .v ("filt1_on", 1).v ("filt1_type", 1).v ("filt1_cutoff", 1700.0f).v ("filt1_res", 0.3f)
         .v ("env1_attack", 0.01f).v ("env1_decay", 1.0f).v ("env1_sustain", 0.7f).v ("env1_release", 1.2f)
         .v ("lfo1_type", 7).v ("lfo1_div", 7).v ("lfo1_mode", 0).v ("lfo1_chaos", 0.55f)
         .v ("lfo2_type", 6).v ("lfo2_div", 10).v ("lfo2_mode", 0).v ("lfo2_chaos", 0.5f).v ("lfo2_smooth", 0.35f)
         .v ("lfo3_type", 8).v ("lfo3_div", 16).v ("lfo3_mode", 0).v ("lfo3_chaos", 0.75f)
         .lfo (0, 10).lfo (2, 15)
         .m (msLfo1, "oscA_pos", 0.6f).m (msLfo2, "filt1_cutoff", 0.22f, true).m (msLfo3, "oscB_add_formant", 0.4f, true)
         .m (msLfo1, "filt1_res", 0.15f)
         .m (msMacro1, "lfo1_chaos", 0.45f).m (msMacro1, "lfo3_chaos", 0.25f)
         .macro (0, "Wander")
         .v ("fx_delay_on", 1).v ("fx_delay_mode", 1).v ("fx_delay_div", 8).v ("fx_delay_mix", 0.22f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mix", 0.25f);
        add (b);
    }
    {
        MB b ("Growl Filter FM", "Basses", 19,
              "A sine at the played pitch sweeps the ladder filter at audio rate. Env 2 and a Lorenz wobble ride the growl; Macro 1 deepens it.");
        b.v ("oscA_engine", 1).v ("oscA_an_shape", 0.667f).v ("oscA_level", 0.7f)
         .v ("oscB_on", 1).v ("oscB_engine", 1).v ("oscB_an_shape", 0.0f).v ("oscB_level", 0.32f).v ("oscB_route", 3)
         .v ("sub_on", 1).v ("sub_level", 0.45f)
         .v ("filt1_on", 1).v ("filt1_type", 2).v ("filt1_cutoff", 240.0f).v ("filt1_res", 0.5f).v ("filt1_drive", 0.35f)
         .v ("filt1_fm_src", 2).v ("filt1_fm_amt", 0.22f)
         .v ("env1_attack", 0.002f).v ("env1_decay", 0.5f).v ("env1_sustain", 0.75f).v ("env1_release", 0.2f)
         .v ("env2_attack", 0.002f).v ("env2_decay", 0.42f).v ("env2_sustain", 0.15f)
         .v ("mono", 1).v ("glide", 0.025f)
         .v ("lfo1_type", 4).v ("lfo1_div", 10).v ("lfo1_mode", 1).v ("lfo1_chaos", 0.45f)
         .m (msEnv2, "filt1_fm_amt", 0.35f).m (msEnv2, "filt1_cutoff", 0.25f)
         .m (msLfo1, "filt1_fm_amt", 0.16f, true)
         .m (msMacro1, "filt1_fm_amt", 0.4f).m (msMacro1, "filt1_drive", 0.3f)
         .macro (0, "Growl")
         .v ("fx_drive_on", 1).v ("fx_drive_amount", 0.22f)
         .v ("fx_ott_on", 1).v ("fx_ott_mix", 0.3f);
        add (b);
    }
    {
        MB b ("Breathing Node", "Textures", 25,
              "Macro 1 is a modulation node: a recorded breath and a slow random sum into it, and it fans out to grains, filter and cloud.");
        b.v ("oscA_engine", 4).v ("oscA_gr_src", 9).v ("oscA_gr_density", 32.0f).v ("oscA_gr_size", 0.16f).v ("oscA_gr_spray", 0.35f)
         .v ("oscA_level", 0.6f)
         .v ("oscB_on", 1).v ("oscB_table", 25).v ("oscB_pos", 0.4f).v ("oscB_level", 0.35f).v ("oscB_uni", 3).v ("oscB_detune", 0.12f)
         .v ("filt1_on", 1).v ("filt1_type", 1).v ("filt1_cutoff", 1600.0f).v ("filt1_res", 0.15f)
         .v ("env1_attack", 1.8f).v ("env1_decay", 2.0f).v ("env1_sustain", 0.9f).v ("env1_release", 4.0f)
         .v ("mot1_mode", 0).v ("mot1_div", 18).v ("mot1_smooth", 0.3f)
         .v ("lfo1_type", 2).v ("lfo1_sync", 0).v ("lfo1_rate", 0.08f).v ("lfo1_mode", 0).v ("lfo1_smooth", 0.4f)
         .m (msMotion1, "macro1", 0.6f).m (msLfo1, "macro1", 0.3f)
         .m (msMacro1, "oscA_gr_pos", 0.45f).m (msMacro1, "filt1_cutoff", 0.3f).m (msMacro1, "fx_nebula_mix", 0.35f)
         .m (msMacro1, "oscB_pos", 0.3f)
         .macro (0, "Breath")
         .v ("fx_nebula_on", 1).v ("fx_nebula_mix", 0.15f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mode", 2).v ("fx_atmos_mix", 0.3f);
        b.p.motion = motion ([] (float t)
                             {
                                 // four slow breaths over four bars, the last one deepest
                                 const float ph = t * 3.999f;
                                 const float k = ph - std::floor (ph);
                                 const float depth = 0.55f + 0.15f * std::floor (ph);
                                 return 0.1f + depth * std::pow (std::sin (kPi * k), 2.0f);
                             });
        add (b);
    }
    {
        MB b ("Self-Evolving Bell", "Keys", 30,
              "FM bells whose overtones are re-drawn by an evolving LFO: the same chord never rings the same way twice.");
        b.v ("oscA_engine", 2).v ("oscA_fm_ratio", 3.5f).v ("oscA_fm_index", 0.28f).v ("oscA_level", 0.6f)
         .v ("oscB_on", 1).v ("oscB_engine", 2).v ("oscB_fm_ratio", 7.1f).v ("oscB_fm_index", 0.12f).v ("oscB_level", 0.25f)
         .v ("oscB_oct", 1)
         .v ("env1_attack", 0.002f).v ("env1_decay", 3.5f).v ("env1_sustain", 0.0f).v ("env1_release", 2.5f)
         .v ("env2_attack", 0.002f).v ("env2_decay", 1.2f).v ("env2_sustain", 0.1f)
         .v ("lfo1_type", 8).v ("lfo1_sync", 0).v ("lfo1_rate", 0.8f).v ("lfo1_mode", 0).v ("lfo1_chaos", 0.85f).v ("lfo1_smooth", 0.2f)
         .v ("lfo2_type", 6).v ("lfo2_sync", 0).v ("lfo2_rate", 1.5f).v ("lfo2_mode", 1).v ("lfo2_chaos", 0.3f).v ("lfo2_smooth", 0.5f)
         .lfo (0, 17)
         .m (msEnv2, "oscA_fm_index", 0.3f)
         .m (msLfo1, "oscA_fm_index", 0.22f, true).m (msLfo1, "oscB_fm_index", 0.15f, true)
         .m (msLfo2, "oscA_fine", 0.02f, true).m (msLfo2, "oscB_pan", 0.6f, true)
         .v ("fx_chorus_on", 1).v ("fx_chorus_mix", 0.18f)
         .v ("fx_atmos_on", 1).v ("fx_atmos_mode", 1).v ("fx_atmos_decay", 5.0f).v ("fx_atmos_mix", 0.3f);
        add (b);
    }
}

} // namespace planets
