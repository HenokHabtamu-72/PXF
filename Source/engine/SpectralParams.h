#pragma once

#include "Common.h"

namespace planets
{
struct ParamBuilder;

/** Per oscillator: the Chaos engine (ch_*) and the Spectral engine (sp_*). */
struct SpectralOscIdx
{
    int chSystem = -1, chOrder = -1, chCouple = -1, chRatio = -1, chFeedback = -1, chDrive = -1, chNoise = -1, chProj = -1, chForce = -1;
    int spAttack = -1, spSeed = -1;
    int spPartials = -1, spStretch = -1, spShift = -1, spOddEven = -1, spTilt = -1, spNoise = -1, spFormant = -1, spFShift = -1;
    int spArrange = -1, spArrAmt = -1, spScan = -1, spTWarp = -1, spDecay = -1, spFreeze = -1, spMorph = -1, spBTable = -1, spBPos = -1;
};

/** Parameter indices: Chaos and Spectral oscillator engines (per oscillator) and timbre morph sources.
    Filled by registerSpectralParams(), which ParamRegistry calls while building the registry. */
struct SpectralParamIdx
{
    int reserved = -1;
    std::array<SpectralOscIdx, kNumOsc> osc {};
};

void registerSpectralParams (ParamBuilder& b, SpectralParamIdx& ix);

namespace SpectralChoices
{
    const juce::StringArray& systems();     // chaotic systems
    const juce::StringArray& arrange();     // partial rearrangements
}

} // namespace planets
