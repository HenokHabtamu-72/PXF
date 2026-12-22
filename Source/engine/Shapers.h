#pragma once

#include "Common.h"

namespace planets
{
/** Waveshaping curves shared by the oscillator warps and the Drive effect.
    setup() turns the amount (0..1) into the constants of one curve, tick() shapes one sample. */
struct Shaper
{
    enum Type
    {
        tube = 0, softClip, hardClip, diode1, diode2, linearFold, sineFold, zeroSquare, asym,
        rectify, sineShaper, stomp, tape, softSat, kNumTypes
    };

    int type = -1;
    float a = 0.0f, g = 1.0f, k = 0.0f;

    void setup (int newType, float amount) noexcept
    {
        type = newType;
        a = clamp01 (amount);
        switch (type)
        {
            case tube:       k = std::min (a, 0.988f); break;
            case softClip:   g = 1.0f + 3.0f * a * a * a; break;
            case hardClip:   g = 1.0f + 4.0f * a * a * a; break;
            case diode1:     g = 0.009f + 0.055f * std::pow (1.0f - a, 1.2f); k = 1.015f + 0.05f * (1.0f - a); break;
            case diode2:     g = 1.0f + 20.0f * a; break;
            case linearFold:
            case sineFold:   g = 1.0f + 2090.0f * a * a * a; break;
            case asym:       g = 1.0f + 22.0f * std::pow (a, 1.75f); break;
            case rectify:    g = 1.0f + 20.0f * a * a; break;
            case sineShaper: g = 1.5f + 168.0f * std::pow (a, 2.3f); break;
            case stomp:      g = 1.0f + 7.0f * a; break;
            case tape:       g = 1.0f + 3.0f * a; break;
            case softSat:    g = 1.0f + 16.0f * a * a; break;
            default: break;
        }
    }

    inline float tick (float x) const noexcept
    {
        const float s = std::abs (x);
        float y;
        switch (type)
        {
            case tube:      y = s / ((1.0f - k) + k * s + 1.0e-9f); break;
            case softClip:  { const float u = g * s; y = u <= 0.5f ? u : 0.5f + (u - 0.5f) / (0.5f + u); break; }
            case hardClip:  y = std::min (1.0f, g * s); break;
            case diode1:    y = s / (g + k * s); break;
            case diode2:    { const float u = g * s; y = u < 2.4f ? std::sin (1.045f * u) : 0.62f; break; }
            case linearFold:
            {
                float w = g * x * 0.25f + 0.25f;
                w -= std::floor (w);
                return 1.0f - 4.0f * std::abs (w - 0.5f);
            }
            case sineFold:  { const float u = g * s; y = u < 0.9f ? u : 0.95f * std::sin (1.41f * u); break; }
            case zeroSquare:
            {
                const float v = a + s;
                y = v < 0.55f ? v : 0.55f + 0.43f * fastTanh ((v - 0.55f) / 0.43f);
                if (s < 1.0e-6f) return 0.0f;
                break;
            }
            case asym:
            {
                const float u = g * s;
                if (x < 0.0f) return -fastTanh (u * 0.935f);
                return 0.862f * fastTanh (u * 1.15f) * std::max (0.4f, 1.0f - 0.0185f * u);
            }
            case rectify:    return -std::min (1.0f, g * s);
            case sineShaper: { const float t = std::min (s, 1.5f); y = std::sin (g * t * (1.0f - 0.5f * t)); break; }
            case stomp:      { const float u = g * s; y = u < 0.8f ? u : std::min (1.0f, 0.8f + 0.2f * (u - 0.8f) / std::max (0.05f, g - 0.8f)); break; }
            case tape:
            {
                const float u = g * s;
                if (u < 0.6667f) { y = u; break; }
                const float t = std::min (1.0f, (u - 0.6667f) / std::max (0.05f, g - 0.6667f));
                y = 0.6667f + 0.3333f * (1.0f - (1.0f - t) * (1.0f - t));
                break;
            }
            case softSat:
            {
                const float u = g * s;
                y = u < 0.5f ? u : (u < 1.5f ? u - 0.5f * (u - 0.5f) * (u - 0.5f) : 1.0f);
                break;
            }
            default: return x;
        }
        return x < 0.0f ? -y : y;
    }

    static const juce::StringArray& names()
    {
        static const juce::StringArray a { "Tube Curve", "Soft Clip", "Hard Clip", "Diode 1", "Diode 2", "Linear Fold", "Round Fold",
                                           "Zero Square", "Asym Curve", "Full Rectify", "Sine Shaper", "Stomp Box", "Tape Curve", "Soft Sat" };
        return a;
    }
};

} // namespace planets
