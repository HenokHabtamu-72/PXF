#include "ModulationEngine.h"

namespace planets
{
void ModulationGlobal::prepare (float sampleRate) noexcept { juce::ignoreUnused (sampleRate); }
void ModulationGlobal::reset() noexcept {}
void ModulationGlobal::writeGlobalSources (float* src) noexcept { juce::ignoreUnused (src); }

void ModulationGlobal::advanceGlobal (const ParamView& pv, float dt, double bpm, double ppq, bool playing) noexcept
{
    juce::ignoreUnused (pv, dt, bpm, ppq, playing);
}

void ModulationGlobal::voiceStart (ModVoiceState& st, int note, float velocity) noexcept { juce::ignoreUnused (st, note, velocity); }

void ModulationGlobal::voiceSources (ModVoiceState& st, float* src, const float* globalSrc, const ParamView& pv, float dt) noexcept
{
    juce::ignoreUnused (st, src, globalSrc, pv, dt);
}

} // namespace planets
