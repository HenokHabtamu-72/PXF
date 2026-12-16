#include "Filters.h"

namespace planets
{
void FilterUnit::prepare (float sampleRate, int maxCombSamples)
{
    sr = sampleRate;
    combSize = std::max (64, maxCombSamples);
    for (auto& c : comb) c.assign ((size_t) combSize + 4, 0.0f);
    reset();
}

void FilterUnit::reset() noexcept
{
    for (auto& c : ch) c = Ch {};
    for (auto& c : comb) std::fill (c.begin(), c.end(), 0.0f);
}

template <int Mode>
inline float FilterUnit::svfTick (Svf& s, float x, float g, float k) noexcept
{
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float a2 = g * a1;
    const float a3 = g * a2;
    const float v3 = x - s.ic2;
    const float v1 = a1 * s.ic1 + a2 * v3;
    const float v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
    s.ic1 = 2.0f * v1 - s.ic1;
    s.ic2 = 2.0f * v2 - s.ic2;
    if constexpr (Mode == 0) return v2;                          // LP
    if constexpr (Mode == 1) return k * v1;                      // BP (unity peak)
    if constexpr (Mode == 2) return x - k * v1 - v2;             // HP
    if constexpr (Mode == 3) return x - k * v1;                  // notch
    if constexpr (Mode == 4) return x - 2.0f * k * v1;           // allpass
    return v1;
}

static inline float gFor (float fc, float sr) noexcept
{
    fc = clampf (fc, 8.0f, sr * 0.49f);
    return std::tan (kPi * fc / sr);
}

void FilterUnit::process (int type, float* L, float* R, int n, float fcStart, float fcEnd, float res, float drive,
                          float aux, float stereo) noexcept
{
    if (type != lastType)
    {
        // switching algorithms: clear states so old energy doesn't blast through a new topology
        if (lastType >= 0) reset();
        lastType = type;
    }

    res = clamp01 (res);
    if (std::abs (stereo) > 0.001f)
    {
        const float sl = std::exp2 (-0.5f * stereo), srr = std::exp2 (0.5f * stereo);
        processChannel (0, type, L, n, fcStart * sl, fcEnd * sl, res, drive, aux);
        processChannel (1, type, R, n, fcStart * srr, fcEnd * srr, res, drive, aux);
    }
    else
    {
        processChannel (0, type, L, n, fcStart, fcEnd, res, drive, aux);
        processChannel (1, type, R, n, fcStart, fcEnd, res, drive, aux);
    }
}

void FilterUnit::processChannel (int c, int type, float* x, int n, float fc0, float fc1, float res, float drive, float aux) noexcept
{
    Ch& st = ch[c];
    const float invN = 1.0f / (float) std::max (1, n);

    // input drive
    if (drive > 0.001f)
    {
        const float gIn = 1.0f + 24.0f * drive * drive;
        const float comp = 1.0f / (1.0f + 1.5f * drive);
        for (int i = 0; i < n; ++i) x[i] = fastTanh (x[i] * gIn) * comp;
    }

    const float g0 = gFor (fc0, sr), g1 = gFor (fc1, sr);
    const float dg = (g1 - g0) * invN;
    const float kRes = 2.0f - 1.96f * res;
    constexpr float kButter = 1.8478f;

    switch (type)
    {
        case ftLp12:
        { float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<0> (st.s[0], x[i], g, kRes); break; }
        case ftLp24:
        { float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<0> (st.s[1], svfTick<0> (st.s[0], x[i], g, kButter), g, kRes); break; }
        case ftHp12:
        { float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<2> (st.s[0], x[i], g, kRes); break; }
        case ftHp24:
        { float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<2> (st.s[1], svfTick<2> (st.s[0], x[i], g, kButter), g, kRes); break; }
        case ftBp12:
        { const float k = 2.0f - 1.9f * res; float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<1> (st.s[0], x[i], g, k); break; }
        case ftBp24:
        { const float k = 2.0f - 1.9f * res; float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<1> (st.s[1], svfTick<1> (st.s[0], x[i], g, k), g, k) * 1.2f; break; }
        case ftNotch:
        { const float k = 2.2f - 2.0f * res; float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<3> (st.s[0], x[i], g, k); break; }
        case ftAllpass:
        { float g = g0; for (int i = 0; i < n; ++i, g += dg) x[i] = svfTick<4> (st.s[0], x[i], g, kRes); break; }
        case ftPeak:
        {
            const float boost = 0.5f + res * 4.5f;
            const float k = 1.4f - 1.0f * res;
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg) x[i] = x[i] + boost * svfTick<1> (st.s[0], x[i], g, k);
            break;
        }
        case ftMorph:
        {
            const float m = clamp01 (aux);
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                Svf& s = st.s[0];
                const float k = kRes;
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const float v3 = x[i] - s.ic2, v1 = a1 * s.ic1 + a2 * v3, v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
                s.ic1 = 2.0f * v1 - s.ic1; s.ic2 = 2.0f * v2 - s.ic2;
                const float lp = v2, bp = k * v1 * 1.4f, hp = x[i] - k * v1 - v2;
                x[i] = m < 0.5f ? lerpf (lp, bp, m * 2.0f) : lerpf (bp, hp, (m - 0.5f) * 2.0f);
            }
            break;
        }
        case ftMs20Lp:
        case ftMs20Hp:
        {
            const float k = 2.0f - 2.05f * res;
            const bool hp = type == ftMs20Hp;
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                Svf& s = st.s[0];
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const float in = x[i];
                const float v3 = in - s.ic2, v1 = a1 * s.ic1 + a2 * v3, v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
                s.ic1 = 2.0f * v1 - s.ic1; s.ic2 = 2.0f * v2 - s.ic2;
                s.ic1 = fastTanh (s.ic1 * 0.7f) * (1.0f / 0.7f);    // saturating resonance path
                x[i] = hp ? (in - k * v1 - v2) : v2;
            }
            break;
        }
        case ftLadder:
        case ftDiode:
        {
            const bool diode = type == ftDiode;
            const float k = diode ? res * 3.4f : res * 4.1f;
            const float comp = 1.0f + k * (diode ? 0.25f : 0.45f);
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                const float G = g / (1.0f + g);
                const float B = 1.0f / (1.0f + g);
                float* s = st.lad;
                float u;
                if (! diode)
                {
                    const float S = B * (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]);
                    const float G4 = G * G * G * G;
                    u = fastTanh ((x[i] * comp - k * S) / (1.0f + k * G4));
                    float in = u;
                    for (int j = 0; j < 4; ++j)
                    {
                        const float v = (in - s[j]) * G;
                        const float y = v + s[j];
                        s[j] = y + v;
                        in = y;
                    }
                    x[i] = in;
                }
                else
                {
                    const float S = B * (G * G * s[0] + G * s[1] + s[2]);
                    const float G3 = G * G * G;
                    u = (x[i] * comp - k * S) / (1.0f + k * G3);
                    u = u > 0.0f ? fastTanh (u) : fastTanh (u * 1.35f) * 0.74f;
                    float in = u;
                    for (int j = 0; j < 3; ++j)
                    {
                        const float v = (in - s[j]) * G;
                        const float y = v + s[j];
                        s[j] = y + v;
                        in = y;
                    }
                    x[i] = in * 1.15f;
                }
            }
            break;
        }
        case ftFormant:
        {
            static const float vow[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
            const float p = clamp01 (aux) * 4.0f;
            const int vi = std::min (3, (int) p);
            const float t = p - (float) vi;
            const float scale0 = fc0 / 1000.0f, scale1 = fc1 / 1000.0f;
            const float k = 1.0f / (4.0f + res * 16.0f);
            const float gains[3] = { 1.0f, 0.7f, 0.45f };
            float fg0[3], fg1[3];
            for (int f = 0; f < 3; ++f)
            {
                const float hz = lerpf (vow[vi][f], vow[vi + 1][f], t);
                fg0[f] = gFor (hz * scale0, sr);
                fg1[f] = gFor (hz * scale1, sr);
            }
            for (int i = 0; i < n; ++i)
            {
                const float tt = (float) i * invN;
                float y = 0.0f;
                for (int f = 0; f < 3; ++f)
                    y += gains[f] * svfTick<1> (st.s[f], x[i], lerpf (fg0[f], fg1[f], tt), k);
                x[i] = y * 1.3f;
            }
            break;
        }
        case ftCombPlus:
        case ftCombMinus:
        {
            auto& buf = comb[c];
            const float fb = (type == ftCombPlus ? 1.0f : -1.0f) * (0.2f + res * 0.78f);
            const float damp = 1.0f - clamp01 (aux) * 0.85f;
            const float outGain = 1.0f - 0.55f * res;
            const float d0 = clampf (sr / std::max (fc0, 20.0f), 2.0f, (float) combSize - 2.0f);
            const float d1 = clampf (sr / std::max (fc1, 20.0f), 2.0f, (float) combSize - 2.0f);
            const float dd = (d1 - d0) * invN;
            float dl = d0;
            for (int i = 0; i < n; ++i, dl += dd)
            {
                float rp = (float) st.combW - dl;
                if (rp < 0.0f) rp += (float) combSize;
                const int ri = (int) rp;
                const float fr = rp - (float) ri;
                const int ri2 = (ri + 1) % combSize;
                const float del = buf[(size_t) ri] + fr * (buf[(size_t) ri2] - buf[(size_t) ri]);
                st.combLp += damp * (del - st.combLp);
                const float y = x[i] + fb * st.combLp;
                buf[(size_t) st.combW] = fastTanh (y * 0.5f) * 2.0f;
                st.combW = (st.combW + 1) % combSize;
                x[i] = y * outGain;
            }
            break;
        }
        case ftPhaser:
        {
            const int stages = juce::jlimit (2, 12, 4 + 2 * (int) std::round (clamp01 (aux) * 4.0f));
            const float fb = res * 0.9f;
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                const float a = (g - 1.0f) / (g + 1.0f);
                float in = x[i] + fb * st.apFb;
                for (int s = 0; s < stages; ++s)
                {
                    const float y = a * in + st.ap[s];
                    st.ap[s] = in - a * y;
                    in = y;
                }
                st.apFb = in;
                x[i] = 0.5f * (x[i] + in);
            }
            break;
        }
        case ftDualPeak:
        {
            const float spread = clamp01 (aux) * 2.0f;
            const float lo = std::exp2 (-spread), hi = std::exp2 (spread);
            const float k = 2.0f - 1.9f * res;
            const float ga0 = gFor (fc0 * lo, sr), ga1 = gFor (fc1 * lo, sr);
            const float gb0 = gFor (fc0 * hi, sr), gb1 = gFor (fc1 * hi, sr);
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i * invN;
                x[i] = svfTick<1> (st.s[0], x[i], lerpf (ga0, ga1, t), k) + svfTick<1> (st.s[1], x[i], lerpf (gb0, gb1, t), k);
            }
            break;
        }
        default: break;
    }
}

} // namespace planets
