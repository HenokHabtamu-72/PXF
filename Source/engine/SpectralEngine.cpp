#include "SpectralEngine.h"
#include "Oscillator.h"

namespace planets
{
void SpectralGlobal::prepare (float sampleRate) noexcept { juce::ignoreUnused (sampleRate); }
void SpectralGlobal::reset() noexcept {}

void Spectral::fill (const ParamView& pv, int osc, const SpectralGlobal& g, SpectralOscBlock& out) noexcept
{
    juce::ignoreUnused (pv, osc, g, out);
}

void Spectral::noteOn (SpectralOscState& st, const OscBlock& p) noexcept { juce::ignoreUnused (st, p); }

void Spectral::render (SpectralOscState& st, const OscBlock& p, float sr, int n, const float* modSrc,
                       float* outL, float* outR, float* mono) noexcept
{
    juce::ignoreUnused (st, p, sr, modSrc, outL, outR);
    std::fill (mono, mono + n, 0.0f);
}

} // namespace planets
