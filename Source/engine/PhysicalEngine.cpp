#include "PhysicalEngine.h"
#include "Oscillator.h"
#include "Params.h"

namespace planets
{
namespace
{
constexpr float kLn1000 = 6.9077553f;

#if JUCE_USE_SIMD
using Vec = juce::dsp::SIMDRegister<float>;
constexpr int kLanes = (int) Vec::SIMDNumElements;
#else
constexpr int kLanes = 4;
#endif
static_assert (kMaxModes % 8 == 0 && kMaxModes2 % 8 == 0 && kBodyModes % 8 == 0, "mode counts must fill whole SIMD registers");

inline int roundUpLanes (int k) noexcept { return (k + kLanes - 1) / kLanes * kLanes; }
inline float sin01 (float cycles) noexcept { return Osc::fastSin01 (cycles); }

// ------------------------------------------------------------------------------------------
// Materials: mode ratios (as logs), relative amplitudes and decays, the spatial index used for the
// strike point and the pickups, and for degenerate pairs which of the two shapes a mode has.
// ------------------------------------------------------------------------------------------
struct Material
{
    float lnr[kMaxModes] {};
    float amp[kMaxModes] {};
    float dec[kMaxModes] {};
    float space[kMaxModes] {};
    float quad[kMaxModes] {};
    float gamma = 0.5f, decayScale = 1.0f;
    int fund = 0;
};

using Materials = std::array<Material, kNumMaterials>;

void setSingles (Material& m, const std::function<double (int)>& ratio, float alpha)
{
    for (int k = 0; k < kMaxModes; ++k)
    {
        m.lnr[k] = (float) std::log (ratio (k));
        m.amp[k] = std::pow ((float) (k + 1), -alpha);
        m.dec[k] = 1.0f;
        m.space[k] = (float) (k + 1);
        m.quad[k] = 0.0f;
    }
}

/** Degenerate pairs (shells, bowls, bells): two modes per shape, split slightly so they beat. */
void setPairs (Material& m, const std::function<double (int)>& ratio, const std::function<double (int)>& split, float alpha)
{
    for (int j = 0; j < kMaxModes / 2; ++j)
    {
        const double r = ratio (j), s = split (j);
        m.lnr[2 * j]     = (float) std::log (r * (1.0 - s));
        m.lnr[2 * j + 1] = (float) std::log (r * (1.0 + s));
        m.amp[2 * j]     = std::pow ((float) (j + 1), -alpha);
        m.amp[2 * j + 1] = m.amp[2 * j] * 0.85f;
        m.dec[2 * j] = 1.0f;
        m.dec[2 * j + 1] = 0.93f;
        m.space[2 * j] = m.space[2 * j + 1] = (float) (j + 1);
        m.quad[2 * j] = 0.0f;
        m.quad[2 * j + 1] = 1.0f;
    }
}

Materials buildMaterials()
{
    Materials M {};
    const double pi = 3.14159265358979323846;
    auto beam = [pi] (int k)
    {
        static const double b[] = { 4.730041, 7.853205, 10.995608, 14.137165, 17.278760 };
        return k < 5 ? b[k] : ((double) k + 1.5) * pi;
    };

    // Steel: free-free bar (glockenspiel, vibraphone without the tuning)
    {
        auto& m = M[matSteel];
        setSingles (m, [&] (int k) { const double r = beam (k) / beam (0); return r * r; }, 0.55f);
        m.gamma = 0.25f; m.decayScale = 1.0f;
    }
    // Bowl: hemispherical shell, f ~ n(n^2-1)/sqrt(n^2+1), pairs beat slowly
    {
        auto& m = M[matBowl];
        auto g = [] (double n) { return n * (n * n - 1.0) / std::sqrt (n * n + 1.0); };
        setPairs (m, [&] (int j) { return g (j + 2.0) / g (2.0); }, [] (int j) { return 0.0012 * (j + 1); }, 0.6f);
        m.gamma = 0.30f; m.decayScale = 1.5f;
    }
    // Glass: wine glass, ~ (n/2)^2.07
    {
        auto& m = M[matGlass];
        setPairs (m, [] (int j) { return std::pow ((j + 2.0) / 2.0, 2.07); }, [] (int j) { return 0.0004 * (j + 1); }, 0.5f);
        m.gamma = 0.12f; m.decayScale = 1.2f;
    }
    // Wood: bar with a softer stiffness curve and heavy loss in the highs
    {
        auto& m = M[matWood];
        setSingles (m, [&] (int k) { return std::pow (beam (k) / beam (0), 1.85); }, 0.45f);
        m.gamma = 1.6f; m.decayScale = 0.22f;
    }
    // Marimba: undercut bar tuned 1 : 4 : 10, the tube under it holds the fundamental
    {
        auto& m = M[matMarimba];
        static const double r[] = { 1.0, 3.99, 9.95, 17.4, 26.8, 38.0, 51.2, 66.3, 83.4, 102.4, 123.4, 146.4, 171.3, 198.2, 227.0, 257.9 };
        setSingles (m, [] (int k) { return k < 16 ? r[k] : 257.9 * std::pow ((k + 1.0) / 16.0, 2.0); }, 0.9f);
        m.amp[0] *= 1.6f;
        m.dec[0] = 1.4f;
        m.gamma = 1.1f; m.decayScale = 0.55f;
    }
    // Membrane: ideal circular drum head (Bessel zeros)
    {
        auto& m = M[matMembrane];
        static const double r[] = { 1.0000, 1.5933, 2.1355, 2.2954, 2.6531, 2.9173, 3.1555, 3.5001, 3.5985, 3.6475, 4.0589,
                                    4.1317, 4.2304, 4.6010, 4.6101, 4.8319, 4.9033, 5.0836, 5.1308, 5.4121, 5.5404, 5.5531,
                                    5.6508, 5.9765, 6.0194, 6.1526, 6.1631, 6.2087, 6.4827, 6.5286, 6.6690, 6.7462 };
        setSingles (m, [] (int k) { return r[k]; }, 0.35f);
        m.dec[0] = 0.6f;
        m.gamma = 0.9f; m.decayScale = 0.45f;
    }
    // String: harmonic with a little piano-like stiffness
    {
        auto& m = M[matString];
        setSingles (m, [] (int k) { const double n = k + 1.0; return n * std::sqrt (1.0 + 0.00025 * n * n); }, 0.9f);
        m.gamma = 0.65f; m.decayScale = 1.0f;
    }
    // Bell: hum, prime, minor-third tierce, quint, nominal... in beating pairs
    {
        auto& m = M[matBell];
        static const double r[] = { 0.5, 1.0, 1.183, 1.506, 2.0, 2.514, 2.662, 3.011, 4.166, 5.433, 6.796, 8.215, 9.75, 11.3, 13.0, 14.8 };
        static const float a[] = { 0.45f, 0.65f, 0.9f, 0.35f, 1.0f, 0.55f, 0.4f, 0.5f, 0.45f, 0.35f, 0.28f, 0.22f, 0.18f, 0.14f, 0.11f, 0.09f };
        static const float d[] = { 2.6f, 1.7f, 1.3f, 1.1f, 1.0f, 0.9f, 0.9f, 0.85f, 0.8f, 0.7f, 0.6f, 0.55f, 0.5f, 0.45f, 0.4f, 0.35f };
        setPairs (m, [] (int j) { return r[j]; }, [] (int) { return 0.0008; }, 0.0f);
        for (int j = 0; j < 16; ++j)
        {
            m.amp[2 * j] = a[j];
            m.amp[2 * j + 1] = a[j] * 0.85f;
            m.dec[2 * j] = d[j];
            m.dec[2 * j + 1] = d[j] * 0.93f;
        }
        m.fund = 2;
        m.gamma = 0.2f; m.decayScale = 1.4f;
    }
    // Plate: rectangular, aspect 1.37
    {
        auto& m = M[matPlate];
        static const double r[] = { 1.0000, 2.0428, 2.9572, 3.7808, 4.0000, 5.7380, 6.2139, 6.2192, 7.2620, 8.1712, 9.0000,
                                    9.3423, 10.7861, 11.2995, 11.4332, 11.8288, 13.1659, 13.5668, 14.5615, 15.1231, 16.0000,
                                    16.6577, 17.6846, 17.7005, 18.3851, 19.1284, 19.4385, 19.6418, 21.8716, 22.8986, 22.9039, 22.9519 };
        setSingles (m, [] (int k) { return r[k]; }, 0.25f);
        m.gamma = 0.45f; m.decayScale = 1.25f;
    }
    // Golden: partials at powers of the golden ratio (a self-similar spectrum no object has)
    {
        auto& m = M[matGolden];
        setSingles (m, [] (int k) { return std::pow (1.6180339887, k * 0.5); }, 0.5f);
        m.gamma = 0.4f; m.decayScale = 1.0f;
    }
    // Prime: half the prime numbers, hollow and odd
    {
        auto& m = M[matPrime];
        static const int p[] = { 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89,
                                 97, 101, 103, 107, 109, 113, 127, 131 };
        setSingles (m, [] (int k) { return p[k] * 0.5; }, 0.6f);
        m.gamma = 0.5f; m.decayScale = 1.0f;
    }
    // Crystal: harmonic pairs that drift apart as they rise, a shimmer that never settles
    {
        auto& m = M[matCrystal];
        setPairs (m, [] (int j) { return std::pow (j + 1.0, 1.015); }, [] (int j) { return 0.0025 * std::sqrt (j + 1.0); }, 0.75f);
        m.gamma = 0.18f; m.decayScale = 1.25f;
    }
    return M;
}

const Materials& materials()
{
    static const Materials m = buildMaterials();
    return m;
}

/** Two neighbouring materials mixed by morph: the impossible objects in between. */
struct Blend
{
    const Material* a;
    const Material* b;
    float t;

    Blend (int material, float morph) noexcept
    {
        const auto& M = materials();
        const int i = juce::jlimit (0, kNumMaterials - 1, material);
        a = &M[(size_t) i];
        b = &M[(size_t) ((i + 1) % kNumMaterials)];
        t = clamp01 (morph);
    }
    float lnr (int k) const noexcept   { return a->lnr[k] + (b->lnr[k] - a->lnr[k]) * t; }
    float amp (int k) const noexcept   { return a->amp[k] + (b->amp[k] - a->amp[k]) * t; }
    float dec (int k) const noexcept   { return a->dec[k] + (b->dec[k] - a->dec[k]) * t; }
    float space (int k) const noexcept { return a->space[k] + (b->space[k] - a->space[k]) * t; }
    float quad (int k) const noexcept  { return t < 0.5f ? a->quad[k] : b->quad[k]; }
    float gamma() const noexcept       { return a->gamma + (b->gamma - a->gamma) * t; }
    float decayScale() const noexcept  { return a->decayScale + (b->decayScale - a->decayScale) * t; }
    int fund() const noexcept          { return t < 0.5f ? a->fund : b->fund; }
};

/** How a continuous input is scaled into a mode so levels stay sane whatever the decay. */
enum InputNorm { normImpulse = 0, normTonal, normNoise, normAudio };

inline int normFor (int exciter) noexcept
{
    switch (exciter)
    {
        case exBow: case exRub: return normTonal;
        case exScrape:          return normNoise;
        case exAudio:           return normAudio;
        default:                return normImpulse;
    }
}

inline float normGain (int kind, float r) noexcept
{
    switch (kind)
    {
        case normTonal: return (1.0f - r) * 1.2f;
        case normNoise: return std::sqrt (std::max (0.0f, 1.0f - r * r)) * 1.6f;
        case normAudio: return std::pow (std::max (1.0e-9f, 1.0f - r), 0.75f) * 1.5f;
        default:        return 1.0f;
    }
}

inline bool isContinuous (int exciter) noexcept { return exciter >= exScrape; }

/** T60 a continuous exciter allows while it touches the object (the contact itself damps it). */
inline float contactT60 (int exciter, float hard) noexcept
{
    switch (exciter)
    {
        case exBow:    return 0.55f - 0.4f * hard;
        case exRub:    return 0.9f - 0.4f * hard;
        case exScrape: return 0.45f;
        default:       return 1.0e9f;
    }
}

inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

bool same (const float* a, const float* b, int n) noexcept
{
    for (int i = 0; i < n; ++i)
        if (a[i] != b[i]) return false;
    return true;
}

// ------------------------------------------------------------------------------------------
// Coefficients
// ------------------------------------------------------------------------------------------
/** Frequencies and decays of the main body. Returns the number of real (unpadded) modes. */
int computeModes (PhysicalOscState& st, const PhysicalOscBlock& m, float pitch, float sr, bool contact) noexcept
{
    const Blend bl (m.material, m.morph);
    const float warp = 1.0f + 0.3f * clampf (m.stiff, -1.0f, 1.0f);
    const float f0 = noteToHz (pitch);
    const float fMax = std::min (0.45f * sr, 19500.0f);
    const int want = juce::jlimit (4, kMaxModes, m.modes);
    const float T0 = 0.03f * std::pow (400.0f, clamp01 (m.decay)) * bl.decayScale();
    const float gamma = clampf (bl.gamma() + (0.5f - clamp01 (m.bright)) * 1.6f, 0.0f, 2.8f);
    const float tContact = contact ? contactT60 (m.exciter, m.hard) : 1.0e9f;
    int count = 0;
    for (int k = 0; k < want; ++k)
    {
        const float lnr = bl.lnr (k) * warp;
        const float f = f0 * std::exp (lnr);
        if (f >= fMax) break;
        float t60 = T0 * bl.dec (k) * std::exp (-gamma * std::max (0.0f, lnr));
        const float fr = f * (1.0f / 9000.0f);
        t60 /= 1.0f + fr * fr;
        t60 = clampf (std::min (t60, tContact), 0.004f, 40.0f);
        const float r = std::exp (-kLn1000 / (t60 * sr));
        const float ph = f / sr;
        float s = sin01 (ph), c = sin01 (ph + 0.25f);
        const float nrm = 1.0f / std::sqrt (s * s + c * c);
        s *= nrm; c *= nrm;
        st.cr[k] = r * c;
        st.ci[k] = r * s;
        st.rad[k] = r;
        st.lnRatio[k] = lnr;
        ++count;
    }
    const int padded = roundUpLanes (count);
    for (int k = count; k < kMaxModes; ++k)
    {
        st.cr[k] = st.ci[k] = st.rad[k] = 0.0f;
        st.yr[k] = st.yi[k] = 0.0f;
        st.lnRatio[k] = 0.0f;
    }
    st.count = padded;
    st.live = std::min (std::max (st.live, 0), padded);
    st.fundHz = f0 * std::exp (bl.lnr (std::min (bl.fund(), kMaxModes - 1)) * warp);
    return count;
}

/** Strike point, pickups and input scaling of the main body. */
void computeGains (PhysicalOscState& st, const PhysicalOscBlock& m, int real) noexcept
{
    const Blend bl (m.material, m.morph);
    const float xh = 0.03f + 0.47f * clamp01 (m.pos);
    const float w = clamp01 (m.width);
    const float xl = 0.30f - 0.17f * w, xr = 0.30f + 0.17f * w;
    float s2 = 0.0f, l2 = 0.0f, r2 = 0.0f;
    for (int k = 0; k < real; ++k)
    {
        const float sp = bl.space (k), q = bl.quad (k) * 0.25f;
        const float hit = sin01 (0.5f * sp * xh + q);
        const float pl = 0.45f + 0.55f * sin01 (0.5f * sp * xl + q);
        const float pr = 0.45f + 0.55f * sin01 (0.5f * sp * xr + q);
        const float a = bl.amp (k);
        st.strike[k] = hit;
        st.gl[k] = a * pl;
        st.gr[k] = a * pr;
        s2 += hit * hit;
        l2 += st.gl[k] * st.gl[k];
        r2 += st.gr[k] * st.gr[k];
    }
    const float sn = s2 > 1.0e-9f ? std::sqrt ((float) real / s2) : 0.0f;
    const float ln = l2 > 1.0e-12f ? 1.0f / std::sqrt (l2) : 0.0f;
    const float rn = r2 > 1.0e-12f ? 1.0f / std::sqrt (r2) : 0.0f;
    const int kind = normFor (m.exciter);
    for (int k = 0; k < real; ++k)
    {
        st.strike[k] *= sn;
        st.gin[k] = st.strike[k] * normGain (kind, st.rad[k]);
        st.gl[k] *= ln;
        st.gr[k] *= rn;
    }
    for (int k = real; k < kMaxModes; ++k)
        st.gin[k] = st.gl[k] = st.gr[k] = st.strike[k] = 0.0f;
}

/** The coupled second body: the same material tuned by body2, driven by the first. */
void computeBody2 (PhysicalOscState& st, const PhysicalOscBlock& m, float pitch, float sr) noexcept
{
    const Blend bl (m.material, m.morph);
    const float warp = 1.0f + 0.3f * clampf (m.stiff, -1.0f, 1.0f);
    const float f0 = noteToHz (pitch + m.body2);
    const float fMax = std::min (0.45f * sr, 19500.0f);
    const int want = juce::jlimit (4, kMaxModes2, m.modes / 2);
    const float T0 = 0.03f * std::pow (400.0f, clamp01 (m.decay)) * bl.decayScale() * 1.15f;
    const float gamma = clampf (bl.gamma() + (0.5f - clamp01 (m.bright)) * 1.6f, 0.0f, 2.8f);
    int count = 0;
    float l2 = 0.0f, r2 = 0.0f;
    for (int k = 0; k < want; ++k)
    {
        const float lnr = bl.lnr (k) * warp;
        const float f = f0 * std::exp (lnr);
        if (f >= fMax) break;
        float t60 = T0 * bl.dec (k) * std::exp (-gamma * std::max (0.0f, lnr));
        const float fr = f * (1.0f / 9000.0f);
        t60 = clampf (t60 / (1.0f + fr * fr), 0.004f, 40.0f);
        const float r = std::exp (-kLn1000 / (t60 * sr));
        const float ph = f / sr;
        float s = sin01 (ph), c = sin01 (ph + 0.25f);
        const float nrm = 1.0f / std::sqrt (s * s + c * c);
        st.cr2[k] = r * c * nrm;
        st.ci2[k] = r * s * nrm;
        const float sp = bl.space (k);
        st.gin2[k] = sin01 (0.5f * sp * 0.37f + bl.quad (k) * 0.25f) * normGain (normNoise, r);
        const float a = bl.amp (k);
        st.gl2[k] = a * (0.45f + 0.55f * sin01 (0.5f * sp * 0.21f));
        st.gr2[k] = a * (0.45f + 0.55f * sin01 (0.5f * sp * 0.43f));
        l2 += st.gl2[k] * st.gl2[k];
        r2 += st.gr2[k] * st.gr2[k];
        ++count;
    }
    const float ln = l2 > 1.0e-12f ? 1.0f / std::sqrt (l2) : 0.0f;
    const float rn = r2 > 1.0e-12f ? 1.0f / std::sqrt (r2) : 0.0f;
    for (int k = 0; k < count; ++k) { st.gl2[k] *= ln; st.gr2[k] *= rn; }
    for (int k = count; k < kMaxModes2; ++k)
    {
        st.cr2[k] = st.ci2[k] = st.gin2[k] = st.gl2[k] = st.gr2[k] = 0.0f;
        st.yr2[k] = st.yi2[k] = 0.0f;
    }
    st.count2 = roundUpLanes (count);
}

// ------------------------------------------------------------------------------------------
// Resonator banks: complex one-pole per mode, y = c*y + x, output = Im(y).
// Group-major so each group's state stays in registers for the whole sub-block.
// ------------------------------------------------------------------------------------------
void resonate (float* yr, float* yi, const float* cr, const float* ci, const float* gin, const float* gl, const float* gr,
               int count, const float* x, float* L, float* R, int n) noexcept
{
#if JUCE_USE_SIMD
    Vec accL[kBlock], accR[kBlock], xv[kBlock];
    for (int i = 0; i < n; ++i)
    {
        accL[i] = Vec::expand (0.0f);
        accR[i] = Vec::expand (0.0f);
        xv[i] = Vec::expand (x[i]);
    }
    for (int o = 0; o < count; o += kLanes)
    {
        Vec vr = Vec::fromRawArray (yr + o), vi = Vec::fromRawArray (yi + o);
        const Vec c = Vec::fromRawArray (cr + o), s = Vec::fromRawArray (ci + o);
        const Vec g = Vec::fromRawArray (gin + o), wl = Vec::fromRawArray (gl + o), wr = Vec::fromRawArray (gr + o);
        for (int i = 0; i < n; ++i)
        {
            const Vec nr = c * vr - s * vi + g * xv[i];
            vi = s * vr + c * vi;
            vr = nr;
            accL[i] += wl * vi;
            accR[i] += wr * vi;
        }
        vr.copyToRawArray (yr + o);
        vi.copyToRawArray (yi + o);
    }
    for (int i = 0; i < n; ++i)
    {
        L[i] = accL[i].sum();
        R[i] = accR[i].sum();
    }
#else
    for (int i = 0; i < n; ++i) { L[i] = 0.0f; R[i] = 0.0f; }
    for (int k = 0; k < count; ++k)
    {
        float vr = yr[k], vi = yi[k];
        const float c = cr[k], s = ci[k], g = gin[k], wl = gl[k], wr = gr[k];
        for (int i = 0; i < n; ++i)
        {
            const float nr = c * vr - s * vi + g * x[i];
            vi = s * vr + c * vi;
            vr = nr;
            L[i] += wl * vi;
            R[i] += wr * vi;
        }
        yr[k] = vr;
        yi[k] = vi;
    }
#endif
}

float energyOf (const float* yr, const float* yi, int count) noexcept
{
    float e = 0.0f;
    for (int k = 0; k < count; ++k) e += yr[k] * yr[k] + yi[k] * yi[k];
    return e;
}

void scaleState (float* yr, float* yi, int count, float g) noexcept
{
    for (int k = 0; k < count; ++k) { yr[k] *= g; yi[k] *= g; }
}

// ------------------------------------------------------------------------------------------
// Exciters
// ------------------------------------------------------------------------------------------
void startStrike (PhysicalOscState& st, const PhysicalOscBlock& m, float sr) noexcept
{
    const float vel = st.vel;
    const float hard = clamp01 (m.hard);
    const float A = clamp01 (m.force) * (0.45f + 0.55f * vel);
    st.pulsePos = 0;
    st.bouncePos = -1;
    st.bounceLen = 0;
    st.lp = 0.0f;
    st.lp2 = 0.0f;
    st.noiseAmp = 0.0f;
    st.noiseDecay = 0.0f;
    switch (m.exciter)
    {
        case exStrike:
        {
            const float tc = (0.0035f - 0.00342f * std::pow (hard, 0.6f)) * (1.15f - 0.3f * vel);
            st.pulseLen = std::max (2, (int) (tc * sr));
            st.pulseAmp = A;
            st.noiseAmp = clamp01 (m.texture) * A * 0.5f;
            st.noiseDecay = std::exp (-1.0f / (0.003f * sr));
            break;
        }
        case exMallet:
        {
            const float tc = (0.004f - 0.0034f * std::pow (hard, 0.7f)) * (1.25f - 0.45f * vel);
            st.pulseLen = std::max (3, (int) (tc * sr));
            st.pulseAmp = A;
            st.noiseAmp = clamp01 (m.texture) * A * 0.15f;
            st.noiseDecay = std::exp (-1.0f / (0.002f * sr));
            st.bouncePos = st.pulseLen * 2 + (int) (0.007f * sr * (1.2f - vel * 0.5f));
            st.bounceLen = std::max (2, (int) (st.pulseLen * 0.8f));
            break;
        }
        case exPluck:
        {
            const float fc = (300.0f + 13700.0f * hard * hard) * (0.6f + 0.4f * vel);
            const float a = std::exp (-kTwoPi * std::min (fc, 0.45f * sr) / sr);
            st.pulseCoef = a;
            st.pulseLen = juce::jlimit (1, (int) (0.05f * sr), (int) std::ceil (std::log (1.0e-4f) / std::log (std::max (a, 1.0e-6f))) + 1);
            st.pulseAmp = A * (1.0f - a);
            st.noiseAmp = clamp01 (m.texture) * A * 0.4f;
            st.noiseDecay = std::exp (-1.0f / (0.002f * sr));
            break;
        }
        case exBurst:
        {
            const float tau = 0.15f - 0.146f * hard;
            st.pulseCoef = std::exp (-1.0f / (tau * sr));
            st.pulseLen = (int) ((0.0004f + 7.0f * tau) * sr);
            st.pulseAmp = A * 0.3f * std::sqrt (0.004f / tau);   // longer bursts pour in more energy
            break;
        }
        default:
            st.pulseLen = 0;
            break;
    }
}

/** Fills x with the excitation for this block. Returns true while the exciter is still doing something. */
bool excite (PhysicalOscState& st, const PhysicalOscBlock& m, float sr, int n, const float* in, float* x) noexcept
{
    const int exc = m.exciter;
    const float hard = clamp01 (m.hard), tex = clamp01 (m.texture);
    bool active = false;

    if (! isContinuous (exc))
    {
        for (int i = 0; i < n; ++i) x[i] = 0.0f;
        if (st.pulsePos < st.pulseLen || st.noiseAmp > 1.0e-5f || st.bouncePos >= 0)
        {
            active = true;
            const int N = st.pulseLen;
            for (int i = 0; i < n; ++i)
            {
                float v = 0.0f;
                const int p = st.pulsePos;
                if (p < N)
                {
                    switch (exc)
                    {
                        case exStrike:
                            v = st.pulseAmp * (kPi / (2.0f * (float) N)) * sin01 (((float) p + 0.5f) / (2.0f * (float) N));
                            break;
                        case exMallet:
                            v = st.pulseAmp / (float) N * (1.0f - sin01 (((float) p + 0.5f) / (float) N + 0.25f));
                            break;
                        case exPluck:
                            st.lp = p == 0 ? 1.0f : st.lp * st.pulseCoef;
                            v = st.pulseAmp * st.lp;
                            break;
                        case exBurst:
                        {
                            const float att = std::min (1.0f, (float) p / (0.0004f * sr));
                            st.lp2 = p == 0 ? 1.0f : st.lp2 * st.pulseCoef;
                            const float aLp = 0.05f + 0.93f * tex;
                            st.lp += (st.rng.nextBi() - st.lp) * aLp;
                            v = st.pulseAmp * st.lp * att * st.lp2 * (1.6f - 0.6f * tex);
                            break;
                        }
                        default: break;
                    }
                    st.pulsePos = p + 1;
                }
                if (exc == exMallet && st.bouncePos >= 0)
                {
                    const int b = p - st.bouncePos;
                    if (b >= 0 && b < st.bounceLen)
                        v += 0.16f * st.pulseAmp / (float) st.bounceLen * (1.0f - sin01 (((float) b + 0.5f) / (float) st.bounceLen + 0.25f));
                    if (p >= N) st.pulsePos = p + 1;
                    if (b >= st.bounceLen) st.bouncePos = -1;
                }
                if (st.noiseAmp > 1.0e-5f)
                {
                    v += st.noiseAmp * st.rng.nextBi();
                    st.noiseAmp *= st.noiseDecay;
                }
                x[i] = v;
            }
        }
        return active;
    }

    // continuous exciters: an envelope follows the key
    float att, rel;
    switch (exc)
    {
        case exBow:    att = 0.12f - 0.105f * hard; rel = 0.03f; break;
        case exRub:    att = 0.7f - 0.6f * hard;    rel = 0.15f; break;
        case exScrape: att = 0.01f;                 rel = 0.03f; break;
        default:       att = 0.005f;                rel = 0.01f; break;
    }
    const float target = m.gate ? 1.0f : 0.0f;
    const float coef = 1.0f - std::exp (-1.0f / (((target > st.env) ? att : rel) * sr));
    const float A = clamp01 (m.force) * (0.45f + 0.55f * st.vel);
    if (st.env < 1.0e-5f && target == 0.0f)
    {
        st.env = 0.0f;
        for (int i = 0; i < n; ++i) x[i] = 0.0f;
        return false;
    }

    switch (exc)
    {
        case exScrape:
        {
            const float rate = 120.0f + 3400.0f * tex;
            const float aLp = 1.0f - std::exp (-kTwoPi * std::min (600.0f + 11400.0f * hard, 0.45f * sr) / sr);
            for (int i = 0; i < n; ++i)
            {
                st.env += (target - st.env) * coef;
                float imp = 0.0f;
                st.scrapeCount -= 1.0f;
                if (st.scrapeCount <= 0.0f)
                {
                    st.scrapeCount += sr / rate * (0.4f + 1.2f * st.rng.next01());
                    imp = st.rng.nextBi() * (0.3f + 0.7f * st.rng.next01()) * 2.5f;
                }
                st.lp += (imp + 0.12f * st.rng.nextBi() - st.lp) * aLp;
                x[i] = st.lp * A * st.env;
            }
            break;
        }
        case exBow:
        {
            const float inc = std::min (st.fundHz / sr, 0.45f);
            const float aLp = 1.0f - std::exp (-kTwoPi * std::min (st.fundHz * (2.0f + 28.0f * hard), 0.45f * sr) / sr);
            const float rosin = 0.08f + 0.5f * tex;
            for (int i = 0; i < n; ++i)
            {
                st.env += (target - st.env) * coef;
                const float jit = 1.0f + tex * 0.004f * st.rng.nextBi();
                st.drivePh += inc * jit;
                if (st.drivePh >= 1.0f) st.drivePh -= 1.0f;
                const float saw = 2.0f * st.drivePh - 1.0f - polyBlep (st.drivePh, inc);
                st.lp += (saw - st.lp) * aLp;
                // stick-slip: the grip loosens as the object gets going, so the drive is strongest at the start
                const float grip = 1.0f + 0.6f * (1.0f - st.env) * hard;
                x[i] = (st.lp * grip + rosin * st.rng.nextBi()) * A * st.env;
            }
            break;
        }
        case exRub:
        {
            const float inc = std::min (st.fundHz / sr, 0.45f);
            for (int i = 0; i < n; ++i)
            {
                st.env += (target - st.env) * coef;
                if (--st.flutterCount <= 0)
                {
                    st.flutterCount = (int) (sr / (8.0f + 10.0f * st.rng.next01()));
                    st.flutterTarget = tex * st.rng.nextBi();
                }
                st.flutter += (st.flutterTarget - st.flutter) * 0.002f;
                st.drivePh += inc;
                if (st.drivePh >= 1.0f) st.drivePh -= 1.0f;
                const float s = sin01 (st.drivePh);
                x[i] = (s * (1.0f + st.flutter) + 0.2f * tex * st.rng.nextBi()) * A * st.env;
            }
            break;
        }
        default: // audio in
        {
            const float aLp = 1.0f - std::exp (-kTwoPi * std::min (500.0f + 15000.0f * hard * hard, 0.45f * sr) / sr);
            for (int i = 0; i < n; ++i)
            {
                st.env += (target - st.env) * coef;
                const float s = in != nullptr ? in[i] : 0.5f * st.rng.nextBi();
                st.lp += (s - st.lp) * aLp;
                x[i] = (st.lp + 0.3f * tex * st.rng.nextBi()) * A * st.env;
            }
            break;
        }
    }

    // keep DC out of the resonators
    for (int i = 0; i < n; ++i)
    {
        const float y = x[i] - st.hpX + 0.9985f * st.hpY;
        st.hpX = x[i];
        st.hpY = y;
        x[i] = y;
    }
    return true;
}
} // namespace

// ============================================================================================
void Physical::fill (const ParamView& pv, int osc, PhysicalOscBlock& out) noexcept
{
    const auto& ix = ParamRegistry::get().idx().phys.osc[(size_t) juce::jlimit (0, kNumOsc - 1, osc)];
    out.material = pv.geti (ix.material);
    out.exciter = pv.geti (ix.exciter);
    out.morph = pv.get (ix.morph);
    out.stiff = pv.get (ix.stiff);
    out.decay = pv.get (ix.decay);
    out.bright = pv.get (ix.bright);
    out.pos = pv.get (ix.pos);
    out.width = pv.get (ix.width);
    out.hard = pv.get (ix.hard);
    out.texture = pv.get (ix.texture);
    out.force = pv.get (ix.force);
    out.couple = pv.get (ix.couple);
    out.body2 = pv.get (ix.body2);
    out.modes = pv.geti (ix.modes);
}

void Physical::noteOn (PhysicalOscState& st, const OscBlock& p) noexcept
{
    st.pending = true;
    st.vel = clamp01 (p.velocity);
    st.env = 0.0f;
    st.drivePh = 0.0f;
    st.flutter = 0.0f;
    st.scrapeCount = 0.0f;
    st.hpX = st.hpY = 0.0f;
    // a new note on this voice is a new object: clear what still rings from the last one
    std::fill (st.yr, st.yr + kMaxModes, 0.0f);
    std::fill (st.yi, st.yi + kMaxModes, 0.0f);
    std::fill (st.yr2, st.yr2 + kMaxModes2, 0.0f);
    std::fill (st.yi2, st.yi2 + kMaxModes2, 0.0f);
    st.k1[0] = -1.0f;   // force a coefficient update on the first block
    st.k4[0] = -1.0f;
    st.silent = false;
}

void Physical::render (PhysicalOscState& st, const OscBlock& p, float sr, int n, const float* exciterIn,
                       float* outL, float* outR, float* mono) noexcept
{
    const auto& m = p.phys;
    const bool continuous = isContinuous (m.exciter);
    const bool contact = continuous && m.gate && m.exciter != exAudio;

    if (st.silent && ! st.pending && ! (continuous && m.gate))
        return;   // nothing rings, nothing excites (mono was cleared by the caller)

    // ---------------- coefficients (only when their inputs changed) ----------------
    const float key1[4] = { p.pitch, (float) m.material + m.morph * 0.5f, m.stiff, (float) m.modes };
    const float key2[3] = { m.decay, m.bright, contact ? 1.0f + m.hard : 0.0f };
    bool modesChanged = false;
    if (! same (key1, st.k1, 4) || ! same (key2, st.k2, 3) || st.k1[0] < -0.5f)
    {
        std::copy (key1, key1 + 4, st.k1);
        std::copy (key2, key2 + 3, st.k2);
        computeModes (st, m, p.pitch, sr, contact);
        modesChanged = true;
    }
    int real = 0;
    while (real < kMaxModes && st.rad[real] > 0.0f) ++real;
    const float key3[3] = { m.pos, m.width, (float) m.exciter };
    if (modesChanged || ! same (key3, st.k3, 3))
    {
        std::copy (key3, key3 + 3, st.k3);
        computeGains (st, m, real);
    }
    const bool coupled = m.couple > 0.001f;
    if (coupled)
    {
        const float key4[3] = { m.body2, m.couple > 0.0f ? 1.0f : 0.0f, st.k1[0] };
        if (modesChanged || ! same (key4, st.k4, 3))
        {
            std::copy (key4, key4 + 3, st.k4);
            computeBody2 (st, m, p.pitch, sr);
        }
    }

    // ---------------- excitation ----------------
    if (st.pending)
    {
        st.pending = false;
        st.live = st.count;
        if (! continuous) startStrike (st, m, sr);
        else st.pulsePos = st.pulseLen = 0;
    }
    alignas (32) float x[kBlock];
    const bool exciting = excite (st, m, sr, n, exciterIn, x);
    if (exciting) st.live = st.count;

    // ---------------- resonators ----------------
    alignas (32) float L[kBlock], R[kBlock];
    const int live = std::min (st.live, st.count);
    if (live > 0)
        resonate (st.yr, st.yi, st.cr, st.ci, st.gin, st.gl, st.gr, live, x, L, R, n);
    else
        for (int i = 0; i < n; ++i) { L[i] = 0.0f; R[i] = 0.0f; }

    float e2 = 0.0f;
    if (coupled && st.count2 > 0)
    {
        alignas (32) float x2[kBlock], L2[kBlock], R2[kBlock];
        const float c = m.couple;
        for (int i = 0; i < n; ++i) x2[i] = (L[i] + R[i]) * c * 1.2f;
        resonate (st.yr2, st.yi2, st.cr2, st.ci2, st.gin2, st.gl2, st.gr2, st.count2, x2, L2, R2, n);
        const float g = 0.8f * c;
        for (int i = 0; i < n; ++i) { L[i] += L2[i] * g; R[i] += R2[i] * g; }
        e2 = energyOf (st.yr2, st.yi2, st.count2);
        if (e2 > 24.0f) { scaleState (st.yr2, st.yi2, st.count2, std::sqrt (24.0f / e2)); e2 = 24.0f; }
    }

    // ---------------- output ----------------
    // per exciter make-up, so every way of playing the object lands at a similar level
    static const float kMakeup[kNumExciters] = { 2.0f, 2.6f, 1.6f, 1.0f, 2.5f, 5.0f, 3.5f, 1.0f };
    static const float kTrim[kNumMaterials] = { 1.0f, 0.8f, 1.0f, 1.5f, 1.5f, 0.85f, 1.0f, 0.6f, 1.1f, 1.0f, 1.1f, 1.0f };
    const int mi = juce::jlimit (0, kNumMaterials - 1, m.material);
    const float trim = kTrim[mi] + (kTrim[(mi + 1) % kNumMaterials] - kTrim[mi]) * clamp01 (m.morph);
    const float kOut = 0.42f * trim * kMakeup[juce::jlimit (0, kNumExciters - 1, m.exciter)];
    float pl, pr;
    panGains (p.pan, pl, pr);
    const float gl = p.level * kOut * pl, gr = p.level * kOut * pr;
    for (int i = 0; i < n; ++i)
    {
        outL[i] += L[i] * gl;
        outR[i] += R[i] * gr;
        mono[i] = (L[i] + R[i]) * (0.5f * kOut);
    }

    // ---------------- energy: limiter, trimming of dead modes, silence ----------------
    float e = 0.0f;
    int lastLive = 0;
    for (int o = 0; o < live; o += kLanes)
    {
        float ge = 0.0f;
        for (int k = o; k < o + kLanes; ++k) ge += st.yr[k] * st.yr[k] + st.yi[k] * st.yi[k];
        e += ge;
        if (ge > 1.0e-10f) lastLive = o + kLanes;
    }
    constexpr float kMaxEnergy = 48.0f;
    if (e > kMaxEnergy)
    {
        scaleState (st.yr, st.yi, live, std::sqrt (kMaxEnergy / e));
        e = kMaxEnergy;
    }
    if (! exciting)
    {
        st.live = lastLive;
        for (int k = lastLive; k < live; ++k) st.yr[k] = st.yi[k] = 0.0f;
        if (e < 1.0e-11f && e2 < 1.0e-11f)
        {
            std::fill (st.yr, st.yr + kMaxModes, 0.0f);
            std::fill (st.yi, st.yi + kMaxModes, 0.0f);
            std::fill (st.yr2, st.yr2 + kMaxModes2, 0.0f);
            std::fill (st.yi2, st.yi2 + kMaxModes2, 0.0f);
            st.live = 0;
            st.silent = true;
        }
    }
    else st.silent = false;
}

int Physical::describe (const PhysicalOscBlock& p, float pitch, float* ratios, float* levels, float* decays, int maxModes) noexcept
{
    auto st = std::make_unique<PhysicalOscState>();
    constexpr float sr = 48000.0f;
    const int real = computeModes (*st, p, pitch, sr, false);
    computeGains (*st, p, real);
    const float f0 = noteToHz (pitch);
    const int count = std::min (real, maxModes);
    for (int k = 0; k < count; ++k)
    {
        ratios[k] = std::exp (st->lnRatio[k]);
        levels[k] = std::abs (st->strike[k]) * 0.5f * (st->gl[k] + st->gr[k]);
        const float r = st->rad[k];
        decays[k] = r > 0.0f && r < 1.0f ? -kLn1000 / (sr * std::log (r)) : 0.0f;
    }
    juce::ignoreUnused (f0);
    return count;
}

// ============================================================================================
// Shared resonant body
// ============================================================================================
namespace
{
struct BodyShape { float ratio[kBodyModesPerString]; float amp[kBodyModesPerString]; float dec[kBodyModesPerString]; };

// How strongly the strings take up what the voices play. The input scales with (1 - r)^kBodyInExp: between
// energy-flat (0.5) and level-flat (1.0), so long memories pick up short notes without sustained chords running away.
constexpr float kBodyInExp = 0.6f, kBodyInGain = 0.5f, kBodyOutGain = 0.5f;

const BodyShape& bodyShape (int type) noexcept
{
    static const BodyShape shapes[kNumBodyTypes] = {
        { { 1.0f, 2.003f, 3.009f, 4.02f },     { 1.0f, 0.55f, 0.36f, 0.25f }, { 1.0f, 0.8f, 0.65f, 0.55f } },   // strings
        { { 1.0f, 2.0428f, 2.9572f, 3.7808f }, { 1.0f, 0.8f, 0.7f, 0.6f },    { 1.0f, 0.85f, 0.8f, 0.7f } },    // plate
        { { 1.0f, 1.183f, 1.506f, 2.0f },      { 0.8f, 1.0f, 0.5f, 0.9f },    { 1.3f, 1.0f, 0.9f, 0.8f } },     // bell
        { { 1.0f, 2.32f, 4.25f, 6.63f },       { 1.0f, 0.6f, 0.4f, 0.3f },    { 1.0f, 0.9f, 0.8f, 0.7f } },     // glass
        { { 1.0f, 1.47f, 2.09f, 2.56f },       { 1.0f, 0.7f, 0.45f, 0.3f },   { 0.55f, 0.4f, 0.3f, 0.22f } },   // hollow wooden body
    };
    return shapes[juce::jlimit (0, kNumBodyTypes - 1, type)];
}

/** Notes of a fixed tuning, rising from the root. */
int scaleNotes (int scale, int root, float* out, int maxN) noexcept
{
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11 }, minor[] = { 0, 2, 3, 5, 7, 8, 10 }, dorian[] = { 0, 2, 3, 5, 7, 9, 10 };
    static const int penta[] = { 0, 2, 4, 7, 9 }, whole[] = { 0, 2, 4, 6, 8, 10 };
    const float base = 36.0f + (float) juce::jlimit (0, 11, root);
    int n = 0;
    auto fromSet = [&] (const int* set, int len)
    {
        for (int oct = 0; n < maxN && oct < 6; ++oct)
            for (int i = 0; i < len && n < maxN; ++i)
                out[n++] = base + 12.0f * (float) oct + (float) set[i];
    };
    switch (scale)
    {
        case 0: fromSet (major, 7); break;
        case 1: fromSet (minor, 7); break;
        case 2: fromSet (dorian, 7); break;
        case 3: fromSet (penta, 5); break;
        case 4: for (; n < maxN && n < 8; ++n) out[n] = base + 7.0f * (float) n; break;          // stacked fifths
        case 5: for (; n < maxN && n < 5; ++n) out[n] = base + 12.0f * (float) n; break;         // octaves
        case 6: fromSet (whole, 6); break;
        default: for (; n < maxN; ++n) out[n] = base + 12.0f * std::log2 ((float) (n + 1)); break;   // harmonic series
    }
    return n;
}
} // namespace

void PhysicalGlobal::prepare (float sampleRate) noexcept
{
    sr = sampleRate > 1000.0f ? sampleRate : 48000.0f;
    reset();
}

void PhysicalGlobal::reset() noexcept
{
    std::fill (yr, yr + kBodyModes, 0.0f);
    std::fill (yi, yi + kBodyModes, 0.0f);
    std::fill (strEnergy, strEnergy + kBodyStrings, 0.0f);
    bloomEnergy = 0.0f;
    hpX = hpY = 0.0f;
    silent = true;
    tuningDirty = true;
    lastType = lastTuning = lastRoot = lastScale = -1;
    numPending = 0;
    for (auto& k : key) k = -1.0f;
    for (auto& a : stringLevel) a.store (0.0f, std::memory_order_relaxed);
}

void PhysicalGlobal::noteOn (int noteNumber, float velocity) noexcept
{
    juce::ignoreUnused (velocity);
    // queued even before the body has run once, so the first notes after switching it on are not lost
    if (numPending < 8) pendingNotes[numPending++] = noteNumber;
}

void PhysicalGlobal::retune (const ParamView& pv) noexcept
{
    const auto& ix = ParamRegistry::get().idx().phys;
    const int tuning = pv.geti (ix.bodyTune), root = pv.geti (ix.bodyRoot), scale = pv.geti (ix.bodyScale);
    if (tuning != lastTuning || root != lastRoot || scale != lastScale)
    {
        // a new tuning: lay the strings out on the scale (follow mode starts from it too)
        float notes[kBodyStrings];
        const int maxS = tuning == bodyFollow ? 12 : kBodyStrings;
        numStrings = juce::jmax (1, scaleNotes (scale, root, notes, maxS));
        if (tuning == bodyFollow)
            for (int s = numStrings; s < 12; ++s) notes[s] = notes[s - numStrings] + 12.0f;
        if (tuning == bodyFollow) numStrings = 12;
        for (int s = 0; s < numStrings; ++s) { note[s] = notes[s]; age[s] = 0; }
        lastTuning = tuning; lastRoot = root; lastScale = scale;
        tuningDirty = true;
    }

    // follow mode: the oldest string takes each new note; a note already held by a string just refreshes it
    if (tuning != bodyFollow) numPending = 0;
    for (int i = 0; i < numPending; ++i)
    {
        float nn = (float) pendingNotes[i];
        while (nn > 84.0f) nn -= 12.0f;
        while (nn < 36.0f) nn += 12.0f;
        ++clock;
        int found = -1, oldest = 0;
        for (int s = 0; s < numStrings; ++s)
        {
            if (std::abs (note[s] - nn) < 0.01f) found = s;
            if (age[s] < age[oldest]) oldest = s;
        }
        if (found >= 0) { age[found] = clock; continue; }
        note[oldest] = nn;
        age[oldest] = clock;
        for (int j = 0; j < kBodyModesPerString; ++j)
        {
            yr[oldest * kBodyModesPerString + j] *= 0.2f;
            yi[oldest * kBodyModesPerString + j] *= 0.2f;
        }
        tuningDirty = true;
    }
    numPending = 0;
}

void PhysicalGlobal::updateCoefficients (const ParamView& pv, float energy) noexcept
{
    const auto& ix = ParamRegistry::get().idx().phys;
    const int type = pv.geti (ix.bodyType);
    const float memory = pv.get (ix.bodyDecay), bright = pv.get (ix.bodyBright), bloom = pv.get (ix.bodyBloom);
    const float width = pv.get (ix.bodyWidth);
    const float sat = energy / (energy + 0.02f);
    const float bloomAmt = bloom * sat;
    const float k[5] = { (float) type, memory, bright, width, std::round (bloomAmt * 50.0f) / 50.0f };
    if (! tuningDirty && same (k, key, 5)) return;
    std::copy (k, k + 5, key);
    tuningDirty = false;

    const auto& sh = bodyShape (type);
    const float fMax = std::min (0.45f * sr, 18000.0f);
    const float gammaB = (1.0f - clamp01 (bright)) * 1.5f * (1.0f - 0.6f * bloomAmt);
    const float decayMul = 1.0f + 2.5f * bloomAmt;
    for (int s = 0; s < kBodyStrings; ++s)
    {
        const bool used = s < numStrings;
        const float f0 = noteToHz (note[s]);
        // spread the strings across the stereo field, neighbours apart
        const float pan = width * (numStrings > 1 ? ((float) ((s * 7) % numStrings) / (float) (numStrings - 1)) * 2.0f - 1.0f : 0.0f);
        float pl, pr;
        panGains (pan, pl, pr);
        for (int j = 0; j < kBodyModesPerString; ++j)
        {
            const int idx = s * kBodyModesPerString + j;
            const float f = f0 * sh.ratio[j];
            if (! used || f >= fMax)
            {
                cr[idx] = ci[idx] = gin[idx] = gl[idx] = gr[idx] = 0.0f;
                yr[idx] = yi[idx] = 0.0f;
                continue;
            }
            float t60 = memory * sh.dec[j] * decayMul * std::pow (sh.ratio[j], -gammaB);
            const float fr = f * (1.0f / 7000.0f);
            t60 = clampf (t60 / (1.0f + fr * fr), 0.05f, 60.0f);
            const float r = std::exp (-kLn1000 / (t60 * sr));
            const float ph = f / sr;
            float sn = sin01 (ph), cs = sin01 (ph + 0.25f);
            const float nrm = 1.0f / std::sqrt (sn * sn + cs * cs);
            cr[idx] = r * cs * nrm;
            ci[idx] = r * sn * nrm;
            gin[idx] = std::pow (std::max (1.0e-9f, 1.0f - r), kBodyInExp) * kBodyInGain;
            gl[idx] = sh.amp[j] * pl * kBodyOutGain;
            gr[idx] = sh.amp[j] * pr * kBodyOutGain;
        }
    }
}

void PhysicalGlobal::process (float* L, float* R, int n, const ParamView& pv) noexcept
{
    const auto& ix = ParamRegistry::get().idx().phys;
    const bool on = pv.on (ix.bodyOn);
    if (! on)
    {
        if (wasOn)
        {
            reset();
            stringCount.store (0, std::memory_order_relaxed);
        }
        wasOn = false;
        numPending = 0;
        return;
    }
    if (! wasOn) tuningDirty = true;
    wasOn = true;

    const float feed = pv.get (ix.bodyFeed), mix = pv.get (ix.bodyMix);
    alignas (32) float x[kBlock];
    float inE = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float s = (L[i] + R[i]) * 0.5f * feed;
        const float y = s - hpX + 0.995f * hpY;   // ~40 Hz high-pass: rumble does not feed the strings
        hpX = s;
        hpY = y;
        x[i] = y;
        inE += y * y;
    }

    retune (pv);
    if (silent && inE < 1.0e-12f && ! tuningDirty)
    {
        publishDisplay();
        return;
    }

    updateCoefficients (pv, bloomEnergy);

    alignas (32) float wl[kBlock], wr[kBlock];
    const int count = roundUpLanes (numStrings * kBodyModesPerString);
    resonate (yr, yi, cr, ci, gin, gl, gr, count, x, wl, wr, n);
    for (int i = 0; i < n; ++i)
    {
        L[i] += wl[i] * mix;
        R[i] += wr[i] * mix;
    }

    float e = energyOf (yr, yi, count);
    constexpr float kMaxEnergy = 12.0f;   // the body saturates gently instead of running away under long chords
    if (e > kMaxEnergy)
    {
        scaleState (yr, yi, count, std::sqrt (kMaxEnergy / e));
        e = kMaxEnergy;
    }
    // bloom follows the stored energy with a slow attack and a slower release
    const float dt = (float) n / sr;
    bloomEnergy += (e - bloomEnergy) * (1.0f - std::exp (-dt / (e > bloomEnergy ? 0.4f : 1.5f)));

    if (e < 1.0e-12f && inE < 1.0e-12f)
    {
        std::fill (yr, yr + kBodyModes, 0.0f);
        std::fill (yi, yi + kBodyModes, 0.0f);
        silent = true;
    }
    else silent = false;

    publishDisplay();
}

void PhysicalGlobal::publishDisplay() noexcept
{
    if (++displayCounter >= 8)
    {
        displayCounter = 0;
        for (int s = 0; s < kBodyStrings; ++s)
        {
            float se = 0.0f;
            if (s < numStrings)
                for (int j = 0; j < kBodyModesPerString; ++j)
                {
                    const int idx = s * kBodyModesPerString + j;
                    se += yr[idx] * yr[idx] + yi[idx] * yi[idx];
                }
            stringLevel[(size_t) s].store (std::sqrt (se), std::memory_order_relaxed);
            stringNote[(size_t) s].store (s < numStrings ? note[s] : 0.0f, std::memory_order_relaxed);
        }
        stringCount.store (numStrings, std::memory_order_relaxed);
    }
}

} // namespace planets
