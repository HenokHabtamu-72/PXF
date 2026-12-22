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
    bool expo = false;                                  // true exponential segments, rate = 20 * curve
    float nA = 1.0f, nD = 1.0f, nR = 1.0f;              // 1 / (1 - exp (-rate)) per segment

    static float curveK (float c) noexcept { return std::exp2 (-clampf (c, -1.0f, 1.0f) * 4.0f); }
    static float incFor (float seconds, float sr) noexcept { return 1.0f / std::max (1.0f, seconds * sr); }

    void set (float delayS, float attackS, float holdS, float decayS, float sus, float releaseS,
              float aCurve, float dCurve, float rCurve, float sr, bool exponential = false) noexcept
    {
        expo = exponential;
        delayInc = incFor (delayS, sr);
        attackInc = incFor (attackS, sr);
        holdInc = incFor (holdS, sr);
        decayInc = incFor (decayS, sr);
        releaseInc = incFor (releaseS, sr);
        sustain = clamp01 (sus);
        if (expo)
        {
            auto setRate = [] (float c, float& k, float& norm)
            {
                k = 20.0f * clampf (c, -1.0f, 1.0f);
                norm = std::abs (k) < 0.001f ? 0.0f : 1.0f / (1.0f - std::exp (-k));
            };
            setRate (aCurve, kA, nA); setRate (dCurve, kD, nD); setRate (rCurve, kR, nR);
        }
        else { kA = curveK (aCurve); kD = curveK (dCurve); kR = curveK (rCurve); }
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
                value = startLevel + (1.0f - startLevel) * seg (pos, kA, nA);
                return value;
            case Hold:
                pos += holdInc * fn;
                if (pos >= 1.0f) { pos = 0.0f; stage = Decay; }
                value = 1.0f;
                return value;
            case Decay:
                pos += decayInc * fn;
                if (pos >= 1.0f) { pos = 0.0f; stage = Sustain; value = sustain; return value; }
                value = 1.0f - (1.0f - sustain) * seg (pos, kD, nD);
                return value;
            case Sustain:
                value += (1.0f - std::pow (0.998f, fn)) * (sustain - value);
                return value;
            case Release:
                pos += releaseInc * fn;
                if (pos >= 1.0f) { stage = Idle; value = 0.0f; return 0.0f; }
                value = startLevel * (1.0f - seg (pos, kR, nR));
                return value;
        }
        return value;
    }

    void kill() noexcept { stage = Idle; value = 0.0f; }
    bool isActive() const noexcept { return stage != Idle; }

    /** One segment's progress: the tension curve, or an exponential one. */
    inline float seg (float t, float k, float norm) const noexcept
    {
        if (! expo) return shape (t, k);
        return norm == 0.0f ? t : (1.0f - std::exp (-k * t)) * norm;
    }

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
                value = startLevel + (1.0f - startLevel) * seg (pos, kA, nA);
                return value;
            case Hold:
                pos += holdInc;
                if (pos >= 1.0f) { pos = 0.0f; stage = Decay; }
                value = 1.0f;
                return value;
            case Decay:
                pos += decayInc;
                if (pos >= 1.0f) { pos = 0.0f; stage = Sustain; value = sustain; return value; }
                value = 1.0f - (1.0f - sustain) * seg (pos, kD, nD);
                return value;
            case Sustain:
                value += 0.002f * (sustain - value);   // follow modulated sustain smoothly
                return value;
            case Release:
                pos += releaseInc;
                if (pos >= 1.0f) { stage = Idle; value = 0.0f; return 0.0f; }
                value = startLevel * (1.0f - seg (pos, kR, nR));
                return value;
        }
        return value;
    }
};

// --------------------------------------------------------------------------------------------
// LFO state (used per voice for retrig/envelope modes, globally for free mode)
// --------------------------------------------------------------------------------------------
/** Points on the Lorenz and Rossler attractors, used to (re)start the chaotic LFO types at a
    repeatable place: the LFO phase knob picks the seed. Built once (warm() from prepare). */
struct AttractorSeeds
{
    static constexpr int kNum = 64;
    float lorenz[kNum][3] {};
    float rossler[kNum][3] {};

    AttractorSeeds() noexcept
    {
        double x = 1.0, y = 1.0, z = 1.0;
        const double h = 0.004;
        for (int i = 0, k = 0; k < kNum; ++i)
        {
            const double dx = 10.0 * (y - x), dy = x * (28.0 - z) - y, dz = x * y - (8.0 / 3.0) * z;
            const double mx = x + 0.5 * h * dx, my = y + 0.5 * h * dy, mz = z + 0.5 * h * dz;
            x += h * 10.0 * (my - mx); y += h * (mx * (28.0 - mz) - my); z += h * (mx * my - (8.0 / 3.0) * mz);
            if (i >= 5000 && (i - 5000) % 93 == 0) { lorenz[k][0] = (float) x; lorenz[k][1] = (float) y; lorenz[k][2] = (float) z; ++k; }
        }
        x = 1.0; y = 0.0; z = 0.0;
        const double hr = 0.02;
        for (int i = 0, k = 0; k < kNum; ++i)
        {
            const double dx = -y - z, dy = x + 0.2 * y, dz = 0.2 + z * (x - 5.7);
            const double mx = x + 0.5 * hr * dx, my = y + 0.5 * hr * dy, mz = z + 0.5 * hr * dz;
            x += hr * (-my - mz); y += hr * (mx + 0.2 * my); z += hr * (0.2 + mz * (mx - 5.7));
            if (i >= 5000 && (i - 5000) % 187 == 0) { rossler[k][0] = (float) x; rossler[k][1] = (float) y; rossler[k][2] = (float) z; ++k; }
        }
    }

    static const AttractorSeeds& get() noexcept { static const AttractorSeeds s; return s; }
};

struct LfoState
{
    enum Type { tShape = 0, tSampleHold, tSmoothRandom, tDrift, tLorenz, tRossler, tBrownian, tMarkov, tEvolve };

    double phase = 0.0;
    float raw = 0.0f;
    float smoothed = 0.0f;
    float shCur = 0.5f, shPrev = 0.5f, shNext = 0.5f;
    float drift = 0.5f, driftVel = 0.0f;
    float age = 0.0f;           // seconds since note-on (delay / rise)
    bool finished = false;      // envelope mode reached the end
    bool first = true;
    Rng rng { freshSeed() };

    // types 4-8: the engine sets chaos (the LFO's Chaos knob) before each advance
    float chaos = 0.5f;
    float ax = 0.0f, ay = 0.0f, az = 0.0f;   // attractor position
    int attractor = -1;                      // which attractor ax/ay/az belong to (-1 = reseed)
    int seedIndex = 0;
    float walk = 0.5f;                       // Brownian
    int markov = 0;                          // Markov state 0..7
    float gene[4] {};                        // Evolve: slow random walks that reshape the drawn curve

    /** Builds the attractor seed tables (call off the audio thread, e.g. from prepare). */
    static void warm() noexcept { (void) AttractorSeeds::get(); }

    void reset (float phaseOffset) noexcept
    {
        phase = phaseOffset;
        age = 0.0f;
        finished = false;
        first = true;
        shPrev = shCur = shNext = rng.next01();
        seedIndex = juce::jlimit (0, AttractorSeeds::kNum - 1, (int) (phaseOffset * (float) AttractorSeeds::kNum));
        attractor = -1;
        walk = 0.5f;
        markov = 0;
        for (auto& g : gene) g = 0.0f;
    }

    static inline float tableAt (const float* table, float p) noexcept
    {
        const float x = clamp01 (p) * (float) (kLfoTableSize - 1);
        const int i = std::min ((int) x, kLfoTableSize - 2);
        const float t = x - (float) i;
        return table[i] + t * (table[i + 1] - table[i]);
    }

    void seedAttractor (int type) noexcept
    {
        const auto& s = AttractorSeeds::get();
        const float* p = type == tLorenz ? s.lorenz[seedIndex] : s.rossler[seedIndex];
        ax = p[0]; ay = p[1]; az = p[2];
        attractor = type;
    }

    /** Lorenz flow; chaos sets rho (25: lazy lobes, 60: restless switching). One output cycle is one loop. */
    float lorenz (double freq, double dt) noexcept
    {
        const float rho = 25.0f + 35.0f * clamp01 (chaos);
        if (! finished)
        {
            const float sim = (float) (freq * dt) * (0.80f - 0.0092f * (rho - 25.0f));
            const int steps = juce::jlimit (1, 24, (int) std::ceil (sim / 0.005f));
            const float h = std::min (sim / (float) steps, 0.012f);
            constexpr float sigma = 10.0f, beta = 8.0f / 3.0f;
            for (int k = 0; k < steps; ++k)
            {
                const float dx = sigma * (ay - ax), dy = ax * (rho - az) - ay, dz = ax * ay - beta * az;
                const float mx = ax + 0.5f * h * dx, my = ay + 0.5f * h * dy, mz = az + 0.5f * h * dz;
                ax += h * sigma * (my - mx);
                ay += h * (mx * (rho - mz) - my);
                az += h * (mx * my - beta * mz);
            }
            if (! (std::abs (ax) + std::abs (ay) + std::abs (az) < 1.0e3f)) seedAttractor (tLorenz);
        }
        const float xc = std::sqrt ((8.0f / 3.0f) * (rho - 1.0f));
        return 0.5f + 0.5f * std::tanh (ax / (1.6f * xc));
    }

    /** Rossler flow; chaos sets c: a clean loop at 0, period doubling around 30 %, chaos above ~50 %. */
    float rossler (double freq, double dt) noexcept
    {
        const float c = 2.5f + 3.5f * clamp01 (chaos);
        if (! finished)
        {
            const float sim = (float) (freq * dt) * 5.9f;
            const int steps = juce::jlimit (1, 24, (int) std::ceil (sim / 0.04f));
            const float h = std::min (sim / (float) steps, 0.06f);
            constexpr float a = 0.2f, b = 0.2f;
            for (int k = 0; k < steps; ++k)
            {
                const float dx = -ay - az, dy = ax + a * ay, dz = b + az * (ax - c);
                const float mx = ax + 0.5f * h * dx, my = ay + 0.5f * h * dy, mz = az + 0.5f * h * dz;
                ax += h * (-my - mz);
                ay += h * (mx + a * my);
                az += h * (b + mz * (mx - c));
            }
            if (! (std::abs (ax) + std::abs (ay) + std::abs (az) < 1.0e3f)) seedAttractor (tRossler);
        }
        return 0.5f + 0.5f * clampf ((ax - 0.2f * c) / (1.8f * c), -1.0f, 1.0f);
    }

    /** Evolve: the drawn shape, warped, blended toward a drifting harmonic curve and contrast-bent by
        four slow random walks (time scale about twelve cycles). Chaos 0 plays the drawing untouched. */
    float evolve (const float* table, float p, double freq, double dt) noexcept
    {
        const float a = (float) std::min (1.0, freq * dt / 12.0);
        const float kick = 0.6f * std::sqrt (2.0f * a) * 0.57735f;
        for (auto& g : gene)
            g = clampf (g - g * a + kick * (rng.nextBi() + rng.nextBi() + rng.nextBi()), -1.5f, 1.5f);

        const float c = clamp01 (chaos);
        const float w = 0.8f * c * clampf (gene[0], -1.0f, 1.0f);
        const float pw = p + w * std::sin (kTwoPi * p) * (1.0f / kTwoPi);
        const float v0 = tableAt (table, pw);
        const float hb = 0.5f + 0.5f * clampf (gene[2], -1.0f, 1.0f);
        const float hc = 0.5f + 0.5f * ((1.0f - hb) * std::sin (kTwoPi * p) + hb * std::sin (2.0f * kTwoPi * p + kPi * gene[2]));
        const float mix = c * (0.5f + 0.5f * clampf (gene[1], -1.0f, 1.0f));
        const float v = clamp01 (v0 + mix * (hc - v0));
        return std::pow (v, std::exp2 (clampf (gene[3], -1.0f, 1.0f) * c * 1.2f));
    }

    /** Advances by dt seconds at the given frequency and returns the raw value in [0,1]. */
    float advance (int type, const float* table, double freq, double dt, bool oneShot, float smooth) noexcept
    {
        age += (float) dt;
        bool wrapped = false;
        if (! finished)
        {
            const double before = phase;
            phase += freq * dt;
            if (phase >= 1.0)
            {
                if (oneShot) { phase = 1.0; finished = true; }
                else phase -= std::floor (phase);
                wrapped = before < 1.0;
                if (type != 0 && before < 1.0)
                {
                    shPrev = shNext;
                    shNext = rng.next01();
                    shCur = shPrev;
                }
            }
        }

        if ((type == tLorenz || type == tRossler) && attractor != type) seedAttractor (type);

        float v = 0.5f;
        const float p = (float) juce::jlimit (0.0, 1.0, phase);
        switch (type)
        {
            case tShape: v = tableAt (table, p); break;
            case tSampleHold: v = shPrev; break;   // sample & hold: value chosen at each cycle start
            case tSmoothRandom:
            {
                const float t = 0.5f - 0.5f * std::cos (kPi * p);
                v = shPrev + (shNext - shPrev) * t;
                break;
            }
            case tDrift:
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
            case tLorenz:  v = lorenz (freq, dt); break;
            case tRossler: v = rossler (freq, dt); break;
            case tBrownian:
            {
                // drunk walk: one step per cycle, step size grows with chaos, reflected at the edges
                if (wrapped)
                {
                    const float c = clamp01 (chaos);
                    walk += rng.nextBi() * (0.02f + 0.38f * c * std::sqrt (c));
                    if (walk < 0.0f) walk = -walk;
                    if (walk > 1.0f) walk = 2.0f - walk;
                    walk = clamp01 (walk);
                }
                v = walk;
                break;
            }
            case tMarkov:
            {
                // eight states taken from the drawn shape; each cycle moves one state on, chaos widens
                // the jumps (backwards, repeats, skips) with triangular transition probabilities
                if (wrapped)
                {
                    const float tri = 0.5f * (rng.nextBi() + rng.nextBi());
                    const int d = 1 + (int) std::lround (tri * clamp01 (chaos) * 4.8f);
                    markov = ((markov + d) % 8 + 8) % 8;
                }
                v = tableAt (table, ((float) markov + 0.5f) * 0.125f);
                break;
            }
            case tEvolve: v = evolve (table, p, freq, dt); break;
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
