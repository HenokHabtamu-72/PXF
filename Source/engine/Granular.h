#pragma once

#include "Common.h"
#include <mutex>
#include <thread>
#include <condition_variable>

namespace planets
{
/** A mono buffer that grains read from. */
struct GrainSource
{
    std::vector<float> data;      // with 4 guard samples at the end
    float sampleRate = 48000.0f;
    float rootNote   = 48.0f;     // MIDI note that plays the buffer at its original speed
    juce::String name;
    std::vector<float> side;      // (left - right) / 2, same length as data; empty for mono sources
    float gain = 1.0f;            // level of the original file before it was normalised
    std::vector<int> slices;      // where each slice starts: the cue points of the file, or its onsets

    /** One recording of a multisampled instrument (.sfz) and the keys and velocities it answers to. */
    struct Zone
    {
        std::shared_ptr<const GrainSource> source;
        int loKey = 0, hiKey = 127, loVel = 0, hiVel = 127;
        float gain = 1.0f, velTrack = 0.0f;
        float loopStart = 0.0f, loopEnd = 0.0f, loopFade = 0.0f;   // 0..1 of the recording; no loop when both are 0
    };
    std::vector<Zone> zones;      // empty for a single sample

    /** The recording for a key: velocity falls back to the nearest layer, keys outside every zone are silent. */
    const Zone* zoneFor (int note, int velocity) const noexcept
    {
        const Zone* best = nullptr;
        int cost = 1 << 20;
        for (const auto& z : zones)
        {
            if (note < z.loKey || note > z.hiKey) continue;
            const int away = velocity < z.loVel ? z.loVel - velocity : velocity > z.hiVel ? velocity - z.hiVel : 0;
            if (away < cost) { cost = away; best = &z; }
        }
        return best;
    }

    int length() const noexcept { return (int) data.size() - 4; }
};

/** Shared library of built-in grain sources (synthesised textures and planet surfaces). */
class GrainSourceBank
{
public:
    GrainSourceBank();
    ~GrainSourceBank();

    static const juce::StringArray& sourceNames();
    static constexpr int kUserSource = 0;
    static int numTextures();
    static int firstPlanetSource() { return 1 + numTextures(); }

    /** Lock-free; nullptr until built (and queues the build). Index 0 (user) always returns nullptr. */
    const GrainSource* get (int index) noexcept
    {
        if (index <= 0 || index >= (int) sources.size()) return nullptr;
        if (auto* s = sources[(size_t) index].load (std::memory_order_acquire))
            return s;
        if (! requested[(size_t) index].exchange (true))
        {
            pending.store (true);
            cv.notify_one();
        }
        return nullptr;
    }

    const GrainSource* ensure (int index);

    /** Loads an audio file into a grain source (mono, resampled view kept at file rate). */
    static std::unique_ptr<GrainSource> loadFile (const juce::File& file, juce::String& error);

private:
    std::unique_ptr<GrainSource> build (int index) const;
    void workerLoop();

    std::vector<std::atomic<GrainSource*>> sources;
    std::vector<std::unique_ptr<GrainSource>> owned;
    std::vector<std::atomic<bool>> requested;
    std::mutex buildMutex, qMutex;
    std::condition_variable cv;
    std::atomic<bool> pending { false }, quit { false };
    std::thread worker;
};

} // namespace planets
