#include "FxChain.h"
#include "../engine/Filters.h"
#include "../engine/Oscillator.h"

namespace planets
{
namespace
{
    // ----------------------------------------------------------------------------------------
    // helpers
    // ----------------------------------------------------------------------------------------
    inline float fsin (float cycles) noexcept { return Osc::fastSin01 (cycles); }
    inline float onePoleCoef (float hz, float sr) noexcept { return 1.0f - std::exp (-kTwoPi * clampf (hz, 1.0f, sr * 0.49f) / sr); }

    struct DelayBuf
    {
        std::vector<float> d;
        int mask = 0, w = 0;

        void init (int minSize)
        {
            int s = 16;
            while (s < minSize) s <<= 1;
            d.assign ((size_t) s, 0.0f);
            mask = s - 1;
            w = 0;
        }
        void clear() noexcept { std::fill (d.begin(), d.end(), 0.0f); w = 0; }
        int size() const noexcept { return mask + 1; }
        inline void push (float x) noexcept { d[(size_t) w] = x; w = (w + 1) & mask; }
        /** Sample written D samples ago (D >= 1), linear interpolation. */
        inline float read (float D) const noexcept
        {
            D = clampf (D, 1.0f, (float) (mask - 2));
            const int i = (int) D;
            const float f = D - (float) i;
            const float a = d[(size_t) ((w - i) & mask)];
            const float b = d[(size_t) ((w - i - 1) & mask)];
            return a + (b - a) * f;
        }
        inline float at (double absPos) const noexcept   // absolute (wrapping) position
        {
            const double fl = std::floor (absPos);
            const int i = (int) ((long long) fl & (long long) mask);
            const float f = (float) (absPos - fl);
            const float a = d[(size_t) i];
            const float b = d[(size_t) ((i + 1) & mask)];
            return a + (b - a) * f;
        }
    };

    struct HannTable
    {
        float t[1025];
        HannTable() { for (int i = 0; i <= 1024; ++i) t[i] = (float) (0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * i / 1024.0)); }
        inline float operator() (float x) const noexcept
        {
            x = clamp01 (x) * 1024.0f;
            const int i = std::min ((int) x, 1023);
            const float f = x - (float) i;
            return t[i] + f * (t[i + 1] - t[i]);
        }
    };
    const HannTable& hann() { static const HannTable h; return h; }

    struct Svf
    {
        float ic1 = 0, ic2 = 0, g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0;
        void set (float hz, float q, float sr) noexcept
        {
            g = std::tan (kPi * clampf (hz, 10.0f, sr * 0.48f) / sr);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        inline float lp (float x) noexcept
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            return v2;
        }
        void reset() noexcept { ic1 = ic2 = 0.0f; }
    };

    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1[2] {}, z2[2] {};
        inline float tick (float x, int c) noexcept
        {
            const float y = b0 * x + z1[c];
            z1[c] = b1 * x - a1 * y + z2[c];
            z2[c] = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }

        void setCoefs (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
        {
            b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
            a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
        }
        void lowShelf (float hz, float db, float sr) noexcept
        {
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.14159265358979 * hz / sr;
            const double cw = std::cos (w), sw = std::sin (w), al = sw / 2.0 * std::sqrt (2.0);
            const double sa = 2.0 * std::sqrt (A) * al;
            setCoefs (A * ((A + 1) - (A - 1) * cw + sa), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sa),
                      (A + 1) + (A - 1) * cw + sa, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sa);
        }
        void highShelf (float hz, float db, float sr) noexcept
        {
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.14159265358979 * hz / sr;
            const double cw = std::cos (w), sw = std::sin (w), al = sw / 2.0 * std::sqrt (2.0);
            const double sa = 2.0 * std::sqrt (A) * al;
            setCoefs (A * ((A + 1) + (A - 1) * cw + sa), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - sa),
                      (A + 1) - (A - 1) * cw + sa, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sa);
        }
        void peak (float hz, float db, float q, float sr) noexcept
        {
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.14159265358979 * hz / sr;
            const double cw = std::cos (w), al = std::sin (w) / (2.0 * std::max (0.05f, q));
            setCoefs (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
        }
    };

    inline void mixInto (float* x, const float* wet, int n, float mix) noexcept
    {
        for (int i = 0; i < n; ++i) x[i] += (wet[i] - x[i]) * mix;
    }

    // ========================================================================================
    class DriveFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; reset(); }
        void reset() override
        {
            for (int c = 0; c < 2; ++c) { dcX[c] = dcY[c] = lp[c] = hold[c] = tape[c] = 0.0f; holdPh[c] = 0.0f; }
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const int type = (int) std::lround (p[0]);
            const float amt = p[1], tone = p[2], bias = p[3] * 0.6f;
            const float outG = dbToGain (p[4]);
            const float pre = dbToGain (amt * 36.0f);
            const float comp = 1.0f / std::sqrt (pre);
            const float toneA = onePoleCoef (1200.0f, sr);
            const float tapeA = onePoleCoef (9000.0f, sr);
            const float dcR = 1.0f - kTwoPi * 10.0f / sr;
            const float levels = std::exp2 (16.0f - amt * 14.0f);
            const float dsRatio = 1.0f + amt * amt * 48.0f;

            for (int c = 0; c < 2; ++c)
            {
                float* x = c == 0 ? L : R;
                for (int i = 0; i < n; ++i)
                {
                    const float dry = x[i];
                    const float s = dry * pre + bias;
                    float y;
                    switch (type)
                    {
                        case 0:  y = fastTanh (s + 0.25f * s * s * (s > 0.0f ? 0.3f : 1.0f)) * comp; break;
                        case 1:  y = fastTanh (s) * comp; break;
                        case 2:  y = clampf (s, -1.0f, 1.0f) * comp; break;
                        case 3:  y = (s >= 0.0f ? (1.0f - std::exp (-s)) : -0.6f * (1.0f - std::exp (1.6f * s))) * comp; break;
                        case 4:  { float t = (s + 1.0f) * 0.25f; t -= std::floor (t); y = (1.0f - 4.0f * std::abs (t - 0.5f)) * comp; break; }
                        case 5:  y = fsin (s * 0.25f) * comp; break;
                        case 6:  y = fastTanh (std::abs (s)) * comp; break;
                        case 7:  y = std::round (dry * levels) / levels; break;
                        case 8:
                            holdPh[c] += 1.0f;
                            if (holdPh[c] >= dsRatio) { holdPh[c] -= dsRatio; hold[c] = dry; }
                            y = hold[c];
                            break;
                        case 9:  y = clampf (fastTanh (s * 4.0f) + 0.15f, -0.85f, 1.0f) * comp; break;
                        case 10:
                        {
                            const float t = s / (1.0f + std::abs (s)) * 1.4f;
                            tape[c] += tapeA * (t - tape[c]);
                            y = tape[c] * comp * 1.3f;
                            break;
                        }
                        default: y = (s > 0.0f ? fastTanh (s * 1.5f) : fastTanh (s * 0.5f)) * comp; break;
                    }
                    // DC blocker
                    const float yd = y - dcX[c] + dcR * dcY[c];
                    dcX[c] = y;
                    dcY[c] = yd;
                    y = yd;
                    // tone tilt
                    lp[c] += toneA * (y - lp[c]);
                    const float hi = y - lp[c];
                    y = tone >= 0.0f ? y + tone * hi * 1.5f : lp[c] + (1.0f + tone) * hi;
                    x[i] = dry + (y * outG - dry) * mix;
                }
            }
        }
    private:
        float sr = 48000.0f;
        float dcX[2] {}, dcY[2] {}, lp[2] {}, hold[2] {}, holdPh[2] {}, tape[2] {};
    };

    // ========================================================================================
    class RingsFx : public FxUnit
    {
    public:
        void prepare (float s, int) override
        {
            sr = s;
            for (auto& r : res) r.buf.init ((int) (sr / 14.0f) + 8);
            reset();
        }
        void reset() override
        {
            for (int k = 0; k < kRes; ++k)
            {
                auto& r = res[k];
                r.buf.clear();
                r.lp = r.apx = r.apy = 0.0f;
                r.hz = r.target = 130.81f * ratios[k];
            }
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext& ctx) noexcept override
        {
            const float tune = std::exp2 (p[0] / 12.0f);
            const float t60 = 0.08f * std::exp2 (p[1] * 6.3f);
            const float dampHz = 1000.0f * std::exp2 (p[2] * 4.2f);
            const float a = onePoleCoef (dampHz, sr);
            const float apc = p[3] * 0.65f;
            const bool track = (int) std::lround (p[4]) == 0;

            for (int k = 0; k < kRes; ++k)
            {
                auto& r = res[k];
                if (track && ctx.numNotes > 0)
                    r.target = ctx.noteHz[k % ctx.numNotes] * (k < ctx.numNotes ? 1.0f : 2.0f) * tune;
                else if (! track)
                    r.target = 130.81f * ratios[k] * tune;
                r.hz += (r.target - r.hz) * 0.35f;
            }

            float wetL[kBlock], wetR[kBlock];
            for (int i = 0; i < n; ++i)
            {
                const float in = (L[i] + R[i]) * 0.5f * 0.35f;
                float ol = 0.0f, orr = 0.0f;
                for (int k = 0; k < kRes; ++k)
                {
                    auto& r = res[k];
                    const float period = sr / clampf (r.hz, 20.0f, sr * 0.3f);
                    const float comp = (1.0f - a) / a + (1.0f - apc) / (1.0f + apc);
                    const float D = std::max (2.0f, period - comp);
                    const float g = std::pow (10.0f, -3.0f * period / (t60 * sr));
                    float y = r.buf.read (D);
                    r.lp += a * (y - r.lp);
                    const float v = apc * r.lp + r.apx - apc * r.apy;
                    r.apx = r.lp;
                    r.apy = v;
                    r.buf.push (in + fastTanh (v * g));
                    y = v;
                    if (k & 1) { ol += y * 0.35f; orr += y * 0.65f; }
                    else       { ol += y * 0.65f; orr += y * 0.35f; }
                }
                wetL[i] = ol;
                wetR[i] = orr;
            }
            mixInto (L, wetL, n, mix);
            mixInto (R, wetR, n, mix);
        }
    private:
        static constexpr int kRes = 4;
        static constexpr float ratios[kRes] = { 1.0f, 1.5f, 2.0f, 3.0f };
        struct Res { DelayBuf buf; float lp = 0, apx = 0, apy = 0, hz = 130.81f, target = 130.81f; };
        Res res[kRes];
        float sr = 48000.0f;
    };
    constexpr float RingsFx::ratios[RingsFx::kRes];

    // ========================================================================================
    class FilterFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; f.prepare (s, (int) (s / 18.0f) + 8); reset(); }
        void reset() override { f.reset(); last = -1.0f; }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            float dryL[kBlock], dryR[kBlock];
            std::copy (L, L + n, dryL);
            std::copy (R, R + n, dryR);
            const float fc = clampf (p[1], 16.0f, sr * 0.49f);
            const float start = last > 0.0f ? last : fc;
            last = fc;
            f.process ((int) std::lround (p[0]), L, R, n, start, fc, p[2], p[3], p[4], 0.0f);
            for (int i = 0; i < n; ++i)
            {
                L[i] = dryL[i] + (L[i] - dryL[i]) * mix;
                R[i] = dryR[i] + (R[i] - dryR[i]) * mix;
            }
        }
    private:
        FilterUnit f;
        float sr = 48000.0f, last = -1.0f;
    };

    // ========================================================================================
    class ChorusFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; dl[0].init ((int) (0.08f * s)); dl[1].init ((int) (0.08f * s)); reset(); }
        void reset() override { dl[0].clear(); dl[1].clear(); fbL = fbR = 0.0f; }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float inc = p[0] / sr;
            const float base = p[2] * 0.001f * sr;
            const float dep = p[1] * 0.006f * sr;
            const float fb = p[3];
            const float width = p[4];
            float wl[kBlock], wr[kBlock];
            for (int i = 0; i < n; ++i)
            {
                ph += inc;
                if (ph >= 1.0f) ph -= 1.0f;
                dl[0].push (L[i] + fbL * fb);
                dl[1].push (R[i] + fbR * fb);
                const float l = 0.5f * (dl[0].read (base + dep * (0.5f + 0.5f * fsin (ph))) + dl[0].read (base + dep * (0.5f + 0.5f * fsin (ph + 0.5f))));
                const float r = 0.5f * (dl[1].read (base + dep * (0.5f + 0.5f * fsin (ph + 0.25f * width))) + dl[1].read (base + dep * (0.5f + 0.5f * fsin (ph + 0.5f + 0.25f * width))));
                fbL = l; fbR = r;
                const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * (0.3f + 0.7f * width);
                wl[i] = m + sd;
                wr[i] = m - sd;
            }
            mixInto (L, wl, n, mix);
            mixInto (R, wr, n, mix);
        }
    private:
        DelayBuf dl[2];
        float sr = 48000.0f, ph = 0.0f, fbL = 0.0f, fbR = 0.0f;
    };

    // ========================================================================================
    class FlangerFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; dl[0].init ((int) (0.03f * s)); dl[1].init ((int) (0.03f * s)); reset(); }
        void reset() override { dl[0].clear(); dl[1].clear(); fb[0] = fb[1] = 0.0f; }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float inc = p[0] / sr;
            const float depth = p[1];
            const float feedback = p[2];
            const float maxD = p[3] * 0.001f * sr;
            float w[2][kBlock];
            for (int i = 0; i < n; ++i)
            {
                ph += inc;
                if (ph >= 1.0f) ph -= 1.0f;
                for (int c = 0; c < 2; ++c)
                {
                    const float x = c == 0 ? L[i] : R[i];
                    const float lfo = 0.5f + 0.5f * fsin (ph + 0.25f * (float) c);
                    const float D = std::max (1.0f, maxD * (1.0f - depth * lfo) + 0.5f);
                    const float y = dl[c].read (D);
                    dl[c].push (x + fastTanh (y * feedback));
                    fb[c] = y;
                    w[c][i] = 0.5f * (x + y);
                }
            }
            mixInto (L, w[0], n, mix);
            mixInto (R, w[1], n, mix);
        }
    private:
        DelayBuf dl[2];
        float sr = 48000.0f, ph = 0.0f, fb[2] {};
    };

    // ========================================================================================
    class PhaserFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; reset(); }
        void reset() override { for (auto& c : z) for (auto& v : c) v = 0.0f; last[0] = last[1] = 0.0f; }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float depth = p[1], feedback = p[2], center = p[4];
            const int stages = juce::jlimit (2, 12, (int) std::lround (p[3]));
            ph += p[0] * (float) n / sr;
            ph -= std::floor (ph);
            float coef[2];
            for (int c = 0; c < 2; ++c)
            {
                const float fc = clampf (center * std::exp2 (depth * 2.0f * fsin (ph + 0.25f * (float) c)), 20.0f, sr * 0.45f);
                const float t = std::tan (kPi * fc / sr);
                const float target = (t - 1.0f) / (t + 1.0f);
                if (! init) a[c] = target;
                coef[c] = target;
            }
            init = true;
            for (int c = 0; c < 2; ++c)
            {
                float* x = c == 0 ? L : R;
                const float a0 = a[c], da = (coef[c] - a0) / (float) n;
                float ac = a0;
                for (int i = 0; i < n; ++i)
                {
                    ac += da;
                    const float in = x[i];
                    float y = in + last[c] * feedback;
                    for (int s = 0; s < stages; ++s)
                    {
                        const float o = ac * y + z[c][s];
                        z[c][s] = y - ac * o;
                        y = o;
                    }
                    last[c] = fastTanh (y);
                    x[i] = in * (1.0f - 0.5f * mix) + y * 0.5f * mix;
                }
                a[c] = coef[c];
            }
        }
    private:
        float sr = 48000.0f, ph = 0.0f;
        float z[2][12] {};
        float last[2] {}, a[2] {};
        bool init = false;
    };

    // ========================================================================================
    class DimensionFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; dl.init ((int) (0.06f * s)); reset(); }
        void reset() override { dl.clear(); }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float base = (4.0f + p[0] * 16.0f) * 0.001f * sr;
            const float inc = p[1] / sr;
            const float dep = (0.1f + p[2] * 1.9f) * 0.001f * sr;
            const float width = p[3];
            float wl[kBlock], wr[kBlock];
            for (int i = 0; i < n; ++i)
            {
                ph += inc;
                if (ph >= 1.0f) ph -= 1.0f;
                dl.push (0.5f * (L[i] + R[i]));
                const float s1 = fsin (ph), s2 = fsin (ph * 0.73f + 0.33f);
                const float a = dl.read (base + dep * s1 + dep);
                const float b = dl.read (base * 1.31f - dep * s1 + dep);
                const float c = dl.read (base * 0.77f + dep * s2 + dep);
                const float l = a - 0.35f * b + 0.2f * c;
                const float r = b - 0.35f * a - 0.2f * c;
                const float m = 0.5f * (l + r), sd = 0.5f * (l - r) * width;
                wl[i] = L[i] * 0.6f + (m + sd) * 0.8f;
                wr[i] = R[i] * 0.6f + (m - sd) * 0.8f;
            }
            mixInto (L, wl, n, mix);
            mixInto (R, wr, n, mix);
        }
    private:
        DelayBuf dl;
        float sr = 48000.0f, ph = 0.0f;
    };

    // ========================================================================================
    class DelayFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; dl[0].init ((int) (4.2f * s)); dl[1].init ((int) (4.2f * s)); reset(); }
        void reset() override
        {
            dl[0].clear(); dl[1].clear();
            for (int c = 0; c < 2; ++c) { lp[c] = hp[c] = fbv[c] = 0.0f; }
            cur = -1.0f;
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext& ctx) noexcept override
        {
            const int mode = (int) std::lround (p[0]);
            const bool sync = p[1] >= 0.5f;
            float target = sync ? (float) (TempoDiv::beats ((int) std::lround (p[2])) * 60.0 / ctx.bpm * sr) : p[3] * 0.001f * sr;
            target = clampf (target, 16.0f, (float) dl[0].size() - 8.0f);
            if (cur < 0.0f) cur = target;
            const float fb = p[4];
            const float lpA = onePoleCoef (p[5], sr), hpA = onePoleCoef (p[6], sr);
            const float wow = p[7] + (mode == 2 ? 0.25f : 0.0f);
            const float wowDepth = wow * 0.004f * sr;
            float wl[kBlock], wr[kBlock];
            for (int i = 0; i < n; ++i)
            {
                cur += (target - cur) * 0.0015f;
                wph += 0.55f / sr;
                if (wph >= 1.0f) wph -= 1.0f;
                fph += 6.3f / sr;
                if (fph >= 1.0f) fph -= 1.0f;
                const float mod = wowDepth * (0.5f + 0.5f * fsin (wph)) + wowDepth * 0.08f * fsin (fph);
                const float dL = cur + mod, dR = cur + mod * 0.9f + (mode == 0 ? 0.0f : 0.0f);
                float yl = dl[0].read (dL), yr = dl[1].read (dR);
                // feedback filtering
                for (int c = 0; c < 2; ++c)
                {
                    float& y = c == 0 ? yl : yr;
                    lp[c] += lpA * (y - lp[c]);
                    hp[c] += hpA * (lp[c] - hp[c]);
                    y = lp[c] - hp[c];
                    if (mode == 2) y = fastTanh (y * 1.2f) * 0.85f;
                }
                if (mode == 1)
                {
                    const float in = 0.5f * (L[i] + R[i]);
                    dl[0].push (in + yr * fb);
                    dl[1].push (yl * fb);
                }
                else
                {
                    dl[0].push (L[i] + yl * fb);
                    dl[1].push (R[i] + yr * fb);
                }
                wl[i] = yl;
                wr[i] = yr;
            }
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * (1.0f - 0.5f * mix) + wl[i] * mix;
                R[i] = R[i] * (1.0f - 0.5f * mix) + wr[i] * mix;
            }
        }
    private:
        DelayBuf dl[2];
        float sr = 48000.0f, cur = -1.0f, wph = 0.0f, fph = 0.0f;
        float lp[2] {}, hp[2] {}, fbv[2] {};
    };

    // ========================================================================================
    /** Feedback delay whose every repeat is pitch shifted (echoes drift like red-shifted light). */
    class RedshiftFx : public FxUnit
    {
    public:
        void prepare (float s, int) override
        {
            sr = s;
            win = std::max (256.0f, 0.06f * s);
            for (int c = 0; c < 2; ++c)
            {
                dl[c].init ((int) (4.2f * s));
                ps[c].init ((int) (win * 2.0f) + 8);
                for (auto& a : ap[c]) a.init ((int) (0.05f * s));
            }
            reset();
        }
        void reset() override
        {
            for (int c = 0; c < 2; ++c)
            {
                dl[c].clear();
                ps[c].clear();
                for (auto& a : ap[c]) a.clear();
                tone[c] = 0.0f;
                psPh[c] = 0.0f;
            }
            cur = -1.0f;
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext& ctx) noexcept override
        {
            const bool sync = p[0] >= 0.5f;
            float target = sync ? (float) (TempoDiv::beats ((int) std::lround (p[1])) * 60.0 / ctx.bpm * sr) : p[2] * 0.001f * sr;
            target = clampf (target, 32.0f, (float) dl[0].size() - 8.0f);
            if (cur < 0.0f) cur = target;
            const float ratio = std::exp2 (p[3] / 12.0f);
            const float fb = p[4];
            const float diff = p[5] * 0.62f;
            const float toneA = onePoleCoef (p[6], sr);
            const float apLen[4] = { 0.0113f * sr, 0.0071f * sr, 0.0047f * sr, 0.0031f * sr };
            float wl[kBlock], wr[kBlock];

            for (int i = 0; i < n; ++i)
            {
                cur += (target - cur) * 0.002f;
                for (int c = 0; c < 2; ++c)
                {
                    const float x = c == 0 ? L[i] : R[i];
                    const float D = c == 0 ? cur : cur * 1.07f;
                    const float y = dl[c].read (std::min (D, (float) dl[c].size() - 8.0f));

                    // two-tap rotating pitch shifter
                    ps[c].push (y);
                    psPh[c] += 1.0f - ratio;
                    if (psPh[c] >= win) psPh[c] -= win;
                    if (psPh[c] < 0.0f) psPh[c] += win;
                    float d1 = psPh[c], d2 = psPh[c] + win * 0.5f;
                    if (d2 >= win) d2 -= win;
                    const float g1 = hann() (d1 / win), g2 = hann() (d2 / win);
                    float s = ps[c].read (d1 + 1.0f) * g1 + ps[c].read (d2 + 1.0f) * g2;

                    // diffusion
                    for (int k = 0; k < 4; ++k)
                    {
                        const float dd = ap[c][k].read (apLen[k] * (c == 0 ? 1.0f : 1.13f));
                        const float v = s + dd * diff;
                        ap[c][k].push (v);
                        s = dd - v * diff;
                    }
                    tone[c] += toneA * (s - tone[c]);
                    s = tone[c];
                    dl[c].push (x + fastTanh (s * fb));
                    (c == 0 ? wl : wr)[i] = s;
                }
            }
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * (1.0f - 0.5f * mix) + wl[i] * mix;
                R[i] = R[i] * (1.0f - 0.5f * mix) + wr[i] * mix;
            }
        }
    private:
        DelayBuf dl[2], ps[2], ap[2][4];
        float sr = 48000.0f, win = 2048.0f, cur = -1.0f;
        float psPh[2] {}, tone[2] {};
    };

    // ========================================================================================
    /** Granular cloud: grains of the recent input, scattered, re-pitched and fed back. */
    class NebulaFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; buf[0].init ((int) (4.0f * s)); buf[1].init ((int) (4.0f * s)); reset(); }
        void reset() override
        {
            buf[0].clear(); buf[1].clear();
            for (auto& g : grains) g.active = false;
            countdown = 0.0f;
            writePos = 0.0;
            lastL = lastR = 0.0f;
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float size = p[0], density = std::max (0.5f, p[1]), spray = p[2];
            const float pitch = p[3], pitchRand = p[4], fb = p[5];
            const bool freeze = p[6] >= 0.5f;
            const float reverse = p[7], width = p[8];
            const float len = std::max (64.0f, size * sr);
            const float norm = 1.4f / std::sqrt (std::max (1.0f, density * size));
            const int bsize = buf[0].size();
            float wl[kBlock], wr[kBlock];

            for (int i = 0; i < n; ++i)
            {
                countdown -= 1.0f;
                if (countdown <= 0.0f)
                {
                    countdown += sr / density * (0.6f + 0.8f * rng.next01());
                    for (auto& g : grains)
                    {
                        if (g.active) continue;
                        float ratio = std::exp2 ((pitch + pitchRand * rng.nextBi()) / 12.0f);
                        if (rng.next01() < reverse) ratio = -ratio;
                        const float need = len * std::max (0.0f, ratio - 1.0f) + (ratio < 0.0f ? len * -ratio : 0.0f);
                        const float back = need + 64.0f + spray * 1.5f * sr * rng.next01();
                        g.pos = (double) buf[0].w - (double) std::min (back, (float) bsize - len * 2.0f - 64.0f);
                        g.ratio = ratio;
                        g.t = 0.0f;
                        g.inc = 1.0f / len;
                        float l, r;
                        panGains (rng.nextBi() * width, l, r);
                        g.gl = l; g.gr = r;
                        g.active = true;
                        break;
                    }
                }

                float ol = 0.0f, orr = 0.0f;
                for (auto& g : grains)
                {
                    if (! g.active) continue;
                    const float w = hann() (g.t);
                    ol += buf[0].at (g.pos) * w * g.gl;
                    orr += buf[1].at (g.pos) * w * g.gr;
                    g.pos += (double) g.ratio;
                    g.t += g.inc;
                    if (g.t >= 1.0f) g.active = false;
                }
                ol *= norm;
                orr *= norm;
                lastL = ol; lastR = orr;
                if (! freeze)
                {
                    buf[0].push (L[i] + fastTanh (ol * fb));
                    buf[1].push (R[i] + fastTanh (orr * fb));
                }
                wl[i] = ol;
                wr[i] = orr;
            }
            mixInto (L, wl, n, mix);
            mixInto (R, wr, n, mix);
        }
    private:
        struct G { bool active = false; double pos = 0; float ratio = 1, t = 0, inc = 0, gl = 1, gr = 1; };
        DelayBuf buf[2];
        G grains[32];
        float sr = 48000.0f, countdown = 0.0f, lastL = 0.0f, lastR = 0.0f;
        double writePos = 0.0;
        Rng rng { freshSeed() };
    };

    // ========================================================================================
    /** 8-line feedback delay network reverb. */
    class AtmosFx : public FxUnit
    {
    public:
        void prepare (float s, int) override
        {
            sr = s;
            pre.init ((int) (0.3f * s));
            for (auto& d : lines) d.init ((int) (0.25f * s));
            for (auto& a : diff) a.init ((int) (0.03f * s));
            reset();
        }
        void reset() override
        {
            pre.clear();
            for (auto& d : lines) d.clear();
            for (auto& a : diff) a.clear();
            for (auto& v : damp) v = 0.0f;
            hpL = hpR = 0.0f;
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            static const float lens[4][8] = {
                {  659,  797,  919, 1031, 1153, 1279, 1381, 1523 },   // plate
                { 1201, 1453, 1621, 1823, 2063, 2297, 2539, 2803 },   // hall
                { 2011, 2459, 2833, 3229, 3613, 4021, 4447, 4931 },   // space
                {  373,  461,  557,  619,  701,  797,  883,  977 },   // room
            };
            static const float difLen[4] = { 142.0f, 107.0f, 379.0f, 277.0f };
            const int mode = juce::jlimit (0, 3, (int) std::lround (p[0]));
            const float size = 0.5f + p[1];
            const float t60 = p[2];
            const float preD = std::max (1.0f, p[3] * 0.001f * sr);
            const float dampA = onePoleCoef (p[4], sr);
            const float lowA = onePoleCoef (p[5], sr);
            const float modD = p[6] * 10.0f * sr / 48000.0f;
            const float width = p[7];
            const float dg = mode == 0 ? 0.72f : (mode == 2 ? 0.75f : 0.62f);
            const float scale = sr / 48000.0f;

            float L8[8], g8[8];
            for (int k = 0; k < 8; ++k)
            {
                L8[k] = lens[mode][k] * size * scale;
                g8[k] = std::pow (10.0f, -3.0f * L8[k] / (t60 * sr));
            }

            float wl[kBlock], wr[kBlock];
            for (int i = 0; i < n; ++i)
            {
                pre.push (0.5f * (L[i] + R[i]));
                float x = pre.read (preD);
                hpL += lowA * (x - hpL);
                x -= hpL;
                for (int k = 0; k < 4; ++k)
                {
                    const float d = diff[k].read (difLen[k] * scale * (0.6f + 0.4f * size));
                    const float v = x + d * dg;
                    diff[k].push (v);
                    x = d - v * dg;
                }
                // side input from the stereo difference keeps width
                const float side = 0.5f * (L[i] - R[i]) * 0.5f;

                mph += 0.37f / sr;
                if (mph >= 1.0f) mph -= 1.0f;
                float y[8], sum = 0.0f;
                for (int k = 0; k < 8; ++k)
                {
                    const float m = modD > 0.0f ? modD * (1.0f + fsin (mph * (1.0f + 0.31f * (float) k) + 0.125f * (float) k)) : 0.0f;
                    float v = lines[k].read (L8[k] + m);
                    damp[k] += dampA * (v - damp[k]);
                    v = damp[k];
                    y[k] = v;
                    sum += v;
                }
                sum *= 0.25f;   // Householder: 2/N
                float ol = 0.0f, orr = 0.0f;
                for (int k = 0; k < 8; ++k)
                {
                    const float in = (k & 1) ? (x - side) : (x + side);
                    lines[k].push (in * 0.5f + (y[k] - sum) * g8[k]);
                    ol += y[k] * ((k & 2) ? -1.0f : 1.0f);
                    orr += y[k] * ((k & 1) ? -1.0f : 1.0f);
                }
                ol *= 0.4f; orr *= 0.4f;
                const float m = 0.5f * (ol + orr), sd = 0.5f * (ol - orr) * width;
                wl[i] = m + sd;
                wr[i] = m - sd;
            }
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * (1.0f - 0.5f * mix) + wl[i] * mix;
                R[i] = R[i] * (1.0f - 0.5f * mix) + wr[i] * mix;
            }
        }
    private:
        DelayBuf pre, lines[8], diff[4];
        float damp[8] {};
        float sr = 48000.0f, hpL = 0.0f, hpR = 0.0f, mph = 0.0f;
    };

    // ========================================================================================
    class CompFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; reset(); }
        void reset() override { env = 0.0f; }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float thr = p[0], ratio = std::max (1.0f, p[1]);
            const float att = std::exp (-1.0f / (std::max (0.05f, p[2]) * 0.001f * sr));
            const float rel = std::exp (-1.0f / (std::max (5.0f, p[3]) * 0.001f * sr));
            const float makeup = p[4];
            const float slope = 1.0f - 1.0f / ratio;
            for (int i = 0; i < n; ++i)
            {
                const float pk = std::max (std::abs (L[i]), std::abs (R[i]));
                const float db = gainToDb (pk);
                const float over = db - thr;
                float gr = 0.0f;
                if (over >= 3.0f) gr = over * slope;
                else if (over > -3.0f) gr = slope * (over + 3.0f) * (over + 3.0f) / 12.0f;
                env = gr > env ? att * env + (1.0f - att) * gr : rel * env + (1.0f - rel) * gr;
                const float g = dbToGain (makeup - env);
                L[i] += (L[i] * g - L[i]) * mix;
                R[i] += (R[i] * g - R[i]) * mix;
            }
        }
    private:
        float sr = 48000.0f, env = 0.0f;
    };

    // ========================================================================================
    /** Three-band upward/downward compressor. */
    class OttFx : public FxUnit
    {
    public:
        void prepare (float s, int) override
        {
            sr = s;
            for (int c = 0; c < 2; ++c) { lo[c].set (120.0f, 0.5f, sr); mid[c].set (2500.0f, 0.5f, sr); }
            reset();
        }
        void reset() override
        {
            for (int c = 0; c < 2; ++c) { lo[c].reset(); mid[c].reset(); }
            for (int b = 0; b < 3; ++b) { env[b] = 0.0f; gain[b] = 1.0f; }
            ctr = 0;
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float time = 0.2f + p[0] * 2.5f;
            const float up = p[1], down = p[2];
            const float bandGain[3] = { dbToGain (p[3]), dbToGain (p[4]), dbToGain (p[5]) };
            const float outG = dbToGain (p[6]);
            const float att = std::exp (-1.0f / (0.003f * time * sr));
            const float rel = std::exp (-1.0f / (0.08f * time * sr));
            const float downRatio = 1.0f + 60.0f * down;
            for (int i = 0; i < n; ++i)
            {
                float band[3][2];
                for (int c = 0; c < 2; ++c)
                {
                    const float x = c == 0 ? L[i] : R[i];
                    const float l = lo[c].lp (x);
                    const float rest = x - l;
                    const float m = mid[c].lp (rest);
                    band[0][c] = l;
                    band[1][c] = m;
                    band[2][c] = rest - m;
                }
                const bool update = (ctr++ & 7) == 0;
                float yl = 0.0f, yr = 0.0f;
                for (int b = 0; b < 3; ++b)
                {
                    const float lv = std::max (std::abs (band[b][0]), std::abs (band[b][1]));
                    env[b] = lv > env[b] ? att * env[b] + (1.0f - att) * lv : rel * env[b] + (1.0f - rel) * lv;
                    if (update)
                    {
                        const float db = gainToDb (env[b] + 1.0e-7f);
                        float g = 0.0f;
                        const float thrDown = -26.0f, thrUp = -42.0f;
                        if (db > thrDown) g = -(db - thrDown) * (1.0f - 1.0f / downRatio);
                        else if (db < thrUp && db > -85.0f) g = std::min (20.0f, (thrUp - db) * up * 0.8f);
                        targetGain[b] = dbToGain (g);
                    }
                    gain[b] += (targetGain[b] - gain[b]) * 0.02f;
                    const float gg = gain[b] * bandGain[b];
                    yl += band[b][0] * gg;
                    yr += band[b][1] * gg;
                }
                L[i] += (yl * outG - L[i]) * mix;
                R[i] += (yr * outG - R[i]) * mix;
            }
        }
    private:
        Svf lo[2], mid[2];
        float env[3] {}, gain[3] { 1, 1, 1 }, targetGain[3] { 1, 1, 1 };
        float sr = 48000.0f;
        unsigned ctr = 0;
    };

    // ========================================================================================
    class EqFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; reset(); }
        void reset() override { for (auto& b : bq) b.reset(); for (auto& v : last) v = -999.0f; }
        void process (float* L, float* R, int n, const float* p, float, const FxContext&) noexcept override
        {
            bool changed = false;
            for (int k = 0; k < 7; ++k) if (p[k] != last[k]) { changed = true; last[k] = p[k]; }
            if (changed)
            {
                bq[0].lowShelf (p[0], p[1], sr);
                bq[1].peak (p[2], p[3], p[4], sr);
                bq[2].highShelf (p[5], p[6], sr);
            }
            const bool act[3] = { std::abs (p[1]) > 0.01f, std::abs (p[3]) > 0.01f, std::abs (p[6]) > 0.01f };
            for (int b = 0; b < 3; ++b)
            {
                if (! act[b]) continue;
                for (int i = 0; i < n; ++i) { L[i] = bq[b].tick (L[i], 0); R[i] = bq[b].tick (R[i], 1); }
            }
        }
    private:
        Biquad bq[3];
        float last[7] {};
        float sr = 48000.0f;
    };

    // ========================================================================================
    class LofiFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; dl[0].init ((int) (0.05f * s)); dl[1].init ((int) (0.05f * s)); reset(); }
        void reset() override
        {
            dl[0].clear(); dl[1].clear();
            for (int c = 0; c < 2; ++c) { hold[c] = lp1[c] = lp2[c] = 0.0f; }
            ph = 0.0f; crackle = 0.0f;
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            const float levels = std::exp2 (p[0] - 1.0f);
            const float step = clampf (p[1] / sr, 0.0f, 1.0f);
            const float wow = p[2], flutter = p[3], hiss = p[4] * 0.03f, crk = p[5];
            const float toneA = onePoleCoef (p[6], sr);
            float wl[kBlock], wr[kBlock];
            for (int i = 0; i < n; ++i)
            {
                wph += 0.45f / sr; if (wph >= 1.0f) wph -= 1.0f;
                fph += 7.7f / sr; if (fph >= 1.0f) fph -= 1.0f;
                const float D = 8.0f + (wow * 0.0035f * sr) * (0.5f + 0.5f * fsin (wph)) + (flutter * 0.0004f * sr) * (0.5f + 0.5f * fsin (fph));
                ph += step;
                const bool take = ph >= 1.0f;
                if (take) ph -= 1.0f;
                if (rng.next01() < crk * 0.0008f) crackle = (0.3f + 0.7f * rng.next01()) * (rng.next01() < 0.5f ? -1.0f : 1.0f);
                for (int c = 0; c < 2; ++c)
                {
                    const float x = c == 0 ? L[i] : R[i];
                    dl[c].push (x);
                    float y = dl[c].read (D);
                    if (take || step >= 0.999f) hold[c] = y;
                    y = hold[c];
                    y = std::round (y * levels) / levels;
                    lp1[c] += toneA * (y - lp1[c]);
                    lp2[c] += toneA * (lp1[c] - lp2[c]);
                    y = lp2[c] + rng.nextBi() * hiss + crackle * 0.25f;
                    (c == 0 ? wl : wr)[i] = y;
                }
                crackle *= 0.55f;
            }
            mixInto (L, wl, n, mix);
            mixInto (R, wr, n, mix);
        }
    private:
        DelayBuf dl[2];
        float sr = 48000.0f, ph = 0.0f, wph = 0.0f, fph = 0.0f, crackle = 0.0f;
        float hold[2] {}, lp1[2] {}, lp2[2] {};
        Rng rng { freshSeed() };
    };

    // ========================================================================================
    /** Frequency shifter (Hilbert pair) and ring modulator. */
    class ShiftFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; reset(); }
        void reset() override
        {
            for (auto& c : st) for (auto& s : c) s = Sec();
            for (auto& d : delay1) d = 0.0f;
            for (auto& f : fbv) f = 0.0f;
        }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext&) noexcept override
        {
            static const float a1[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
            static const float a2[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
            const int mode = (int) std::lround (p[0]);
            const float freq = p[1];
            const float stereo = p[2];
            const float fb = p[3];
            float w[2][kBlock];
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const float f = freq * (c == 1 ? (1.0f + stereo * 0.5f) : 1.0f);
                    phs[c] += f / sr;
                    phs[c] -= std::floor (phs[c]);
                    const float x = (c == 0 ? L[i] : R[i]) + fbv[c] * fb;
                    float y;
                    if (mode == 2)
                        y = x * fsin (phs[c] + 0.25f);
                    else
                    {
                        float u = x, v = x;
                        for (int k = 0; k < 4; ++k)
                        {
                            u = st[c][k].tick (u, a1[k] * a1[k]);
                            v = st[c][k + 4].tick (v, a2[k] * a2[k]);
                        }
                        const float I = delay1[c];
                        delay1[c] = u;
                        const float Q = v;
                        const float co = fsin (phs[c] + 0.25f), si = fsin (phs[c]);
                        y = mode == 0 ? I * co - Q * si : I * co + Q * si;
                    }
                    fbv[c] = fastTanh (y);
                    w[c][i] = y;
                }
            }
            mixInto (L, w[0], n, mix);
            mixInto (R, w[1], n, mix);
        }
    private:
        struct Sec
        {
            float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            inline float tick (float x, float a) noexcept
            {
                const float y = a * (x + y2) - x2;
                x2 = x1; x1 = x;
                y2 = y1; y1 = y;
                return y;
            }
        };
        Sec st[2][8];
        float delay1[2] {}, fbv[2] {};
        float phs[2] {};
        float sr = 48000.0f;
    };

    // ========================================================================================
    class GateFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; reset(); }
        void reset() override { g = 1.0f; counter = 0.0; }
        void process (float* L, float* R, int n, const float* p, float mix, const FxContext& ctx) noexcept override
        {
            static const char* patterns[16] = {
                "x-x-x-x-x-x-x-x-", "-x-x-x-x-x-x-x-x", "xx-xx-x-xx-xx-x-", "x-xxx-x-x-xxx-xx",
                "xxx-xx-xx-xxx-x-", "xxxx----xx-x----", "x-xxx-xxx-xxx-xx", "x--x--x--x--x--x",
                "x--x--x---x--x--", "xxxxxxxx--------", "x-x-x---x-x-x---", "x-x--xx-x--x-xx-",
                "xxxxxxxxxxxxxxxx", "x-x-xxx-xxx-x-x-", "x--x--x--x--x---", "x-x--x-x--x-x--x" };
            const int pat = juce::jlimit (0, 15, (int) std::lround (p[0]));
            const double stepBeats = TempoDiv::beats ((int) std::lround (p[1]));
            const float depth = p[2];
            const float smooth = p[3];
            const float swing = p[4];
            const double stepSamples = stepBeats * 60.0 / ctx.bpm * sr;
            const float coef = 1.0f - std::exp (-1.0f / std::max (1.0f, smooth * 0.25f * (float) stepSamples + 8.0f));
            double pos = ctx.playing ? ctx.ppq / stepBeats : counter;

            for (int i = 0; i < n; ++i)
            {
                double beatPos = pos + (double) i / stepSamples;
                long long stepIdx = (long long) std::floor (beatPos);
                double frac = beatPos - (double) stepIdx;
                // swing delays odd steps
                const bool odd = (stepIdx & 1) != 0;
                bool on;
                const int s = (int) (((stepIdx % 16) + 16) % 16);
                if (odd && frac < (double) swing * 0.5) on = patterns[pat][(s + 15) % 16] == 'x';
                else on = patterns[pat][s] == 'x';
                float target = on ? 1.0f : 1.0f - depth;
                if (pat == 12) target = 1.0f - depth * (1.0f - (float) ((s % 4) + 1) / 4.0f * (float) (1.0 - frac * 0.5));
                g += (target - g) * coef;
                L[i] += (L[i] * g - L[i]) * mix;
                R[i] += (R[i] * g - R[i]) * mix;
            }
            counter = pos + (double) n / stepSamples;
        }
    private:
        float sr = 48000.0f, g = 1.0f;
        double counter = 0.0;
    };

    // ========================================================================================
    class UtilityFx : public FxUnit
    {
    public:
        void prepare (float s, int) override { sr = s; reset(); }
        void reset() override { lpL = lpR = 0.0f; }
        void process (float* L, float* R, int n, const float* p, float, const FxContext&) noexcept override
        {
            const float width = p[0];
            const float bassHz = p[1];
            const float a = onePoleCoef (std::max (10.0f, bassHz), sr);
            float pl, pr;
            panGains (p[2], pl, pr);
            pl = std::min (1.0f, pl); pr = std::min (1.0f, pr);
            const float gain = dbToGain (p[3]);
            for (int i = 0; i < n; ++i)
            {
                float l = L[i], r = R[i];
                if (bassHz > 1.0f)
                {
                    lpL += a * (l - lpL);
                    lpR += a * (r - lpR);
                    const float lowMono = 0.5f * (lpL + lpR);
                    l = l - lpL + lowMono;
                    r = r - lpR + lowMono;
                }
                const float m = 0.5f * (l + r), s = 0.5f * (l - r) * width;
                L[i] = (m + s) * pl * gain;
                R[i] = (m - s) * pr * gain;
            }
        }
    private:
        float sr = 48000.0f, lpL = 0.0f, lpR = 0.0f;
    };
}

// ============================================================================================
FxChain::FxChain()
{
    units[fxDrive] = std::make_unique<DriveFx>();
    units[fxRings] = std::make_unique<RingsFx>();
    units[fxFilter] = std::make_unique<FilterFx>();
    units[fxChorus] = std::make_unique<ChorusFx>();
    units[fxFlanger] = std::make_unique<FlangerFx>();
    units[fxPhaser] = std::make_unique<PhaserFx>();
    units[fxDimension] = std::make_unique<DimensionFx>();
    units[fxDelay] = std::make_unique<DelayFx>();
    units[fxRedshift] = std::make_unique<RedshiftFx>();
    units[fxNebula] = std::make_unique<NebulaFx>();
    units[fxAtmos] = std::make_unique<AtmosFx>();
    units[fxComp] = std::make_unique<CompFx>();
    units[fxOtt] = std::make_unique<OttFx>();
    units[fxEq] = std::make_unique<EqFx>();
    units[fxLofi] = std::make_unique<LofiFx>();
    units[fxShift] = std::make_unique<ShiftFx>();
    units[fxGate] = std::make_unique<GateFx>();
    units[fxUtility] = std::make_unique<UtilityFx>();
    setOrder (defaultOrder());
    for (auto& a : activity) a.store (0.0f);
}

FxChain::~FxChain() = default;

std::array<int, kNumFx> FxChain::defaultOrder() noexcept
{
    // a musical default: tone shaping first, modulation, space, dynamics last
    return { fxDrive, fxShift, fxRings, fxFilter, fxLofi, fxChorus, fxFlanger, fxPhaser, fxDimension,
             fxGate, fxNebula, fxRedshift, fxDelay, fxAtmos, fxEq, fxComp, fxOtt, fxUtility };
}

void FxChain::prepare (float sampleRate, int maxBlock)
{
    sr = sampleRate;
    dcR = 1.0f - 6.2831853f * 6.0f / std::max (8000.0f, sampleRate);   // ~6 Hz
    dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
    for (auto& u : units) u->prepare (sampleRate, maxBlock);
    for (auto& w : wasOn) w = false;
}

void FxChain::reset()
{
    for (auto& u : units) u->reset();
    dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
}

std::array<int, kNumFx> FxChain::getOrder() const noexcept
{
    std::array<int, kNumFx> o {};
    for (int i = 0; i < kNumFx; ++i) o[(size_t) i] = order[(size_t) i].load (std::memory_order_relaxed);
    return o;
}

void FxChain::setOrder (const std::array<int, kNumFx>& o) noexcept
{
    // validate: must be a permutation
    bool seen[kNumFx] {};
    bool ok = true;
    for (int v : o)
    {
        if (v < 0 || v >= kNumFx || seen[v]) { ok = false; break; }
        seen[v] = true;
    }
    const auto use = ok ? o : defaultOrder();
    for (int i = 0; i < kNumFx; ++i) order[(size_t) i].store (use[(size_t) i], std::memory_order_relaxed);
}

void FxChain::move (int from, int to) noexcept
{
    auto o = getOrder();
    from = juce::jlimit (0, kNumFx - 1, from);
    to = juce::jlimit (0, kNumFx - 1, to);
    if (from == to) return;
    const int v = o[(size_t) from];
    if (from < to) for (int i = from; i < to; ++i) o[(size_t) i] = o[(size_t) i + 1];
    else           for (int i = from; i > to; --i) o[(size_t) i] = o[(size_t) i - 1];
    o[(size_t) to] = v;
    setOrder (o);
}

juce::String FxChain::orderToString() const
{
    juce::StringArray s;
    for (int v : getOrder()) s.add (ParamRegistry::fxIds()[v]);
    return s.joinIntoString (",");
}

void FxChain::orderFromString (const juce::String& str)
{
    auto toks = juce::StringArray::fromTokens (str, ",", "");
    std::array<int, kNumFx> o {};
    int k = 0;
    bool seen[kNumFx] {};
    for (auto& t : toks)
    {
        const int idx = ParamRegistry::fxIds().indexOf (t.trim());
        if (idx >= 0 && ! seen[idx] && k < kNumFx) { o[(size_t) k++] = idx; seen[idx] = true; }
    }
    for (int f : defaultOrder())
        if (! seen[f] && k < kNumFx) { o[(size_t) k++] = f; seen[f] = true; }
    setOrder (o);
}

void FxChain::process (float* L, float* R, int n, const ParamView& pv, const FxContext& ctx) noexcept
{
    // DC blocker: 1:1 FM, folding and asymmetric drive can all leave a 0 Hz component behind
    float* ch[2] = { L, R };
    for (int c = 0; c < 2; ++c)
    {
        float x1 = dcX[c], y1 = dcY[c];
        float* x = ch[c];
        for (int i = 0; i < n; ++i)
        {
            const float y = x[i] - x1 + dcR * y1;
            x1 = x[i];
            y1 = y;
            x[i] = y;
        }
        dcX[c] = x1;
        dcY[c] = y1;
    }

    const auto& ix = ParamRegistry::get().idx();
    for (int k = 0; k < kNumFx; ++k)
    {
        const int f = order[(size_t) k].load (std::memory_order_relaxed);
        const auto& fi = ix.fx[(size_t) f];
        if (! pv.on (fi.on))
        {
            wasOn[(size_t) f] = false;
            activity[(size_t) f].store (0.0f, std::memory_order_relaxed);
            continue;
        }
        if (! wasOn[(size_t) f])
        {
            units[(size_t) f]->reset();
            wasOn[(size_t) f] = true;
        }
        float p[12];
        for (int i = 0; i < fi.numP; ++i) p[i] = pv.get (fi.p[(size_t) i]);
        const float mix = fi.mix >= 0 ? pv.get (fi.mix) : 1.0f;
        units[(size_t) f]->process (L, R, n, p, mix, ctx);

        float pk = 0.0f;
        for (int i = 0; i < n; ++i) pk = std::max (pk, std::abs (L[i]) + std::abs (R[i]));
        const float prev = activity[(size_t) f].load (std::memory_order_relaxed);
        activity[(size_t) f].store (std::max (pk * 0.5f, prev * 0.97f), std::memory_order_relaxed);
    }
}

} // namespace planets
