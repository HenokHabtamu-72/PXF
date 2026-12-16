#pragma once

#include "Common.h"

namespace planets
{
struct ParamBuilder;

/** Parameter indices: New modulators (chaotic, stochastic, evolving LFOs), motion recorder lanes and evolution settings.
    Filled by registerModulationParams(), which ParamRegistry calls while building the registry. */
struct ModulationParamIdx
{
    int reserved = -1;
};

void registerModulationParams (ParamBuilder& b, ModulationParamIdx& ix);

} // namespace planets
