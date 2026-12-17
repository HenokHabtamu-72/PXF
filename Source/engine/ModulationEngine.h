#pragma once

#include "Common.h"
#include "Params.h"
#include "ParamView.h"

namespace planets
{
// --------------------------------------------------------------------------------------------
/** Recorded motion: kNumMotionLanes curves of kPoints values in [0,1].
    Double-buffered. The message thread (preset loads, edits, clearing) and the audio thread
    (a finished recording) both publish through one try-lock, so the audio thread never waits:
    when the lock is busy it simply tries again on the next control block. */
class MotionStore
{
public:
    static constexpr int kPoints = 256;

    MotionStore();

    // message thread ------------------------------------------------------------------------
    void setLane (int lane, const std::vector<float>& points);
    void clearLane (int lane);
    std::vector<float> getLane (int lane) const;
    juce::String toString() const;
    void fromString (const juce::String& s);

    // any thread ----------------------------------------------------------------------------
    bool hasData (int lane) const noexcept { return has[(size_t) lane].load (std::memory_order_acquire) != 0; }
    const float* table (int lane) const noexcept
    {
        return tab[(size_t) lane][(size_t) cur[(size_t) lane].load (std::memory_order_acquire)].data();
    }
    /** Linear read of a curve at phase 0..1. */
    static float read (const float* t, float phase) noexcept;

    // audio thread --------------------------------------------------------------------------
    /** Publishes a finished recording; false when the store is busy (retry later). */
    bool tryPublish (int lane, const float* points) noexcept;

    std::atomic<int> version { 0 };

private:
    bool publish (int lane, const float* points, bool mayWait) noexcept;

    std::array<std::array<std::array<float, kPoints>, 2>, kNumMotionLanes> tab {};
    std::array<std::atomic<int>, kNumMotionLanes> cur, has;
    std::atomic<int> busy { 0 };
};

// --------------------------------------------------------------------------------------------
/** Per-voice state of the extra modulators. */
struct ModVoiceState
{
    float motionPhase[kNumMotionLanes] {};
    float motionVal[kNumMotionLanes] {};
    float follow = 0.0f;           // follower (voice mode)
    float level = 0.0f;            // this voice's output level over the last control block
    float intervalSemis = 0.0f;    // played interval from the previous note
    float filterFmFc[kNumFilters] {};   // last audio-rate modulated cutoff per filter (0 = none)
    bool fresh = true;
};

/** Extra modulation sources: recorded motion lanes, the gravity pair (a chaotic attractor with
    one stability knob), an envelope follower, playing energy and the played interval.
    One per engine; everything here is realtime-safe (no locks, no allocation). */
class ModulationGlobal
{
public:
    ModulationGlobal();

    void prepare (float sampleRate) noexcept;
    void reset() noexcept;

    /** Before the global matrix pass: write the current global source values into src[kNumModSrc]. */
    void writeGlobalSources (float* src) noexcept;
    /** After LFOs and orbits: advance the global modulators by dt seconds. src holds this block's
        global source values (inputs for the motion recorder). */
    void advanceGlobal (const ParamView& pv, const float* src, float dt, double bpm, double ppq, bool playing) noexcept;

    /** A voice started. */
    void voiceStart (ModVoiceState& st, int note, float velocity) noexcept;
    /** Per voice, after envelopes and LFOs, before the voice matrix pass: write source values into
        src (globalSrc holds this block's global values). */
    void voiceSources (ModVoiceState& st, float* src, const float* globalSrc, const ParamView& pv, float dt) noexcept;
    /** Per voice, after the amp stage: the voice's own output for the follower. */
    void voiceOutput (ModVoiceState& st, const float* L, const float* R, const float* amp, int n) noexcept;
    /** After the master stage: the mix level for the follower's mix mode. */
    void mixOutput (float rms) noexcept { mixLevel = rms; }

    MotionStore motion;

    // Lab page -> audio thread ---------------------------------------------------------------
    std::atomic<float> padX { 0.5f }, padY { 0.5f };
    enum RecordRequest { reqNone = 0, reqArm, reqStart, reqStop };
    std::array<std::atomic<int>, kNumMotionLanes> recordRequest;

    // audio thread -> Lab page ---------------------------------------------------------------
    enum RecordState { recIdle = 0, recArmed, recRecording };
    std::array<std::atomic<int>, kNumMotionLanes> recState;
    std::array<std::atomic<float>, kNumMotionLanes> recProgress, dispMotion, dispPhase;
    std::atomic<float> dispChaosX { 0.5f }, dispChaosY { 0.5f }, dispChaosZ { 0.5f };
    std::atomic<float> dispFollow { 0.0f }, dispEnergy { 0.0f }, dispInterval { 0.5f };
    std::atomic<int> dispVoices { 0 };

private:
    float inputValue (int lane, int input, const float* src) const noexcept;
    float laneSeconds (const ParamView& pv, int lane, double bpm) const noexcept;
    static float smoothCoef (float smooth, float dt) noexcept;

    float sr = 48000.0f;

    // motion
    struct Lane
    {
        double loopPhase = 0.0;
        float value = 0.0f;
        int state = 0;                 // RecordState
        float armBase = 0.0f;
        double recElapsed = 0.0;
        double recStartPhase = 0.0;
        int recLast = -1;
        bool pending = false;          // finished, waiting for the store's lock
        std::array<float, MotionStore::kPoints> buf {};
    };
    std::array<Lane, kNumMotionLanes> lanes {};
    std::array<float, kNumMotionLanes> liveValue {};
    std::array<int, kNumMotionLanes> laneMode {};
    std::array<double, kNumMotionLanes> laneLen {};
    std::array<float, kNumMotionLanes> laneSmooth {};

    // gravity pair (Thomas' cyclically symmetric attractor)
    double cx = 0.1, cy = 0.0, cz = -0.1;
    double meanX = 0.0, meanY = 0.0, meanZ = 0.0, varX = 1.0, varY = 1.0, varZ = 1.0;
    float chaosX = 0.5f, chaosY = 0.5f, chaosZ = 0.5f;
    bool chaosFresh = true;

    // follower, energy, interval
    float mixLevel = 0.0f, mixFollow = 0.0f;
    float followAtk = 0.01f, followRel = 0.25f, followGain = 2.0f;
    int followMode = 0;
    float energy = 0.0f, energyRise = 0.2f;
    int lastNote = -1;
};

} // namespace planets
