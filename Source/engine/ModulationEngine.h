#pragma once

#include "Common.h"
#include "ParamView.h"

namespace planets
{
/** Per-voice state of the extra modulators. */
struct ModVoiceState
{
    int reserved = 0;
};

/** Extra modulation sources (chaotic, stochastic, evolving, recorded motion). One per engine. */
class ModulationGlobal
{
public:
    void prepare (float sampleRate) noexcept;
    void reset() noexcept;

    /** Before the global matrix pass: write the current global source values into src[kNumModSrc]. */
    void writeGlobalSources (float* src) noexcept;
    /** After LFOs and orbits: advance global modulators by dt seconds. */
    void advanceGlobal (const ParamView& pv, float dt, double bpm, double ppq, bool playing) noexcept;

    /** A voice started. */
    void voiceStart (ModVoiceState& st, int note, float velocity) noexcept;
    /** Per voice, after envelopes and LFOs, before the voice matrix pass: write source values into
        src (globalSrc holds this block's global values). */
    void voiceSources (ModVoiceState& st, float* src, const float* globalSrc, const ParamView& pv, float dt) noexcept;
};

} // namespace planets
