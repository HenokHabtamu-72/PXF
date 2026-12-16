#pragma once

#include "Common.h"
#include "ParamView.h"

namespace planets
{
struct OscBlock;

/** Modulated values the Chaos and Spectral engines need for one sub-block (one oscillator). */
struct SpectralOscBlock
{
    int reserved = 0;
};

/** Per-voice, per-oscillator state of the Chaos and Spectral engines. */
struct SpectralOscState
{
    int reserved = 0;
};

/** Per engine instance: analysed sources (imported audio, morph targets) shared by all voices. */
class SpectralGlobal
{
public:
    void prepare (float sampleRate) noexcept;
    void reset() noexcept;
};

namespace Spectral
{
    void fill (const ParamView& pv, int osc, const SpectralGlobal& g, SpectralOscBlock& out) noexcept;
    void noteOn (SpectralOscState& st, const OscBlock& p) noexcept;
    /** Renders the Chaos or Spectral engine (p.engine says which). modSrc: optional audio from the warp source. */
    void render (SpectralOscState& st, const OscBlock& p, float sr, int n, const float* modSrc,
                 float* outL, float* outR, float* mono) noexcept;
}

} // namespace planets
