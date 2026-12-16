#pragma once

#include "Presets.h"

namespace planets
{
// Showcase presets that live next to the engines they need. Each appends to the factory list.
void addPhysicalPresets (std::vector<Preset>& out);     // FactoryPresetsPhysical.cpp
void addSpectralPresets (std::vector<Preset>& out);     // FactoryPresetsSpectral.cpp
void addModulationPresets (std::vector<Preset>& out);   // FactoryPresetsModulation.cpp
}
