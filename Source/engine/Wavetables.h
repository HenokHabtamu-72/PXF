#pragma once

#include "Common.h"
#include "SpectralSource.h"
#include <complex>
#include <mutex>
#include <thread>
#include <condition_variable>

namespace planets
{
/** Small radix-2 complex FFT (unnormalised both ways). Used only off the audio thread. */
void fftInPlace (std::vector<std::complex<double>>& a, bool inverse);

/** A band-limited wavetable: N frames, each stored at 11 mip levels (one per octave). */
class Wavetable
{
public:
    static constexpr int kBaseSize  = 2048;
    static constexpr int kNumLevels = 11;
    static constexpr int kMaxHarm   = kBaseSize / 2 - 1;

    static constexpr int sizeForLevel (int level) noexcept
    {
        return (kBaseSize >> level) < 64 ? 64 : (kBaseSize >> level);
    }

    SpectralSource source;
    int numFrames = 0;
    juce::String name;

    const float* frame (int level, int f) const noexcept
    {
        return data[(size_t) level].data() + (size_t) f * (size_t) (sizeForLevel (level) + 1);
    }

    /** Picks the mip level whose harmonic content stays below Nyquist for this frequency. */
    static int levelForFrequency (float hz, float sampleRate) noexcept
    {
        const float maxHarm = 0.5f * sampleRate / std::max (hz, 1.0f);
        int level = 0;
        while (level < kNumLevels - 1 && (float) (1024 >> level) > maxHarm)
            ++level;
        return level;
    }

    /** Reads with linear interpolation; phase in [0,1). */
    static inline float read (const float* f, int size, float phase) noexcept
    {
        const float x = phase * (float) size;
        int i = (int) x;
        const float t = x - (float) i;
        i &= (size - 1);
        return f[i] + t * (f[i + 1] - f[i]);
    }

    /** Frames given as harmonic coefficients c[h] (h = 1..kMaxHarm), x(t) = Re sum c[h] e^{i 2 pi h t}. */
    void buildFromSpectra (const std::vector<std::vector<std::complex<double>>>& frames, bool normalisePerFrame);
    /** Frames given in the time domain (kBaseSize samples each). */
    void buildFromTimeDomain (const std::vector<std::vector<double>>& frames, bool normalisePerFrame);

private:
    std::array<std::vector<float>, kNumLevels> data;
};

/** Process-wide wavetable library, shared by all plugin instances. Tables are built on demand. */
class WavetableBank
{
public:
    WavetableBank();
    ~WavetableBank();

    static const juce::StringArray& tableNames();
    static int numBuiltIn();
    static int firstUser() { return tableNames().size() - 8; }
    static int firstPlanetTable() { return numBuiltIn(); }

    int size() const noexcept { return tableNames().size(); }

    /** Lock-free; returns nullptr if the table hasn't been built yet (and queues it). */
    const Wavetable* get (int index) noexcept
    {
        index = juce::jlimit (0, size() - 1, index);
        if (index >= firstUser()) return nullptr;
        if (auto* t = tables[(size_t) index].load (std::memory_order_acquire))
            return t;
        request (index);
        return nullptr;
    }

    /** Blocking build (message thread / loading). */
    const Wavetable* ensure (int index);

    void request (int index) noexcept;

private:
    void workerLoop();
    std::unique_ptr<Wavetable> build (int index) const;

    std::vector<std::atomic<Wavetable*>> tables;
    std::vector<std::unique_ptr<Wavetable>> owned;
    std::vector<std::atomic<bool>> requested;
    std::mutex buildMutex;
    std::mutex queueMutex;
    std::condition_variable queueCv;
    std::atomic<bool> pending { false };
    std::atomic<bool> quit { false };
    std::thread worker;
};

/** Loads a planet's grey height map (decoded from embedded PNG) as floats in [0,1]. */
struct HeightMap
{
    int width = 0, height = 0;
    std::vector<float> h;
    float at (int x, int y) const noexcept { return h[(size_t) (y * width + ((x % width + width) % width))]; }
};

HeightMap loadPlanetHeightMap (int planetIndex);

} // namespace planets
