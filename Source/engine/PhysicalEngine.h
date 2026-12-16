#pragma once

#include "Common.h"
#include "ParamView.h"

namespace planets
{
struct OscBlock;

/** Modulated values the Modal engine needs for one sub-block (one oscillator). */
struct PhysicalOscBlock
{
    int reserved = 0;
};

/** Per-voice, per-oscillator state of the Modal engine. */
struct PhysicalOscState
{
    int reserved = 0;
};

/** Per engine instance: the resonant body shared by all voices (acoustic memory). */
class PhysicalGlobal
{
public:
    void prepare (float sampleRate) noexcept;
    void reset() noexcept;
    /** A voice started (audio thread). */
    void noteOn (int note, float velocity) noexcept;
    /** Runs on the summed voices, before the FX chain (audio thread). */
    void process (float* L, float* R, int n, const ParamView& pv) noexcept;
};

namespace Physical
{
    /** Reads this oscillator's Modal parameters (already modulated) into the block. */
    void fill (const ParamView& pv, int osc, PhysicalOscBlock& out) noexcept;
    void noteOn (PhysicalOscState& st, const OscBlock& p) noexcept;
    /** exciterIn: optional audio from another oscillator (the warp source), may be nullptr. */
    void render (PhysicalOscState& st, const OscBlock& p, float sr, int n, const float* exciterIn,
                 float* outL, float* outR, float* mono) noexcept;
}

} // namespace planets
