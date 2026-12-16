#include "PhysicalEngine.h"
#include "Oscillator.h"

namespace planets
{
void PhysicalGlobal::prepare (float sampleRate) noexcept    { juce::ignoreUnused (sampleRate); }
void PhysicalGlobal::reset() noexcept                       {}
void PhysicalGlobal::noteOn (int note, float velocity) noexcept { juce::ignoreUnused (note, velocity); }
void PhysicalGlobal::process (float* L, float* R, int n, const ParamView& pv) noexcept { juce::ignoreUnused (L, R, n, pv); }

void Physical::fill (const ParamView& pv, int osc, PhysicalOscBlock& out) noexcept { juce::ignoreUnused (pv, osc, out); }
void Physical::noteOn (PhysicalOscState& st, const OscBlock& p) noexcept           { juce::ignoreUnused (st, p); }

void Physical::render (PhysicalOscState& st, const OscBlock& p, float sr, int n, const float* exciterIn,
                       float* outL, float* outR, float* mono) noexcept
{
    juce::ignoreUnused (st, p, sr, exciterIn, outL, outR);
    std::fill (mono, mono + n, 0.0f);
}

} // namespace planets
