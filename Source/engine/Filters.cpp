#include "Filters.h"

namespace planets
{
void FilterUnit::prepare (float sampleRate, int maxCombSamples)
{
    sr = sampleRate;
    combSize = std::max (64, maxCombSamples);
    for (auto& c : comb) c.assign ((size_t) combSize + 4, 0.0f);
    bankSize = (int) (sr * 1.18f / 45.0f) + 8;
    for (auto& b : bank) b.assign ((size_t) bankSize * 12, 0.0f);
    bankUsed = false;
    reset();
}

void FilterUnit::reset() noexcept
{
    for (auto& c : ch) c = Ch {};
    for (auto& c : comb) std::fill (c.begin(), c.end(), 0.0f);
    if (bankUsed) for (auto& b : bank) std::fill (b.begin(), b.end(), 0.0f);
    bankUsed = false;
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
    if (type >= ftPole6)
    {
        const bool analog = type >= ftAnLp && type <= ftAnBp;
        if (analog || drive > 0.001f)
        {
            const float d2 = drive * drive, d4 = d2 * d2;
            const float lim = analog ? 1.0f : 3.0f, gIn = (1.0f + 4.0f * drive + 8.0f * d2 + 60.0f * d4 * d4) / lim;
            for (int i = 0; i < n; ++i) x[i] = lim * fastTanh (x[i] * gIn);
        }
    }
    else if (drive > 0.001f)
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
        case ftScreamLp:
        case ftScreamHp:
        {
            const float k = 2.0f - 2.05f * res;
            const bool hp = type == ftScreamHp;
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
        case ftPole6: case ftPole12: case ftPole18: case ftPole24:
        {
            // four equal poles with feedback around all of them; the output is taken after 1 to 4 poles
            const int tap = type - ftPole6;
            const float k = 4.0f * res;
            const float make = 1.0f + k * clamp01 ((aux - 0.5f) * 2.0f);
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                const float B = 1.0f / (1.0f + g), G = g * B, G2 = G * G;
                const float S = B * (G2 * G * st.lad[0] + G2 * st.lad[1] + G * st.lad[2] + st.lad[3]);
                float u = (x[i] * make - k * S) / (1.0f + k * G2 * G2);
                if (std::abs (u) > 2.0f) u = 6.0f * fastTanh (u / 6.0f);
                float y = u, out = 0.0f;
                for (int j = 0; j < 4; ++j)
                {
                    const float v = (y - st.lad[j]) * G;
                    y = v + st.lad[j];
                    st.lad[j] = y + v;
                    if (j == tap) out = y;
                }
                x[i] = out;
            }
            break;
        }
        case ftClLp6: case ftClLp12: case ftClLp18: case ftClLp24:
        case ftClHp6: case ftClHp12: case ftClHp18: case ftClHp24:
        case ftClBp12: case ftClBp24: case ftClPk12: case ftClPk24: case ftClNt12: case ftClNt24:
        {
            const float k = std::max (0.012f, 2.0f * (1.0f - std::sqrt (std::sqrt (res))));
            const float k1 = 1.0f + std::pow (0.5f * k, 1.6f);
            const bool first = type == ftClLp6 || type == ftClHp6;
            const float gain = type >= ftClNt12 || first ? 1.0f : 1.0f / (1.0f + 4.0f * res);
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                float y = x[i];
                auto pole = [&] (bool high)
                {
                    const float v = (y - st.lad[0]) * g / (1.0f + g), lp = v + st.lad[0];
                    st.lad[0] = lp + v;
                    y = high ? y - lp : lp;
                };
                switch (type)
                {
                    case ftClLp6:  pole (false); break;
                    case ftClLp12: y = svfTick<0> (st.s[0], y, g, k); break;
                    case ftClLp18: pole (false); y = svfTick<0> (st.s[0], y, g, k); break;
                    case ftClLp24: y = svfTick<0> (st.s[1], svfTick<0> (st.s[0], y, g, k1), g, k); break;
                    case ftClHp6:  pole (true); break;
                    case ftClHp12: y = svfTick<2> (st.s[0], y, g, k); break;
                    case ftClHp18: pole (true); y = svfTick<2> (st.s[0], y, g, k); break;
                    case ftClHp24: y = svfTick<2> (st.s[1], svfTick<2> (st.s[0], y, g, k1), g, k); break;
                    case ftClBp12: y = svfTick<5> (st.s[0], y, g, k); break;
                    case ftClBp24: y = svfTick<5> (st.s[1], svfTick<5> (st.s[0], y, g, k1), g, k); break;
                    case ftClPk12: y += (1.0f - k) * svfTick<5> (st.s[0], y, g, k); break;
                    case ftClPk24: y += (1.0f - k1) * svfTick<5> (st.s[0], y, g, k1); y += (1.0f - k) * svfTick<5> (st.s[1], y, g, k); break;
                    case ftClNt12: y = svfTick<3> (st.s[0], y, g, k); break;
                    default:       y = svfTick<3> (st.s[1], svfTick<3> (st.s[0], y, g, k1), g, k); break;
                }
                x[i] = y * gain;
            }
            break;
        }
        case ftAnLp: case ftAnHp: case ftAnBp:
        {
            // state-variable filter with saturating integrators: past two thirds of the range it sings, its
            // own loudness pulls the pitch down and lets the rest of the signal through; aux pushes the loop
            static constexpr float at[] = { 0.0f, 0.3f, 0.6f, 0.9f, 1.0f }, damping[] = { 1.97f, 0.97f, 0.17f, -1.22f, -1.45f };
            int seg = 0;
            while (seg < 3 && res > at[seg + 1]) ++seg;
            const float k = damping[seg] + (damping[seg + 1] - damping[seg]) * (clamp01 (res) - at[seg]) / (at[seg + 1] - at[seg]);
            const float push = 1.0f + 1.85f * std::pow (clamp01 (aux), 0.92f);
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                Svf& s = st.s[0];
                const float gm = g * push;
                const float den = 1.0f + gm * (g + k);
                const float v1 = (s.ic1 + gm * (x[i] - s.ic2)) / std::max (0.2f, den), v2 = s.ic2 + g * v1;
                s.ic1 = fastTanh (2.0f * v1 - s.ic1);
                s.ic2 = fastTanh (2.0f * v2 - s.ic2);
                x[i] = type == ftAnLp ? v2 : (type == ftAnHp ? x[i] - k * v1 - v2 : v1);
            }
            break;
        }
        case ftFlangePlus: case ftFlangeMinus: case ftDampPlus: case ftDampMinus:
        {
            const float sign = type == ftFlangeMinus || type == ftDampMinus ? -1.0f : 1.0f;
            const bool flange = type == ftFlangePlus || type == ftFlangeMinus;
            const float dry = 0.5f / (1.0f + res), wet = flange ? 0.5f : 0.5f * res;
            const float lpA = flange || aux > 0.995f ? 1.0f : 1.0f - std::exp (-kTwoPi * std::min (20.0f * std::pow (1000.0f, aux), sr * 0.45f) / sr);
            const float d0 = clampf (sr / std::max (fc0, 8.0f), 1.0f, (float) combSize - 2.0f), d1 = clampf (sr / std::max (fc1, 8.0f), 1.0f, (float) combSize - 2.0f);
            float* buf = comb[c].data();
            const float fb = std::min (res, 0.985f);
            for (int i = 0; i < n; ++i)
            {
                const float D = d0 + (d1 - d0) * (float) i * invN;
                float rp = (float) st.combW - D;
                if (rp < 0.0f) rp += (float) combSize;
                const int i0 = (int) rp, i1 = i0 + 1 >= combSize ? 0 : i0 + 1;
                const float e = buf[i0] + (rp - (float) i0) * (buf[i1] - buf[i0]);
                st.combLp += lpA * (e - st.combLp);
                const float d = sign * st.combLp;
                buf[st.combW] = x[i] + fb * d;
                if (++st.combW >= combSize) st.combW = 0;
                x[i] = dry * x[i] + wet * d;
            }
            break;
        }
        case ftCombBank: case ftCombSpace: case ftDiffuse:
        {
            // eight parallel combs, then (Space) four all-passes; the diffuser is the all-passes alone
            static constexpr float lines[12] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617, 556, 441, 341, 225 };
            bankUsed = true;
            float* mem = bank[c].data();
            const float period = sr / std::max (45.0f, fc1) / 1376.0f;
            int dly[12];
            for (int j = 0; j < 12; ++j) dly[j] = juce::jlimit (1, bankSize - 1, (int) std::lround (lines[j] * period));
            const float damp = clamp01 (aux), fb = std::min (res, 0.985f);
            const bool combs = type != ftDiffuse, passes = type != ftCombBank;
            const float apG = type == ftDiffuse ? std::min (res, 0.95f) : 0.5f;
            for (int i = 0; i < n; ++i)
            {
                float y = x[i];
                const int w = st.bankW;
                auto tap = [&] (int j) -> float& { return mem[(size_t) (j * bankSize) + (size_t) (w - dly[j] < 0 ? w - dly[j] + bankSize : w - dly[j])]; };
                if (combs)
                {
                    float sum = 0.0f;
                    for (int j = 0; j < 8; ++j)
                    {
                        const float d = tap (j);
                        st.bankLp[j] = d + damp * (st.bankLp[j] - d);
                        mem[j * bankSize + w] = x[i] + fb * st.bankLp[j];
                        sum += d;
                    }
                    y = 0.25f * sum;
                }
                if (passes)
                    for (int j = 8; j < 12; ++j)
                    {
                        const float d = tap (j) * (type == ftDiffuse ? 1.0f - damp : 1.0f);
                        const float v = y + apG * d;
                        mem[j * bankSize + w] = v;
                        y = d - apG * v;
                    }
                if (++st.bankW >= bankSize) st.bankW = 0;
                x[i] = y;
            }
            break;
        }
        case ftDisperse:
        {
            const int stages = 1 + (int) std::lround (23.0f * clamp01 (aux));
            const float k = 2.0f - 1.8f * res;
            float g = g0;
            for (int i = 0; i < n; ++i, g += dg)
            {
                float y = x[i];
                for (int j = 0; j < stages; ++j) y = svfTick<4> (st.disp[j], y, g, k);
                x[i] = y;
            }
            break;
        }
        case ftSampleHold:
        {
            const float pos = clamp01 (std::log (std::max (fc1, 8.2f) / 8.1758f) / 7.8999f);
            const double inc = std::max (0.0005, 40000.0 * (double) (pos * pos) / (double) sr);
            for (int i = 0; i < n; ++i)
            {
                st.phase += inc;
                if (st.phase >= 1.0) { st.phase -= std::floor (st.phase); st.hold = x[i]; }
                x[i] = st.hold;
            }
            break;
        }
        case ftRing:
        {
            const double inc = (double) fc1 / (double) sr;
            for (int i = 0; i < n; ++i)
            {
                st.phase += inc;
                if (st.phase >= 1.0) st.phase -= 1.0;
                x[i] *= (float) std::sin (6.28318530717958648 * st.phase);
            }
            break;
        }
        default: break;
    }
}

} // namespace planets
