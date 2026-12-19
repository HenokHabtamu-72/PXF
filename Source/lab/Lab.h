#pragma once
#include "../presets/Presets.h"

namespace planets::lab
{
struct Result
{
    Preset patch;
    float loss = 0;
    std::array<float, 48> envelope {};
};

struct Search
{
    Preset anchor;
    juce::File file;
    float amount = .3f;
    uint32_t seed = 1;
    std::atomic<bool> cancel { false }, done { false };
    std::atomic<float> progress { 0 };
    std::vector<Result> results;
    juce::String message;
    void run();
};

Preset morph (const Preset&, const Preset&, float t);
Preset mutate (const Preset&, float amount, Rng&);
}
