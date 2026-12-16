#pragma once

#include "Params.h"

namespace planets
{
/** Reads a parameter's current value including modulation offsets (normalised space). */
struct ParamView
{
    const float* base = nullptr;       // plain values
    const float* baseNorm = nullptr;   // normalised values (valid for modulated destinations)
    const int* destSlot = nullptr;     // per parameter: index into off[], or -1
    const float* off = nullptr;        // modulation offsets
    const ParamDef* defs = nullptr;

    inline float get (int idx) const noexcept
    {
        const int d = destSlot[idx];
        if (d < 0 || off[d] == 0.0f) return base[idx];
        return defs[idx].fromNorm (baseNorm[idx] + off[d]);
    }

    inline float norm (int idx) const noexcept
    {
        const int d = destSlot[idx];
        if (d < 0) return defs[idx].toNorm (base[idx]);
        return clamp01 (baseNorm[idx] + off[d]);
    }

    inline int geti (int idx) const noexcept { return (int) std::lround (base[idx]); }
    inline bool on (int idx) const noexcept  { return base[idx] >= 0.5f; }
};

} // namespace planets
