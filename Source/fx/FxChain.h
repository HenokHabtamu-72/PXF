#pragma once

#include "../engine/Common.h"
#include "../engine/Params.h"
#include "../engine/ParamView.h"

namespace planets
{
struct FxContext
{
    float sr = 48000.0f;
    double bpm = 120.0;
    double ppq = 0.0;          // host position at the start of this block (quarter notes)
    bool playing = false;
    const float* noteHz = nullptr;  // currently sounding notes (for RINGS)
    int numNotes = 0;
};

/** Base class of every effect. Effects process stereo audio in place. */
class FxUnit
{
public:
    virtual ~FxUnit() = default;
    virtual void prepare (float sampleRate, int maxBlock) = 0;
    virtual void reset() = 0;
    /** p: resolved parameters (order as in Params.cpp), mix: 0..1 */
    virtual void process (float* L, float* R, int n, const float* p, float mix, const FxContext& ctx) noexcept = 0;
    virtual int latency() const noexcept { return 0; }
};

class FxChain
{
public:
    FxChain();
    ~FxChain();

    void prepare (float sampleRate, int maxBlock);
    void reset();
    /** Runs the main chain in place. Chains A and B (when given) run first and are added to its input. */
    void process (float* L, float* R, int n, const ParamView& pv, const FxContext& ctx,
                  float (*sends)[2][kBlock] = nullptr) noexcept;

    std::array<int, kNumFx> getOrder() const noexcept;
    void setOrder (const std::array<int, kNumFx>& o) noexcept;
    /** Moves the effect at slot 'from' to slot 'to'. */
    void move (int from, int to) noexcept;
    juce::String orderToString() const;
    void orderFromString (const juce::String& s);
    static std::array<int, kNumFx> defaultOrder() noexcept;

    /** Level meter per effect (post), for the rack display. */
    std::array<std::atomic<float>, kNumFx> activity;

private:
    std::array<std::unique_ptr<FxUnit>, kNumFx> units;
    std::array<std::atomic<int>, kNumFx> order;
    std::array<bool, kNumFx> wasOn {};
    float sr = 48000.0f;
    float dcX[3][2] {}, dcY[3][2] {}, dcR = 0.9992f;   // DC blocker on each chain input
};

} // namespace planets
