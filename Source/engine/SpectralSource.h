#pragma once

// Analysed spectral sources for the Spectral engine: per frame, a bank of partials plus a compact
// "timbre code" (latent) describing the smooth spectral envelope. Built off the audio thread;
// read-only afterwards, so any thread may read a published source.

#include <cmath>
#include <vector>
#include <juce_core/juce_core.h>

namespace planets
{
constexpr int kSpecPartials = 64;   // partial slots per frame
constexpr int kSpecPeaks    = 4;    // resonances in the timbre code

/** Smooth spectral envelope over u = log2 (frequency / reference), in natural-log amplitude:
    E(u) = c0 + c1 u + c2 u^2 + sum_k g_k exp (-(u - u_k)^2 / (2 w_k^2)). Peaks are sorted by u;
    unused peaks have g = 0. */
struct SpecLatent
{
    float c0 = 0.0f, c1 = 0.0f, c2 = 0.0f;
    float pu[kSpecPeaks] {}, pg[kSpecPeaks] {}, pw[kSpecPeaks] { 0.5f, 0.5f, 0.5f, 0.5f };

    float eval (float u) const noexcept
    {
        float e = c0 + u * (c1 + u * c2);
        for (int k = 0; k < kSpecPeaks; ++k)
        {
            if (pg[k] == 0.0f) continue;
            const float d = (u - pu[k]) / pw[k];
            const float x = 0.5f * d * d;
            if (x < 12.0f) e += pg[k] * std::exp (-x);
        }
        return e;
    }

    static SpecLatent lerp (const SpecLatent& a, const SpecLatent& b, float t) noexcept
    {
        SpecLatent r;
        r.c0 = a.c0 + (b.c0 - a.c0) * t;
        r.c1 = a.c1 + (b.c1 - a.c1) * t;
        r.c2 = a.c2 + (b.c2 - a.c2) * t;
        for (int k = 0; k < kSpecPeaks; ++k)
        {
            // a resonance that exists on one side only grows or fades in place
            const float ua = a.pg[k] != 0.0f ? a.pu[k] : b.pu[k];
            const float ub = b.pg[k] != 0.0f ? b.pu[k] : a.pu[k];
            const float wa = a.pg[k] != 0.0f ? a.pw[k] : b.pw[k];
            const float wb = b.pg[k] != 0.0f ? b.pw[k] : a.pw[k];
            r.pu[k] = ua + (ub - ua) * t;
            r.pw[k] = wa + (wb - wa) * t;
            r.pg[k] = a.pg[k] + (b.pg[k] - a.pg[k]) * t;
        }
        return r;
    }
};

struct SpecFrame
{
    float ratio[kSpecPartials] {};    // frequency / reference (harmonic sources: 1, 2, 3 ...)
    float logAmp[kSpecPartials] {};   // natural log of the amplitude (silent slots ~ -16)
    float resid[kSpecPartials] {};    // logAmp minus the latent envelope at the partial
    float noise[kSpecPartials] {};    // 0 = pure sinusoid .. 1 = noise band
    float energy = 0.0f;              // sum of squared amplitudes
    SpecLatent latent;
};

struct SpectralSource
{
    juce::String name;
    std::vector<SpecFrame> frames;
    float refHz = 130.8128f;   // frequency that ratio 1 stood for in the source
    float frameRate = 0.0f;    // analysis frames per second (0: wavetable frames, no natural time)
    bool harmonic = true;

    int numFrames() const noexcept { return (int) frames.size(); }
    /** Frames per second of natural time when the source is scanned at speed 1. */
    float scanRate() const noexcept { return frameRate > 0.0f ? frameRate : (float) juce::jmax (1, numFrames() - 1) * 0.5f; }
};

constexpr float kSilentLog = -16.0f;

} // namespace planets
