#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace planets
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr double kTwoPiD = 6.28318530717958647692;

constexpr int kNumOsc      = 4;
constexpr int kNumFilters  = 3;
constexpr int kNumEnvs     = 4;
constexpr int kNumLfos     = 8;
constexpr int kNumOrbits   = 4;
constexpr int kNumMacros   = 8;
constexpr int kNumSlots    = 64;
constexpr int kMaxUnison   = 16;
constexpr int kMaxVoices   = 32;
constexpr int kVoicePool   = kMaxVoices + 8;   // extra slots so stolen voices can fade out
constexpr int kBlock       = 32;               // control-rate sub-block
constexpr int kMaxPartials = 64;
constexpr int kMaxGrains   = 16;
constexpr int kLfoTableSize = 2048;

inline float clamp01 (float x) noexcept               { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float clampf (float x, float lo, float hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerpf (float a, float b, float t) noexcept { return a + (b - a) * t; }

inline float fastTanh (float x) noexcept
{
    // Pade-style approximation, accurate to ~1e-3 and saturating smoothly to +-1.
    if (x > 4.97f)  return 1.0f;
    if (x < -4.97f) return -1.0f;
    const float x2 = x * x;
    const float a  = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float b  = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return a / b;
}

inline float softClip (float x) noexcept
{
    // cubic soft clip, unity slope at 0, hard limit at |x| >= 1.5
    if (x > 1.5f)  return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - (4.0f / 27.0f) * x * x * x;
}

inline float semitonesToRatio (float st) noexcept { return std::exp2 (st * (1.0f / 12.0f)); }
inline float noteToHz (float note) noexcept       { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }
inline float dbToGain (float db) noexcept         { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept          { return g > 1.0e-6f ? 20.0f * std::log10 (g) : -120.0f; }

/** Curve used by envelopes and LFO segments: t in [0,1], c in [-1,1].
    c = 0 is linear, c > 0 rises quickly then flattens, c < 0 starts slowly. */
inline float tensionCurve (float t, float c) noexcept
{
    if (c > -0.001f && c < 0.001f) return t;
    const float k = std::exp2 (-c * 4.0f);   // 1/16 .. 16
    const float d = t + k * (1.0f - t);
    return d > 1.0e-9f ? t / d : 0.0f;
}

/** Tiny fast PRNG (xorshift32). */
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 0x9E3779B9u) noexcept : s (seed ? seed : 1u) {}
    void seed (uint32_t v) noexcept { s = v ? v : 1u; }
    inline uint32_t nextU() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float next01() noexcept    { return (float) (nextU() >> 8) * (1.0f / 16777216.0f); }
    inline float nextBi() noexcept    { return next01() * 2.0f - 1.0f; }
};

/** Global (process-wide) seed source so each voice/instance decorrelates. */
inline uint32_t freshSeed() noexcept
{
    static std::atomic<uint32_t> counter { 0x1234567u };
    uint32_t v = counter.fetch_add (0x9E3779B9u) ^ 0xA5A5A5A5u;
    v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; v ^= v >> 16;
    return v ? v : 1u;
}

/** Equal-power pan: p in [-1, 1]. */
inline void panGains (float p, float& l, float& r) noexcept
{
    const float a = (clampf (p, -1.0f, 1.0f) + 1.0f) * (kPi * 0.25f);
    l = std::cos (a) * 1.41421356f;
    r = std::sin (a) * 1.41421356f;
}

/** One-pole smoother for control values. */
struct Smoother
{
    float y = 0.0f, coef = 0.0f;
    void setTime (float seconds, float rate) noexcept
    {
        coef = seconds <= 0.0f ? 0.0f : std::exp (-1.0f / (seconds * rate));
    }
    void reset (float v) noexcept { y = v; }
    inline float process (float x) noexcept { y = x + coef * (y - x); return y; }
};

/** Musical tempo divisions shared by LFOs, delays, arp, gate, orbits. */
struct TempoDiv
{
    static const juce::StringArray& names()
    {
        static const juce::StringArray n { "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                           "1/4T", "1/4", "1/4D", "1/2T", "1/2", "1/2D", "1 bar", "2 bars", "3 bars",
                                           "4 bars", "6 bars", "8 bars", "12 bars", "16 bars", "32 bars" };
        return n;
    }
    /** Length of a division in quarter notes (beats). */
    static double beats (int index)
    {
        static const double b[] = { 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 1.0 / 4, 3.0 / 8, 1.0 / 3, 1.0 / 2, 3.0 / 4,
                                    2.0 / 3, 1.0, 1.5, 4.0 / 3, 2.0, 3.0, 4.0, 8.0, 12.0,
                                    16.0, 24.0, 32.0, 48.0, 64.0, 128.0 };
        return b[juce::jlimit (0, (int) (sizeof (b) / sizeof (b[0])) - 1, index)];
    }
};

} // namespace planets
