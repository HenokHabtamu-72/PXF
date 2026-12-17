#pragma once

#include "Common.h"

namespace planets
{
struct ParamBuilder;

/** Per-oscillator parameters of the Modal engine. */
struct ModalOscParamIdx
{
    int material = -1, exciter = -1, morph = -1, stiff = -1, decay = -1, bright = -1, pos = -1, width = -1;
    int hard = -1, texture = -1, force = -1, couple = -1, body2 = -1, modes = -1;
};

/** Parameter indices: Modal oscillator engine (per oscillator) and the resonant body shared by all voices.
    Filled by registerPhysicalParams(), which ParamRegistry calls while building the registry. */
struct PhysicalParamIdx
{
    std::array<ModalOscParamIdx, kNumOsc> osc {};

    // shared resonant body (global, fed by every voice)
    int bodyOn = -1, bodyType = -1, bodyTune = -1, bodyRoot = -1, bodyScale = -1;
    int bodyFeed = -1, bodyDecay = -1, bodyBright = -1, bodyBloom = -1, bodyWidth = -1, bodyMix = -1;
};

void registerPhysicalParams (ParamBuilder& b, PhysicalParamIdx& ix);

namespace PhysicalChoices
{
    const juce::StringArray& materials();
    const juce::StringArray& exciters();
    const juce::StringArray& bodyTypes();
    const juce::StringArray& bodyTunings();
    const juce::StringArray& roots();
    const juce::StringArray& scales();
}

/** Indices into the PhysicalChoices lists (append only: presets store them). */
enum ModalMaterial
{
    matSteel = 0, matBowl, matGlass, matWood, matMarimba, matMembrane, matString, matBell, matPlate,
    matGolden, matPrime, matCrystal, kNumMaterials
};

enum ModalExciter
{
    exStrike = 0, exMallet, exPluck, exBurst, exScrape, exBow, exRub, exAudio, kNumExciters
};

enum BodyType { bodyStrings = 0, bodyPlate, bodyBell, bodyGlass, bodyHollow, kNumBodyTypes };
enum BodyTuning { bodyFollow = 0, bodyFixed };

} // namespace planets
