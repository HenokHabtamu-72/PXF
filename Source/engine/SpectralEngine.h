#pragma once

#include "Common.h"
#include "ParamView.h"

namespace planets
{
struct OscBlock;
class Wavetable;

/** Modulated values the Chaos and Spectral engines need for one sub-block (one oscillator). */
struct SpectralOscBlock
{
    const Wavetable* target = nullptr;
    int count = 48, arrange = 0, seed = 1;
    bool freeze = false;
    float stretch = 0, shift = 0, odd = 0, tilt = 0, breath = 0, lock = 0, formant = 0;
    float amount = 0, scan = 0, warp = 0, decay = 0, morph = 0, posB = 0, attack = 0;
    int system = 0;
    float order = 0, couple = 0, ratio = 0, feedback = 0, drive = 0, noise = 0, proj = 0, force = 0;
};

/** Per-voice, per-oscillator state of the Chaos and Spectral engines. */
struct SpectralOscState
{
    alignas (16) float sn[64] {}, cs[64] {}, amp[64] {};
    float time = 0, scan = 0, pos = 0;
    bool started = false;
    struct Orbit
    {
        float s[3] {}, phase = 0, last = 0, y = 0;
    } a, b;
    int system = -1, cursor = 0;
    SpectralOscBlock smooth;
    float delay[512] {}, dc = 0, prev = 0, low = 0;
    Rng rng { 1u };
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
    void partials (const OscBlock&, float pos, float hz, float sr, float time, float* levels, float* frequencies) noexcept;
    void noteOn (SpectralOscState& st, const OscBlock& p) noexcept;
    /** Renders the Chaos or Spectral engine (p.engine says which). modSrc: optional audio from the warp source. */
    void render (SpectralOscState& st, const OscBlock& p, float sr, int n, const float* modSrc,
                 float* outL, float* outR, float* mono) noexcept;
}

} // namespace planets
