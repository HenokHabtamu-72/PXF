#pragma once

#include "Common.h"

namespace planets
{
struct ParamBuilder;

constexpr int kNumMotionLanes = 2;

/** Parameter indices of the extra modulation: per-LFO chaos, motion recorder lanes, the gravity
    pair (a chaotic attractor with one stability knob), the envelope follower, playing energy,
    note interval and the audio-rate filter modulation. Filled by registerModulationParams(),
    which ParamRegistry calls while building the registry. */
struct ModulationParamIdx
{
    std::array<int, kNumLfos> lfoChaos {};

    struct Lane { int mode = -1, input = -1, sync = -1, div = -1, time = -1, smooth = -1; };
    std::array<Lane, kNumMotionLanes> lane {};

    int chaosRate = -1, chaosSync = -1, chaosDiv = -1, chaosAmount = -1, chaosSmooth = -1;
    int followMode = -1, followAttack = -1, followRelease = -1, followGain = -1;
    int energyRise = -1, energyDecay = -1;
    int intervalRange = -1;

    std::array<int, kNumFilters> filtFmSrc {}, filtFmAmt {};
};

void registerModulationParams (ParamBuilder& b, ModulationParamIdx& ix);

namespace ModChoices
{
    /** How a motion lane plays: one shared loop, restarted by every note, or played once per note. */
    const juce::StringArray& motionModes();
    /** What a lane records. */
    const juce::StringArray& motionInputs();
    /** ModSrc a motion input records, or -1 / -2 for the Lab page's gesture pad X / Y. */
    int motionInputSource (int input) noexcept;
    /** Envelope follower: each voice follows itself, or every voice follows the whole mix. */
    const juce::StringArray& followModes();
    /** Audio-rate filter modulation sources. */
    const juce::StringArray& filterFmSources();
}

enum MotionMode { motLoop = 0, motRetrig, motOneShot };

} // namespace planets
