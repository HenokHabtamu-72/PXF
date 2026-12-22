#pragma once

#include "Common.h"
#include "Params.h"
#include "Wavetables.h"
#include "Granular.h"
#include "PhysicalEngine.h"
#include "SpectralEngine.h"

namespace planets
{
constexpr int kMaxAddUnison = 4;

/** Everything one oscillator needs for one sub-block, already modulated. */
struct OscBlock
{
    int engine = 0;
    const Wavetable* wt = nullptr;
    const Wavetable* basic = nullptr;   // Basic Shapes (analog engine, FM mod waves)
    float pos = 0.0f;
    int warp1 = 0, warp2 = 0;
    float warp1Amt = 0.0f, warp2Amt = 0.0f;
    float level = 0.75f, pan = 0.0f;
    float pitch = 0.0f;                 // MIDI pitch incl. offsets, glide, bend
    int uni = 1, uniMode = 0;
    float detune = 0.2f, blend = 0.75f, width = 0.8f;
    float driftCents = 0.0f;
    bool fine = false;                  // full range: exact treble up to the top
    float anShape = 0.667f, anPw = 0.0f;
    float fmRatio = 1.0f, fmIndex = 0.0f, fmFb = 0.0f;
    int fmWave = 0;
    int addPartials = 32;
    float addTilt = 0, addOddEven = 0, addStretch = 0, addFormant = 0.5f, addFWidth = 0.5f, addFAmt = 0;
    float addComb = 0, addCombF = 0.3f, addShimmer = 0;
    const GrainSource* grain = nullptr;
    float grPos = 0.3f, grSize = 0.08f, grDensity = 20, grSpray = 0.1f, grScan = 0, grPitchRand = 0;
    float grShape = 0.3f, grReverse = 0, grStereo = 0.5f;
    const float* mod2 = nullptr;        // warp 2's own source (only when mod2Own is set)
    bool mod2Own = false;
    float smpStart = 0, smpEnd = 1, smpLoopStart = 0, smpLoopEnd = 1, smpFade = 0, smpRoot = 60;   // Sample engine
    int smpLoop = 0;
    bool smpTrack = true, smpReverse = false;
    int grPlay = 0;                     // Granular: 0 cloud, 1 grains follow a playhead, 2 time stretch
    float velocity = 0.8f;              // note velocity of the voice
    int note = 60;                      // MIDI note of the voice

    PhysicalOscBlock phys;              // Modal engine (PhysicalEngine.h)

    SpectralOscBlock spec;              // Chaos + Spectral engines (SpectralEngine.h)
};

struct Grain
{
    bool active = false;
    double pos = 0.0;
    float rateMul = 1.0f;     // random pitch factor * direction
    float winPos = 0.0f, winInc = 0.0f;
    float gL = 1.0f, gR = 1.0f;
};

struct OscState
{
    float phase[kMaxUnison] {};
    float randDetune[kMaxUnison] {};
    float drift[kMaxUnison] {};
    float driftTarget[kMaxUnison] {};
    float fmPhase[kMaxUnison] {};
    float fmPrev[kMaxUnison] {};
    float selfPrev[kMaxUnison] {};
    float warpLp[2][kMaxUnison] {};     // one-pole state of the filter warps
    double smpPos[kMaxUnison] {};       // Sample engine: read position, direction (0 = finished)
    int smpDir[kMaxUnison] {};
    double stretchPos[kMaxUnison][2] {};   // time stretch: the two overlapping read positions of each voice
    bool stretchOn[2] {};
    int stretchNew = 0;
    float stretchWin = 1.0f;
    int driftCounter = 0;

    // additive (structure of arrays, padded to multiples of 4)
    alignas (16) float addC[kMaxAddUnison][kMaxPartials] {};
    alignas (16) float addS[kMaxAddUnison][kMaxPartials] {};
    alignas (16) float addA[kMaxAddUnison][kMaxPartials] {};
    float shimmerPh[kMaxPartials] {};
    float shimmerRate[kMaxPartials] {};
    bool addInit = false;

    // granular
    Grain grains[kMaxGrains];
    double scan = 0.0;
    float spawnCountdown = 0.0f;

    PhysicalOscState phys;              // Modal engine

    SpectralOscState spec;              // Chaos + Spectral engines

    Rng rng { freshSeed() };
};

namespace Osc
{
    void noteOn (OscState& st, const OscBlock& p, float phaseParam, float phaseRand, bool retrig) noexcept;

    /** Renders one oscillator. Output is added into outL/outR (after level & pan) and written to
        mono (pre-level, used by other oscillators as FM/AM/RM source). */
    void render (OscState& st, const OscBlock& p, float sr, int n, const float* modSrc,
                 float* outL, float* outR, float* mono) noexcept;

    float fastSin01 (float phase) noexcept;   // sin(2*pi*phase)
}

/** Sub oscillator. */
struct SubState { float phase = 0.0f; };
namespace Sub
{
    void render (SubState& st, const Wavetable* basic, int shape, float hz, float sr, int n, float* mono, bool fine = false) noexcept;
}

/** Noise generator with several characters. */
struct NoiseState
{
    Rng rng { freshSeed() };
    float b[7] {};
    float brown = 0.0f, tilt = 0.0f, hold = 0.0f, holdPh = 0.0f;
    float ic1 = 0, ic2 = 0, wind = 0.5f, windVel = 0.0f, crackleEnv = 0.0f;
};
namespace Noise
{
    void render (NoiseState& st, int type, float color, float hz, float sr, int n, float* mono) noexcept;
}

} // namespace planets
