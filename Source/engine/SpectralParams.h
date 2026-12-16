#pragma once

#include "Common.h"

namespace planets
{
struct ParamBuilder;

/** Parameter indices: Chaos and Spectral oscillator engines (per oscillator) and timbre morph sources.
    Filled by registerSpectralParams(), which ParamRegistry calls while building the registry. */
struct SpectralParamIdx
{
    int reserved = -1;
};

void registerSpectralParams (ParamBuilder& b, SpectralParamIdx& ix);

} // namespace planets
