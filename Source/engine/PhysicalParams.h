#pragma once

#include "Common.h"

namespace planets
{
struct ParamBuilder;

/** Parameter indices: Modal oscillator engine (per oscillator) and the resonant body shared by all voices.
    Filled by registerPhysicalParams(), which ParamRegistry calls while building the registry. */
struct PhysicalParamIdx
{
    int reserved = -1;
};

void registerPhysicalParams (ParamBuilder& b, PhysicalParamIdx& ix);

} // namespace planets
