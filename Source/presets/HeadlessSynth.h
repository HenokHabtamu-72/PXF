#pragma once

#include "../engine/SynthEngine.h"
#include "Presets.h"

namespace planets
{
/** A complete Planets engine with its own parameter store, for offline rendering on a
    background thread: preset previews, preset evolution, sound matching.
    Use one instance per thread; never call it from the host's audio thread. */
class HeadlessSynth
{
public:
    HeadlessSynth();
    ~HeadlessSynth();

    void prepare (double sampleRate);
    double getSampleRate() const noexcept { return sampleRate; }

    /** Loads a full preset: parameters, modulation matrix, LFO shapes and FX order. */
    void load (const Preset& p);

    int numParams() const noexcept;
    void setParam (int index, float plainValue) noexcept;
    float getParam (int index) const noexcept;

    struct NoteEvent
    {
        int note = 60;
        float velocity = 0.8f;
        double start = 0.0;     // seconds
        double length = 1.0;    // seconds held
    };

    /** Resets the engine, plays the notes and renders 'seconds' of stereo audio (out is resized). */
    void render (juce::AudioBuffer<float>& out, const std::vector<NoteEvent>& notes, double seconds, double bpm = 120.0);

    /** One held note, released after holdSeconds. */
    void renderNote (juce::AudioBuffer<float>& out, int note, float velocity, double holdSeconds, double totalSeconds,
                     double bpm = 120.0);

    SynthEngine& engine() noexcept { return *eng; }

private:
    std::unique_ptr<std::atomic<float>[]> store;
    std::unique_ptr<SynthEngine> eng;
    double sampleRate = 48000.0;

    JUCE_DECLARE_NON_COPYABLE (HeadlessSynth)
};

} // namespace planets
