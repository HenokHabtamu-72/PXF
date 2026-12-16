#pragma once

#include "HeadlessSynth.h"

namespace planets
{
/**
    Hover audition for the preset browser.

    A background thread renders a short phrase of a preset with its own HeadlessSynth (a few
    milliseconds per preset) and keeps the most recent renders. The audio thread mixes the rendered
    clip into the plugin's output with short fades, on top of whatever the user is playing.

    Clips reach the audio thread through a lock-free FIFO. Every clip the audio thread can see is
    also held by the cache or the retire list, so the audio thread never frees memory; the message
    thread drops a retired clip once nothing else holds it.

    Threads: prepare() and process() on the audio thread, everything else on the message thread.
*/
class PreviewPlayer : private juce::Timer
{
public:
    PreviewPlayer();
    ~PreviewPlayer() override;

    // ------------------------------------------------------------------ audio thread
    void prepare (double sampleRate, int maxBlockSize) noexcept;
    /** Adds the preview (if one is playing) to buffer. */
    void process (juce::AudioBuffer<float>& buffer) noexcept;

    // ------------------------------------------------------------------ message thread
    /** Renders the preset in the background so a later play() starts at once. */
    void prefetch (const Preset& p);
    /** Plays the preset's preview as soon as it is rendered, crossfading from the current one. */
    void play (const Preset& p);
    /** Fades the preview out. */
    void stop();

    /** True while the preview of this preset is wanted (requested and not stopped). */
    bool isWanted (const Preset& p) const;
    /** True while the audio thread is playing a preview. */
    bool isSounding() const noexcept { return sounding.load (std::memory_order_relaxed); }

    void setEnabled (bool on);
    bool isEnabled() const noexcept { return enabled; }
    void setGainDb (float db) noexcept;
    float getGainDb() const noexcept;

    /** Hands finished renders to the audio thread and frees clips nothing uses any more.
        Called by an internal timer while previews are active; offline tools call it directly. */
    void pump();

    /** The notes a preview plays (by category; presets with the arpeggiator on hold a chord). */
    static std::vector<HeadlessSynth::NoteEvent> phraseFor (const Preset& p, double& seconds);
    /** Renders a preview clip on the calling thread (any thread except the audio thread). */
    static void renderClip (HeadlessSynth& synth, const Preset& p, double sampleRate, juce::AudioBuffer<float>& out);
    /** Cache identity: the preset key, plus the file time for user presets (re-saved = re-rendered). */
    static juce::String cacheKey (const Preset& p);

    // ------------------------------------------------------------------ diagnostics
    bool isCached (const Preset& p) const;
    int numCached() const;
    int numRetiring() const;
    int numRendered() const noexcept { return rendered.load(); }

    struct Clip : public juce::ReferenceCountedObject
    {
        using Ptr = juce::ReferenceCountedObjectPtr<Clip>;
        juce::String key;
        double sampleRate = 48000.0;
        juce::AudioBuffer<float> audio;
    };

private:
    class Worker;
    struct Request { Preset preset; juce::String key; double sampleRate = 48000.0; };

    void timerCallback() override { pump(); }
    void request (const Preset& p);
    bool takeRequest (Request& r);
    Clip::Ptr findCached (const juce::String& key, double sampleRate) const;
    void addToCache (Clip::Ptr c);
    bool push (int type, Clip* c);
    double renderRate() const noexcept;

    // ---- shared with the worker
    mutable juce::CriticalSection lock;
    std::vector<Request> queue;                // newest last
    std::vector<Clip::Ptr> cache;              // most recently used last
    std::vector<Clip::Ptr> retiring;           // evicted, maybe still on the audio thread
    std::unique_ptr<Worker> worker;
    std::atomic<int> rendered { 0 };

    // ---- message thread
    juce::String wantKey;
    bool wantPlay = false, wantSent = false, enabled = true;

    // ---- audio thread handoff
    enum { cmdPlay = 1, cmdStop = 2 };
    struct Command { int type = 0; Clip::Ptr clip; };
    static constexpr int kFifoSize = 32;
    juce::AbstractFifo fifo { kFifoSize };
    std::array<Command, kFifoSize> commands;

    struct Voice
    {
        Clip::Ptr clip;
        double pos = 0.0, inc = 1.0;
        float gain = 0.0f, step = 0.0f;   // fade: gain moves by step per sample, towards 1 or 0
    };
    Voice current, fading;
    std::atomic<double> hostRate { 0.0 };
    std::atomic<float> targetGain { 0.5f };
    float smoothGain = 0.5f;
    std::atomic<bool> sounding { false };

    static constexpr int kMaxCached = 16;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PreviewPlayer)
};

} // namespace planets
