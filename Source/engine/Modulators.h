#pragma once

#include "Common.h"

namespace planets
{
// --------------------------------------------------------------------------------------------
// DAHDSR envelope with per-segment tension curves. Advanced per sample.
// --------------------------------------------------------------------------------------------
struct Envelope
{
    enum Stage { Idle, Delay, Attack, Hold, Decay, Sustain, Release };

    Stage stage = Idle;
    float value = 0.0f;
    float pos = 0.0f;           // progress 0..1 through the current stage
    float startLevel = 0.0f;    // level when the current stage began
    // per-block settings (in samples / normalised)
    float delayInc = 1.0f, attackInc = 1.0f, holdInc = 1.0f, decayInc = 1.0f, releaseInc = 1.0f;
    float sustain = 1.0f, kA = 1.0f, kD = 1.0f, kR = 1.0f;

    static float curveK (float c) noexcept { return std::exp2 (-clampf (c, -1.0f, 1.0f) * 4.0f); }
    static float incFor (float seconds, float sr) noexcept { return 1.0f / std::max (1.0f, seconds * sr); }

    void set (float delayS, float attackS, float holdS, float decayS, float sus, float releaseS,
              float aCurve, float dCurve, float rCurve, float sr) noexcept
    {
        delayInc = incFor (delayS, sr);
        attackInc = incFor (attackS, sr);
        holdInc = incFor (holdS, sr);
        decayInc = incFor (decayS, sr);
        releaseInc = incFor (releaseS, sr);
        sustain = clamp01 (sus);
        kA = curveK (aCurve); kD = curveK (dCurve); kR = curveK (rCurve);
    }

    void noteOn (bool fromCurrent) noexcept
    {
        startLevel = fromCurrent ? value : 0.0f;
        if (! fromCurrent) value = 0.0f;
        pos = 0.0f;
        stage = delayInc < 1.0f ? Delay : Attack;
    }

    void noteOff() noexcept
    {
        if (stage == Idle) return;
        startLevel = value;
        pos = 0.0f;
        stage = Release;
    }

    /** Advances n samples at once (control-rate use for modulation envelopes). */
    inline float nextN (int n) noexcept
    {
        const float fn = (float) n;
        switch (stage)
        {
            case Idle: return 0.0f;
            case Delay:
                pos += delayInc * fn;
                if (pos >= 1.0f) { pos = 0.0f; stage = Attack; }
                value = startLevel;
                return value;
            case Attack:
                pos += attackInc * fn;
                if (pos >= 1.0f) { pos = 0.0f; value = 1.0f; stage = holdInc < 1.0f ? Hold : Decay; return value; }
                value = startLevel + (1.0f - startLevel) * shape (pos, kA);
                return value;
            case Hold:
                pos += holdInc * fn;
                if (pos >= 1.0f) { pos = 0.0f; stage = Decay; }
                value = 1.0f;
                return value;
            case Decay:
                pos += decayInc * fn;
                if (pos >= 1.0f) { pos = 0.0f; stage = Sustain; value = sustain; return value; }
                value = 1.0f - (1.0f - sustain) * shape (pos, kD);
                return value;
            case Sustain:
                value += (1.0f - std::pow (0.998f, fn)) * (sustain - value);
                return value;
            case Release:
                pos += releaseInc * fn;
                if (pos >= 1.0f) { stage = Idle; value = 0.0f; return 0.0f; }
                value = startLevel * (1.0f - shape (pos, kR));
                return value;
        }
        return value;
    }

    void kill() noexcept { stage = Idle; value = 0.0f; }
    bool isActive() const noexcept { return stage != Idle; }

    static inline float shape (float t, float k) noexcept
    {
        const float d = t + k * (1.0f - t);
        return d > 1.0e-9f ? t / d : 0.0f;
    }

    inline float next() noexcept
    {
        switch (stage)
        {
            case Idle: return 0.0f;
            case Delay:
                pos += delayInc;
                if (pos >= 1.0f) { pos = 0.0f; stage = Attack; }
                value = startLevel;
                return value;
            case Attack:
                pos += attackInc;
                if (pos >= 1.0f) { pos = 0.0f; value = 1.0f; stage = holdInc < 1.0f ? Hold : Decay; return value; }
                value = startLevel + (1.0f - startLevel) * shape (pos, kA);
                return value;
            case Hold:
                pos += holdInc;
                if (pos >= 1.0f) { pos = 0.0f; stage = Decay; }
                value = 1.0f;
                return value;
            case Decay:
                pos += decayInc;
                if (pos >= 1.0f) { pos = 0.0f; stage = Sustain; value = sustain; return value; }
                value = 1.0f - (1.0f - sustain) * shape (pos, kD);
                return value;
            case Sustain:
                value += 0.002f * (sustain - value);   // follow modulated sustain smoothly
                return value;
            case Release:
                pos += releaseInc;
                if (pos >= 1.0f) { stage = Idle; value = 0.0f; return 0.0f; }
                value = startLevel * (1.0f - shape (pos, kR));
                return value;
        }
        return value;
    }
};

// --------------------------------------------------------------------------------------------
// LFO state (used per voice for retrig/envelope modes, globally for free mode)
// --------------------------------------------------------------------------------------------
struct LfoState
{
    double phase = 0.0;
    float raw = 0.0f;
    float smoothed = 0.0f;
    float shCur = 0.5f, shPrev = 0.5f, shNext = 0.5f;
    float drift = 0.5f, driftVel = 0.0f;
    float age = 0.0f;           // seconds since note-on (delay / rise)
    bool finished = false;      // envelope mode reached the end
    bool first = true;
    Rng rng { freshSeed() };

    void reset (float phaseOffset) noexcept
    {
        phase = phaseOffset;
        age = 0.0f;
        finished = false;
        first = true;
        shPrev = shCur = shNext = rng.next01();
    }

    /** Advances by dt seconds at the given frequency and returns the raw value in [0,1]. */
    float advance (int type, const float* table, double freq, double dt, bool oneShot, float smooth) noexcept
    {
        age += (float) dt;
        if (! finished)
        {
            const double before = phase;
            phase += freq * dt;
            if (phase >= 1.0)
            {
                if (oneShot) { phase = 1.0; finished = true; }
                else phase -= std::floor (phase);
                if (type != 0 && before < 1.0)
                {
                    shPrev = shNext;
                    shNext = rng.next01();
                    shCur = shPrev;
                }
            }
        }

        float v = 0.5f;
        const float p = (float) juce::jlimit (0.0, 1.0, phase);
        switch (type)
        {
            case 0:
            {
                const float x = p * (float) (kLfoTableSize - 1);
                const int i = std::min ((int) x, kLfoTableSize - 2);
                const float t = x - (float) i;
                v = table[i] + t * (table[i + 1] - table[i]);
                break;
            }
            case 1: v = shPrev; break;   // sample & hold: value chosen at each cycle start
            case 2:
            {
                const float t = 0.5f - 0.5f * std::cos (kPi * p);
                v = shPrev + (shNext - shPrev) * t;
                break;
            }
            case 3:
            {
                // drift: random walk with momentum, speed scales with frequency
                const float k = (float) std::min (1.0, freq * dt * 4.0);
                driftVel += (rng.nextBi() * 0.6f - driftVel * 0.15f) * k;
                drift += driftVel * k * 0.25f;
                if (drift < 0.0f) { drift = 0.0f; driftVel = std::abs (driftVel); }
                if (drift > 1.0f) { drift = 1.0f; driftVel = -std::abs (driftVel); }
                v = drift;
                break;
            }
            default: break;
        }

        raw = v;
        if (first) { smoothed = v; first = false; }
        if (smooth > 0.0f)
        {
            const float tau = smooth * smooth * 0.5f + 1.0e-4f;
            const float c = std::exp (-(float) dt / tau);
            smoothed = v + c * (smoothed - v);
        }
        else
            smoothed = v;
        return smoothed;
    }
};

// --------------------------------------------------------------------------------------------
// Orbit modulator: a moon on a Keplerian orbit. Outputs are normalised to [0,1].
// --------------------------------------------------------------------------------------------
struct OrbitState
{
    double phase = 0.0;          // mean anomaly in cycles
    float x = 0, y = 0, z = 0;   // orbital-plane position (planet at origin), z = depth toward viewer
    float sx = 0, sy = 0;        // projected screen position
    float distance = 0.5f, speed = 0.5f, eclipse = 0.0f;
    float out = 0.0f;

    void compute (float ecc, float tilt01, float phaseOffset, float planetSize, int outMode) noexcept
    {
        const double e = juce::jlimit (0.0, 0.95, (double) ecc);
        const double M = kTwoPiD * (phase + phaseOffset);
        double E = M + e * std::sin (M);
        for (int i = 0; i < 6; ++i)
            E -= (E - e * std::sin (E) - M) / (1.0 - e * std::cos (E));

        const double cx = std::cos (E) - e;
        const double cy = std::sqrt (1.0 - e * e) * std::sin (E);
        const double r = 1.0 - e * std::cos (E);
        const double incl = (double) tilt01 * 1.5707963;

        x = (float) cx;
        y = (float) cy;
        sx = (float) cx;
        sy = (float) (cy * std::sin (incl));
        z = (float) (cy * std::cos (incl));

        distance = e > 1.0e-3 ? (float) ((r - (1.0 - e)) / (2.0 * e)) : 0.5f;
        const double v = std::sqrt (std::max (0.0, 2.0 / r - 1.0));
        const double vmax = std::sqrt ((1.0 + e) / std::max (1.0e-6, 1.0 - e));
        const double vmin = std::sqrt ((1.0 - e) / (1.0 + e));
        speed = e > 1.0e-3 ? (float) ((v - vmin) / (vmax - vmin)) : 0.5f;

        const float d = std::sqrt (sx * sx + sy * sy);
        const float size = std::max (0.02f, planetSize);
        float g = clamp01 ((size - d) / (size * 0.45f));
        g = g * g * (3.0f - 2.0f * g);
        eclipse = z > 0.0f ? g : 0.0f;

        switch (outMode)
        {
            case 0:  out = clamp01 (0.5f + 0.5f * (float) (cx / (1.0 + e))); break;
            case 1:  out = clamp01 (0.5f + 0.5f * (float) (cy / std::max (1.0e-3, std::sqrt (1.0 - e * e)))); break;
            case 2:  out = clamp01 (distance); break;
            case 3:  out = clamp01 (speed); break;
            case 4:  out = eclipse; break;
            default: out = clamp01 (0.5f + 0.5f * (float) (z / (1.0 + e))); break;
        }
    }
};

/** Period multipliers for the orbit-resonance modes. */
inline float orbitLockRatio (int lockMode, int orbit) noexcept
{
    static const float ratios[5][4] = {
        { 1.0f, 1.0f, 1.0f, 1.0f },
        { 1.0f, 2.0f, 4.0f, 8.0f },
        { 1.0f, 2.0f, 3.0f, 4.0f },
        { 1.0f, 1.5f, 2.0f, 3.0f },
        { 1.0f, 1.618034f, 2.618034f, 4.236068f },
    };
    return ratios[juce::jlimit (0, 4, lockMode)][juce::jlimit (0, 3, orbit)];
}

/** LFO shape: a list of points, each with a curve for the segment that follows it. */
struct LfoPoint { float x, y, curve; };

inline void renderLfoShape (const std::vector<LfoPoint>& pts, float* table, int size)
{
    if (pts.size() < 2)
    {
        for (int i = 0; i < size; ++i) table[i] = 0.5f + 0.5f * std::sin (kTwoPi * (float) i / (float) (size - 1));
        return;
    }
    size_t seg = 0;
    for (int i = 0; i < size; ++i)
    {
        const float x = (float) i / (float) (size - 1);
        while (seg + 2 < pts.size() && x > pts[seg + 1].x) ++seg;
        const auto& a = pts[seg];
        const auto& b = pts[seg + 1];
        const float w = b.x - a.x;
        float t = w > 1.0e-6f ? clamp01 ((x - a.x) / w) : 1.0f;
        const float k = std::exp2 (-clampf (a.curve, -1.0f, 1.0f) * 4.0f);
        const float d = t + k * (1.0f - t);
        t = d > 1.0e-9f ? t / d : 0.0f;
        table[i] = clamp01 (a.y + (b.y - a.y) * t);
    }
}

} // namespace planets
