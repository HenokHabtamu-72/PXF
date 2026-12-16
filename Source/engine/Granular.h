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
