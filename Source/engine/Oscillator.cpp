#include "Oscillator.h"
#include "Shapers.h"

namespace planets
{
namespace
{
    struct Luts
    {
        static constexpr int kSin = 4096;
        static constexpr int kWin = 1024;
        float sinT[kSin + 1];
        float hann[kWin + 1], tukey[kWin + 1], perc[kWin + 1];

        Luts()
        {
            for (int i = 0; i <= kSin; ++i) sinT[i] = (float) std::sin (2.0 * 3.14159265358979 * i / kSin);
            for (int i = 0; i <= kWin; ++i)
            {
                const double x = (double) i / kWin;
                hann[i] = (float) (0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * x));
                const double a = 0.5;   // tukey taper fraction
                if (x < a * 0.5)       tukey[i] = (float) (0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * x / a));
                else if (x > 1 - a * 0.5) tukey[i] = (float) (0.5 - 0.5 * std::cos (2.0 * 3.14159265358979 * (1.0 - x) / a));
                else tukey[i] = 1.0f;
                const double att = 0.04;
                perc[i] = (float) (x < att ? x / att : std::exp (-(x - att) * 5.0) * (1.0 - std::pow ((x - att) / (1.0 - att), 8.0)));
            }
        }
    };
    const Luts& luts() { static const Luts l; return l; }

    inline float lutSin (float ph) noexcept
    {
        const auto& L = luts();
        ph -= std::floor (ph);
        const float x = ph * (float) Luts::kSin;
        const int i = (int) x;
        const float t = x - (float) i;
        return L.sinT[i] + t * (L.sinT[i + 1] - L.sinT[i]);
    }

    inline float lutWin (const float* table, float x) noexcept
    {
        x = clamp01 (x) * (float) Luts::kWin;
        const int i = std::min ((int) x, Luts::kWin - 1);
        const float t = x - (float) i;
        return table[i] + t * (table[i + 1] - table[i]);
    }

    inline float wrap01 (float p) noexcept { return p - std::floor (p); }
    inline float tension (float p, float K) noexcept { const float d = p + K * (1.0f - p); return d > 1.0e-9f ? p / d : 0.0f; }

    struct UniLayout
    {
        int n = 1;
        float hz[kMaxUnison] {};
        float gl[kMaxUnison] {}, gr[kMaxUnison] {}, w[kMaxUnison] {};
    };

    void layoutUnison (OscState& st, const OscBlock& p, float sr, UniLayout& u) noexcept
    {
        const int U = juce::jlimit (1, kMaxUnison, p.uni);
        u.n = U;
        const float spread = std::pow (clamp01 (p.detune), 1.6f);
        float sumW2 = 0.0f;

        // slow analog drift per voice
        if (p.driftCents > 0.01f)
        {
            if (--st.driftCounter <= 0)
            {
                st.driftCounter = 200 + (int) (st.rng.next01() * 300.0f);
                for (int k = 0; k < U; ++k) st.driftTarget[k] = st.rng.nextBi();
            }
            for (int k = 0; k < U; ++k) st.drift[k] += (st.driftTarget[k] - st.drift[k]) * 0.004f;
        }

        for (int k = 0; k < U; ++k)
        {
            const float x = U == 1 ? 0.0f : -1.0f + 2.0f * (float) k / (float) (U - 1);
            float semi = 0.0f;
            switch (p.uniMode)
            {
                case 1:  semi = x * (0.3f + 0.7f * x * x) * spread * 1.4f; break;
                case 2:  semi = x * spread + ((k % 2) ? 12.0f : 0.0f); break;
                case 3:  semi = x * spread + ((k % 2) ? 7.0f : 0.0f); break;
                case 4:  semi = x * spread + (k % 3 == 1 ? 7.0f : (k % 3 == 2 ? 12.0f : 0.0f)); break;
                case 5:  semi = x * spread + (k % 3 == 1 ? 4.0f : (k % 3 == 2 ? 7.0f : 0.0f)); break;
                case 6:  semi = x * spread + (k % 3 == 1 ? 3.0f : (k % 3 == 2 ? 7.0f : 0.0f)); break;
                case 7:  semi = x * spread + (k % 3 == 1 ? 5.0f : (k % 3 == 2 ? 7.0f : 0.0f)); break;
                case 8:  semi = st.randDetune[k] * spread; break;
                default: semi = x * spread; break;
            }
            if (U == 1) semi = 0.0f;
            semi += st.drift[k] * p.driftCents * 0.01f;

            const float hz = noteToHz (p.pitch + semi);
            u.hz[k] = std::min (hz, sr * 0.48f);

            if (p.uniMode == 9 && U > 1)
            {
                // Wide: neighbours sit on opposite sides, an odd centre voice stays in the middle
                static constexpr float side[5] = { 0.083f, 0.34f, 0.598f, 1.0f, 1.106f }, mid[5] = { 1.478f, 1.371f, 1.264f, 1.0f, 0.645f };
                const bool odd = (U & 1) != 0, middle = odd && k == U / 2;
                const float bl = clamp01 (p.blend) * 4.0f;
                const int bi = std::min (3, (int) bl);
                const float bf = bl - (float) bi;
                const float outer = odd ? 0.587f * std::pow ((float) U / 3.0f, -0.14f) : 0.798f * std::pow ((float) U * 0.5f, -0.29f);
                const int j = odd && k > U / 2 ? k - 1 : k;
                const float w = middle ? 0.5f * outer * lerpf (mid[bi], mid[bi + 1], bf) : 0.70711f * outer * lerpf (side[bi], side[bi + 1], bf);
                float l, r;
                panGains (clampf ((middle ? 0.0f : (j % 2 == 0 ? p.width : -p.width)) + p.pan, -1.0f, 1.0f), l, r);
                u.gl[k] = l * w * p.level;
                u.gr[k] = r * w * p.level;
                u.w[k] = 1.0f / std::sqrt ((float) U);
                continue;
            }
            if (p.uniMode == 10 && U > 1)
            {
                // Stack: the lowest voice stays at full level, the others follow the blend
                const float w = (k == 0 ? 1.0f : p.blend) / (1.0f + (float) (U - 1) * p.blend);
                float l, r;
                panGains (clampf (x * p.width + p.pan, -1.0f, 1.0f), l, r);
                u.gl[k] = l * w * p.level;
                u.gr[k] = r * w * p.level;
                u.w[k] = w;
                continue;
            }

            bool centre = (U % 2 == 1) ? (k == U / 2) : (k == U / 2 || k == U / 2 - 1);
            if (U == 1) centre = true;
            const float w = centre ? 1.0f : p.blend;
            u.w[k] = w;
            sumW2 += w * w;

            float l, r;
            panGains (clampf (x * p.width + p.pan, -1.0f, 1.0f), l, r);
            u.gl[k] = l;
            u.gr[k] = r;
        }

        if ((p.uniMode == 9 || p.uniMode == 10) && U > 1) return;   // these set their own levels

        const float norm = sumW2 > 1.0e-6f ? 1.0f / std::sqrt (sumW2) : 1.0f;
        for (int k = 0; k < U; ++k)
        {
            u.w[k] *= norm;
            u.gl[k] *= u.w[k] * p.level;
            u.gr[k] *= u.w[k] * p.level;
        }
    }

    struct WarpConst
    {
        int mode = 0;
        float a = 0.0f;
        float syncMul = 1.0f, quant = 1.0f, driveNorm = 1.0f, bendK = 1.0f, pwmW = 1.0f, asymC = 0.5f, sqK = 1.0f, fmDepth = 0.0f, foldG = 1.0f;

        float rate = 0.0f, pm = 0.0f, lpA = 0.0f, foldAt = 0.5f, stepN = 1.0f;   // appended warps
        bool shaped = false, second = false;
        Shaper shaper;

        void setup (int m, float amt, float sr) noexcept
        {
            mode = m; a = clamp01 (amt);
            if (m > wRm)
            {
                const float b = 2.0f * a - 1.0f;
                auto squeeze = [] (float v) { return (1.0f + 0.8f * v) / (1.0f - 0.8f * v); };
                switch (m)
                {
                    case wLowPass:
                    case wHighPass:  lpA = 1.0f - std::exp (-kTwoPi * std::min (45.5f * std::exp2 (10.0f * a), sr * 0.49f) / sr); break;
                    case wBend:      sqK = squeeze (-b); break;
                    case wBendOut:   sqK = squeeze (a); break;
                    case wBendIn:    sqK = squeeze (-a); break;
                    case wSkew:      asymC = 0.5f + 0.4f * b; break;
                    case wSkewPlus:  asymC = 0.5f + 0.4f * a; break;
                    case wSkewMinus: asymC = 0.5f - 0.4f * a; break;
                    case wPulseWidth: pwmW = std::max (0.002f, 1.0f - a); break;
                    case wHardSync:  syncMul = 1.0f + 15.0f * a * a * a; break;
                    case wFlipPoint: foldAt = a <= 0.5f ? 2.0f * a : 2.0f * a - 1.0f; break;
                    case wOddEven:   second = true; break;
                    case wSteps:     stepN = 1.0f + 256.0f * std::pow (1.0f - a, 3.5f); break;
                    case wFreqMod:   rate = 680.0f * a * a * a * a; break;
                    case wPhaseMod:  pm = 8.2f * a * a * a * a; break;
                    case wSelfMod:   pm = 0.58f * a * a; break;
                    default: break;
                }
                if (m >= wShaper && m < wFreqMod) { shaped = true; shaper.setup (m - wShaper, a); }
                return;
            }
            syncMul = 1.0f + a * 15.0f;
            quant = std::exp2 (1.0f + (1.0f - a) * 15.0f);
            driveNorm = 1.0f / fastTanh (1.0f + a * 9.0f);
            bendK = m == wBendPlus ? 1.0f / (1.0f + 8.0f * a) : 1.0f + 8.0f * a;
            pwmW = 1.0f - a * 0.98f;
            asymC = m == wAsym ? 0.5f + 0.49f * a : 0.5f - 0.49f * a;
            sqK = 1.0f + 6.0f * a;
            fmDepth = a * a * 3.0f;
            foldG = (1.0f + a * 7.0f) * 0.25f;
        }

        bool bends() const noexcept { return mode >= wBend && mode <= wSkewMinus; }

        float freqMul() const noexcept
        {
            if (mode == wSync || mode == wSyncWin) return syncMul;
            if (mode == wFm) return 1.0f + fmDepth * 0.7f;
            if (mode == wHardSync) return syncMul;
            if (mode == wFreqMod) return 1.0f + 0.5f * std::min (rate, 8.0f);
            if (mode == wPhaseMod || mode == wSelfMod) return 1.0f + 2.0f * std::min (pm, 2.0f);
            if (mode >= wBend && mode <= wSkewMinus) return 1.5f;
            if (mode == wPulseWidth) return std::min (4.0f, 1.0f / pwmW);
            if (mode == wBendPlus || mode == wBendMinus || mode == wAsym || mode == wPd || mode == wSqueeze) return 1.0f + a * 1.5f;
            return 1.0f;
        }

        inline float phase (float ph, float p, float mod, float& win, bool& zero) const noexcept
        {
            switch (mode)
            {
                case wSync:     return wrap01 (p * syncMul);
                case wSyncWin:  win *= lutSin (ph * 0.5f); return wrap01 (p * syncMul);
                case wBendPlus:
                case wBendMinus: return tension (p, bendK);
                case wPwm:      if (p < pwmW) return p / pwmW; zero = true; return 0.0f;
                case wAsym:
                case wPd:       return p < asymC ? 0.5f * p / asymC : 0.5f + 0.5f * (p - asymC) / (1.0f - asymC);
                case wMirror:   { const float m = p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p; return lerpf (p, m, a); }
                case wSqueeze:  { const float c = p - 0.5f; const float q = tension (std::abs (2.0f * c), sqK); return 0.5f + (c < 0.0f ? -0.5f : 0.5f) * q; }
                case wFm:       return wrap01 (p + fmDepth * mod);
                case wBend:
                case wBendOut:
                case wBendIn:   { const float c = p - 0.5f; const float q = tension (std::abs (2.0f * c), sqK); return 0.5f + (c < 0.0f ? -0.5f : 0.5f) * q; }
                case wSkew:
                case wSkewPlus:
                case wSkewMinus: return p < asymC ? 0.5f * p / asymC : 0.5f + 0.5f * (p - asymC) / (1.0f - asymC);
                case wPulseWidth: if (p < pwmW) return p / pwmW; zero = true; return 0.0f;
                case wHardSync: return wrap01 (p * syncMul);
                case wSteps:    return std::floor (p * stepN) / stepN;
                case wPhaseMod: return wrap01 (p + pm * mod);
                case wMirrorSweep: { const float m = p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p; return lerpf (p, m, 1.0f - std::abs (2.0f * a - 1.0f)); }
                default:        return p;
            }
        }

        inline float output (float s, float ph, float mod, float win) const noexcept
        {
            switch (mode)
            {
                case wSyncWin:  return s * win;
                case wFlip:     return ph > 1.0f - a ? -s : s;
                case wQuantize: return std::round (s * quant) / quant;
                case wFold:     return lutSin (s * foldG);
                case wDrive:    return fastTanh (s * (1.0f + a * 9.0f)) * driveNorm;
                case wRectify:  return lerpf (s, 2.0f * std::abs (s) - 0.6366f, a);
                case wAm:       return s * (1.0f - a + a * (0.5f + 0.5f * mod));
                case wRm:       return s * (1.0f - a + a * mod);
                case wFlipPoint: return (a <= 0.5f ? ph < foldAt : ph >= foldAt) ? -s : s;
                case wAmpMod:   return s * (1.0f + a * mod);
                default:        return shaped ? shaper.tick (s) : s;
            }
        }
    };

    template <bool Fine>
    inline float readWave (const float* f, int size, float p) noexcept { return Fine ? Wavetable::readFine (f, size, p) : Wavetable::read (f, size, p); }

    template <bool Fine>
    inline float readFrames (const float* A, const float* B, int size, float p, float t) noexcept
    {
        const float a = readWave<Fine> (A, size, p);
        if (t <= 0.0f) return a;
        return a + t * (readWave<Fine> (B, size, p) - a);
    }

    template <bool Analog, bool Fm, bool Warps, bool Fine>
    void renderTable (OscState& st, const OscBlock& p, const UniLayout& u, float sr, int n, const float* mod,
                      float* L, float* R, float* mono) noexcept
    {
        const Wavetable* wt = Analog ? p.basic : p.wt;
        if (wt == nullptr) return;

        WarpConst w1, w2;
        w1.setup (p.warp1, p.warp1Amt, sr);
        w2.setup (p.warp2, p.warp2Amt, sr);
        const float* mod2 = p.mod2Own ? p.mod2 : mod;
        const bool trueFm = Warps && (w1.rate > 0.0f || w2.rate > 0.0f);
        const bool selfPm = Warps && (w1.mode == wSelfMod || w2.mode == wSelfMod);
        const bool filters = Warps && (w1.lpA > 0.0f || w2.lpA > 0.0f);
        const bool oddEven = Warps && (w1.second || w2.second);
        const float evenAmt = w1.second ? 2.0f * w1.a - 1.0f : 2.0f * w2.a - 1.0f;
        // a bent wave is read at a changing speed: the full-range table then follows the speed from sample to sample
        const bool follow = Fine && Warps && (w1.bends() || w2.bends());
        const float freqMul = std::max (follow && w1.bends() ? 1.0f : w1.freqMul(), follow && w2.bends() ? 1.0f : w2.freqMul());

        // frame selection
        int f0 = 0, f1 = 0;
        float ft = 0.0f;
        int analogSeg = 0;
        float pulseW = 0.5f;
        if (Analog)
        {
            const float s = clamp01 (p.anShape) * 3.0f;
            analogSeg = std::min (2, (int) s);
            ft = s - (float) analogSeg;
            f0 = analogSeg; f1 = analogSeg + 1;
            pulseW = 0.5f + 0.46f * clamp01 (p.anPw);
        }
        else
        {
            const float last = (float) (wt->numFrames - 1);
            float fpos = clamp01 (p.pos) * last;
            if (wt->stepping != 0)
            {
                fpos = std::min (last, clamp01 (p.pos) * (float) wt->numFrames);
                if (wt->stepping == 1) fpos = std::max (0.0f, std::ceil (fpos - 1.0e-4f) - 1.0f);
                if (wt->stepping == 1 && clamp01 (p.pos) * (float) wt->numFrames > last + 1.0e-4f) fpos = last;
            }
            f0 = (int) fpos;
            f1 = std::min (f0 + 1, wt->numFrames - 1);
            ft = fpos - (float) f0;
        }

        const float fmI = Fm ? p.fmIndex * p.fmIndex * 1.5f : 0.0f;
        const float fmFb = Fm ? p.fmFb * 0.3f : 0.0f;

        for (int k = 0; k < u.n; ++k)
        {
            const float hz = u.hz[k];
            const float inc = hz / sr;
            float fmEff = 1.0f;
            if (Fm) fmEff = 1.0f + fmI * p.fmRatio * 1.2f;
            const int level = Fine ? Wavetable::fineLevelFor (hz * freqMul * fmEff, sr) : Wavetable::levelForFrequency (hz * freqMul * fmEff, sr);
            const int size = Fine ? Wavetable::fineSize (level) : Wavetable::sizeForLevel (level);
            auto wave = [&] (int f) { return Fine ? wt->fineFrame (level, f) : wt->frame (level, f); };
            const float* A = wave (f0);
            const float* B = wave (f1);
            const float* sawF = Analog ? wave (2) : nullptr;

            // FM modulator wave
            const float* modWave = nullptr;
            int modSize = 64;
            int modLevel = 0;
            if (Fm && p.fmWave > 0)
            {
                modLevel = Wavetable::levelForFrequency (hz * p.fmRatio, sr);
                modSize = Wavetable::sizeForLevel (modLevel);
                if (p.fmWave == 4) modWave = wt->frame (modLevel, f0);
                else if (p.basic != nullptr) modWave = p.basic->frame (modLevel, juce::jlimit (1, 3, p.fmWave));
            }
            const float modInc = inc * p.fmRatio;

            float ph = st.phase[k];
            float fmPh = st.fmPhase[k];
            float fmPrev = st.fmPrev[k];
            float selfPrev = st.selfPrev[k];
            float qPrev = -1.0f;
            const float gl = u.gl[k], gr = u.gr[k], wm = u.w[k];

            for (int i = 0; i < n; ++i)
            {
                float pp = ph;
                if (Warps && trueFm)
                {
                    // the modulator changes the oscillator's speed, not its position
                    const float m1 = mod != nullptr ? mod[i] : selfPrev, m2 = mod2 != nullptr ? mod2[i] : selfPrev;
                    ph = wrap01 (ph + inc * clampf (1.0f + w1.rate * m1 + w2.rate * m2, -200.0f, 200.0f));
                }
                else
                {
                    ph += inc;
                    if (ph >= 1.0f) ph -= 1.0f;
                }

                if (Fm)
                {
                    float m;
                    const float mp = wrap01 (fmPh + fmFb * fmPrev);
                    if (modWave != nullptr) m = Wavetable::read (modWave, modSize, mp);
                    else m = lutSin (mp);
                    fmPrev = m;
                    fmPh += modInc;
                    if (fmPh >= 1.0f) fmPh -= 1.0f;
                    pp = wrap01 (pp + fmI * m);
                }

                float s;
                if (Warps)
                {
                    const float mv = mod != nullptr ? mod[i] : selfPrev;
                    const float mv2 = mod2 != nullptr ? mod2[i] : selfPrev;
                    float win = 1.0f;
                    bool zero = false;
                    float q = w1.phase (pp, pp, mv, win, zero);
                    q = w2.phase (pp, q, mv2, win, zero);
                    if (selfPm) q += ((w1.mode == wSelfMod ? w1.pm : 0.0f) + (w2.mode == wSelfMod ? w2.pm : 0.0f)) * selfPrev;
                    q = wrap01 (q);
                    if (Analog)
                    {
                        if (analogSeg == 2)
                        {
                            const float sawV = readWave<Fine> (sawF, size, q);
                            const float pulse = sawV - readWave<Fine> (sawF, size, wrap01 (q + pulseW));  // difference of two zero-mean saws: already DC-free
                            s = sawV + ft * (pulse - sawV);
                        }
                        else s = readFrames<Fine> (A, B, size, q, ft);
                    }
                    else if (follow)
                    {
                        const float step = std::abs (q - qPrev);
                        const float speed = qPrev < 0.0f ? inc : std::min (step, 1.0f - step);
                        qPrev = q;
                        const int lv = Wavetable::fineLevelForStep (speed * freqMul);
                        s = readFrames<Fine> (wt->fineFrame (lv, f0), wt->fineFrame (lv, f1), Wavetable::fineSize (lv), q, ft);
                    }
                    else s = readFrames<Fine> (A, B, size, q, ft);
                    if (oddEven)
                    {
                        const float q2 = q < 0.5f ? q + 0.5f : q - 0.5f;
                        float other;
                        if (Analog && analogSeg == 2)
                        {
                            const float sawV = readWave<Fine> (sawF, size, q2);
                            other = sawV + ft * (-readWave<Fine> (sawF, size, wrap01 (q2 + pulseW)));
                        }
                        else other = readFrames<Fine> (A, B, size, q2, ft);
                        s += evenAmt * other;
                    }
                    if (zero) s = 0.0f;
                    s = w1.output (s, pp, mv, win);
                    if (filters && w1.lpA > 0.0f)
                    {
                        float& z = st.warpLp[0][k];
                        z += w1.lpA * (s - z);
                        s = w1.mode == wLowPass ? z : s - z;
                    }
                    s = w2.output (s, pp, mv2, win);
                    if (filters && w2.lpA > 0.0f)
                    {
                        float& z = st.warpLp[1][k];
                        z += w2.lpA * (s - z);
                        s = w2.mode == wLowPass ? z : s - z;
                    }
                }
                else
                {
                    if (Analog && analogSeg == 2)
                    {
                        const float sawV = readWave<Fine> (sawF, size, pp);
                        const float pulse = sawV - readWave<Fine> (sawF, size, wrap01 (pp + pulseW));  // difference of two zero-mean saws: already DC-free
                        s = sawV + ft * (pulse - sawV);
                    }
                    else s = readFrames<Fine> (A, B, size, pp, ft);
                }

                selfPrev = s;
                L[i] += s * gl;
                R[i] += s * gr;
                mono[i] += s * wm;
            }

            st.phase[k] = ph;
            st.fmPhase[k] = fmPh;
            st.fmPrev[k] = fmPrev;
            st.selfPrev[k] = selfPrev;
        }
    }

    void renderAdditive (OscState& st, const OscBlock& p, const UniLayout& u, float sr, int n, float* L, float* R, float* mono) noexcept
    {
        const int U = std::min (u.n, kMaxAddUnison);
        const int np = juce::jlimit (1, kMaxPartials, p.addPartials);
        const int npPad = (np + 3) & ~3;
        const float invN = 1.0f / (float) n;
        const float stretchExp = 1.0f + 0.25f * p.addStretch;
        const bool stretched = std::abs (p.addStretch) > 1.0e-3f;
        const float kTilt = 1.0f - 1.2f * p.addTilt;
        const float fCentre = 100.0f * std::exp2 (p.addFormant * 6.0f);
        const float fWidth = 0.3f + p.addFWidth * 2.2f;
        const float combPeriod = 2.0f + p.addCombF * 14.0f;
        const float dt = (float) n / sr;

        if (! st.addInit)
        {
            for (int h = 0; h < kMaxPartials; ++h)
            {
                st.shimmerPh[h] = st.rng.next01();
                st.shimmerRate[h] = 0.1f + 1.9f * st.rng.next01();
            }
            st.addInit = true;
        }
        if (p.addShimmer > 0.0f)
            for (int h = 0; h < np; ++h) st.shimmerPh[h] = wrap01 (st.shimmerPh[h] + st.shimmerRate[h] * dt);

        float target[kMaxPartials];
        float wc[kMaxPartials], ws[kMaxPartials];
        float da[kMaxPartials];

        for (int k = 0; k < U; ++k)
        {
            const float f0 = u.hz[k];
            float sum2 = 0.0f;
            for (int h = 0; h < npPad; ++h)
            {
                const int hn = h + 1;
                if (h >= np) { target[h] = 0.0f; wc[h] = 1.0f; ws[h] = 0.0f; continue; }
                const float fh = stretched ? f0 * std::pow ((float) hn, stretchExp) : f0 * (float) hn;
                if (fh >= sr * 0.47f) { target[h] = 0.0f; wc[h] = 1.0f; ws[h] = 0.0f; continue; }

                float a = std::pow ((float) hn, -kTilt);
                if (hn > 1)
                {
                    if (hn % 2 == 0) a *= clamp01 (1.0f + p.addOddEven);
                    else a *= clamp01 (1.0f - p.addOddEven);
                }
                if (p.addFAmt > 0.0f)
                {
                    const float d = std::log2 (fh / fCentre) / fWidth;
                    a *= (1.0f - p.addFAmt) + p.addFAmt * 4.0f * std::exp (-0.5f * d * d);
                }
                if (p.addComb > 0.0f)
                    a *= 1.0f - p.addComb * (0.5f - 0.5f * std::cos (kTwoPi * (float) hn / combPeriod));
                if (p.addShimmer > 0.0f)
                    a *= 1.0f - p.addShimmer * (0.5f + 0.5f * lutSin (st.shimmerPh[h]));

                target[h] = a;
                sum2 += a * a;
                const float w = fh / sr;
                wc[h] = lutSin (w + 0.25f);
                ws[h] = lutSin (w);
            }
            const float g = sum2 > 1.0e-9f ? 0.8f / std::sqrt (sum2) : 0.0f;
            for (int h = 0; h < npPad; ++h)
                da[h] = (target[h] * g - st.addA[k][h]) * invN;

            float* C = st.addC[k];
            float* S = st.addS[k];
            float* A = st.addA[k];
            if (C[0] == 0.0f && S[0] == 0.0f)
            {
                // rotators not initialised yet (engine switched while the note was held)
                for (int h = 0; h < kMaxPartials; ++h)
                {
                    const float ph = st.rng.next01();
                    C[h] = lutSin (ph + 0.25f);
                    S[h] = lutSin (ph);
                }
            }
            const float gl = u.gl[k], gr = u.gr[k], wm = u.w[k];

            for (int i = 0; i < n; ++i)
            {
                float acc0 = 0, acc1 = 0, acc2 = 0, acc3 = 0;
                for (int h = 0; h < npPad; h += 4)
                {
                    #define PLANETS_ROT(j, acc) { const float c = C[h + j], s = S[h + j]; \
                        const float nc = c * wc[h + j] - s * ws[h + j]; const float ns = c * ws[h + j] + s * wc[h + j]; \
                        C[h + j] = nc; S[h + j] = ns; acc += A[h + j] * ns; A[h + j] += da[h + j]; }
                    PLANETS_ROT (0, acc0) PLANETS_ROT (1, acc1) PLANETS_ROT (2, acc2) PLANETS_ROT (3, acc3)
                    #undef PLANETS_ROT
                }
                const float s = acc0 + acc1 + acc2 + acc3;
                L[i] += s * gl;
                R[i] += s * gr;
                mono[i] += s * wm;
            }

            // keep rotators on the unit circle
            for (int h = 0; h < npPad; ++h)
            {
                const float m = C[h] * C[h] + S[h] * S[h];
                const float corr = 1.5f - 0.5f * m;
                C[h] *= corr; S[h] *= corr;
            }
        }
    }

    /** Moves a playhead through the played part of a sample; false once it has passed the end. */
    bool movePlayhead (double& pos, int& dir, double step, const OscBlock& p, int len) noexcept
    {
        const double a = (double) clamp01 (std::min (p.smpStart, p.smpEnd)) * (len - 1), b = std::max (a + 8.0, (double) clamp01 (std::max (p.smpStart, p.smpEnd)) * (len - 1));
        const double la = (double) clamp01 (std::min (p.smpLoopStart, p.smpLoopEnd)) * (len - 1);
        const double lb = std::max (la + 8.0, (double) clamp01 (std::max (p.smpLoopStart, p.smpLoopEnd)) * (len - 1));
        if (dir == 0) return false;
        pos += step * (double) dir;
        if (p.smpLoop == 0)
        {
            if (pos >= b || pos < a) { pos = std::min (b, std::max (a, pos)); dir = 0; return false; }
        }
        else if (p.smpLoop == 1)
        {
            const double size = lb - la;
            if (dir > 0 && pos >= lb) pos -= size * std::floor ((pos - la) / size);
            else if (dir < 0 && pos < la) pos += size * std::ceil ((la - pos) / size);
        }
        else
        {
            if (dir > 0 && pos >= lb) { pos = std::max (la, 2.0 * lb - pos); dir = -1; }
            else if (dir < 0 && pos < la) { pos = std::min (lb, 2.0 * la - pos); dir = 1; }
        }
        return true;
    }

    /** Plays a sample at its own speed whatever the pitch: two overlapping windows per voice, each one
        starting where the waveform best continues the one before it. */
    void renderStretch (OscState& st, const OscBlock& p, const UniLayout& u, float sr, int n, float* L, float* R, float* mono) noexcept
    {
        const GrainSource* src = p.grain;
        if (src == nullptr || src->length() < 64) return;
        const auto& lut = luts();
        const int len = src->length();
        const float* data = src->data.data();
        const float* side = src->side.empty() ? nullptr : src->side.data();
        const double base = (double) (src->sampleRate / sr), step = base * (double) std::abs (p.grScan);
        const float inc = 1.0f / std::max (64.0f, 2.0f * p.grSize * sr);
        const float refHz = noteToHz (p.smpTrack ? p.smpRoot : (float) p.note);
        auto read = [len] (const float* d, double pos) noexcept
        {
            const int i = (int) std::floor (pos);
            if (i < 0 || i >= len - 1) return 0.0f;
            return d[i] + (float) (pos - (double) i) * (d[i + 1] - d[i]);
        };

        for (int i = 0; i < n; ++i)
        {
            st.stretchWin += inc;
            if (st.stretchWin >= 0.5f)
            {
                // the older window has faded out: start the next one
                const int next = 1 - st.stretchNew;
                const bool first = ! st.stretchOn[st.stretchNew];
                st.stretchWin = first ? 0.25f : 0.0f;
                const double head = st.smpPos[0] + (double) p.grPos * (double) (len - 1);
                const bool alive = st.smpDir[0] != 0;
                const int range = std::min (len / 4, (int) (src->sampleRate * 0.009f));
                for (int k = 0; k < u.n && alive; ++k)
                {
                    const int from = (int) head, to = (int) st.stretchPos[k][st.stretchNew];
                    int best = 0;
                    if (! first && std::abs (from - to) > 1)
                    {
                        float top = -1.0e30f;
                        auto match = [&] (int shift) noexcept
                        {
                            float xy = 0.0f, yy = 1.0e-9f;
                            for (int j = 0; j < 96; ++j)
                            {
                                const int a = to + j * 7, b = from + shift + j * 7;
                                if (a < 0 || a >= len || b < 0 || b >= len) continue;
                                xy += data[a] * data[b];
                                yy += data[b] * data[b];
                            }
                            const float v = xy / std::sqrt (yy);
                            if (v > top) { top = v; best = shift; }
                        };
                        for (int d = -range; d <= range; d += 6) match (d);
                        const int around = best;
                        for (int d = around - 5; d <= around + 5; ++d) if (d != around) match (d);
                    }
                    st.stretchPos[k][next] = head + (double) best;
                }
                st.stretchOn[next] = alive;
                st.stretchNew = next;
            }
            const float in = lutWin (lut.hann, st.stretchWin), out = lutWin (lut.hann, st.stretchWin + 0.5f);
            for (int k = 0; k < u.n; ++k)
            {
                const double rate = base * (double) (u.hz[k] / refHz);
                float m = 0.0f, d = 0.0f;
                for (int w = 0; w < 2; ++w)
                {
                    if (! st.stretchOn[w]) continue;
                    const float g = w == st.stretchNew ? in : out;
                    double& pos = st.stretchPos[k][w];
                    m += g * read (data, pos);
                    if (side != nullptr) d += g * read (side, pos);
                    pos += rate;
                }
                L[i] += (m + d) * u.gl[k] * src->gain;
                R[i] += (m - d) * u.gr[k] * src->gain;
                mono[i] += m * u.w[k] * src->gain;
            }
            movePlayhead (st.smpPos[0], st.smpDir[0], step, p, len);
        }
    }

    void renderGranular (OscState& st, const OscBlock& p, float sr, int n, float* L, float* R, float* mono) noexcept
    {
        const GrainSource* src = p.grain;
        if (src == nullptr || src->length() < 16) return;

        const auto& lut = luts();
        const int len = src->length();
        const float* data = src->data.data();
        const bool follow = p.grPlay == 1;
        const float baseRate = std::exp2 ((p.pitch - (! follow ? src->rootNote : p.smpTrack ? p.smpRoot : (float) p.note)) / 12.0f) * (src->sampleRate / sr);
        const float shape = clamp01 (p.grShape);
        const float* winA = shape < 0.5f ? lut.hann : lut.tukey;
        const float* winB = shape < 0.5f ? lut.tukey : lut.perc;
        const float winT = shape < 0.5f ? shape * 2.0f : (shape - 0.5f) * 2.0f;
        const float grainLen = std::max (16.0f, p.grSize * sr);
        const float density = std::max (0.5f, p.grDensity);
        const float overlap = std::max (1.0f, density * p.grSize);
        const float gain = p.level * 1.6f / std::sqrt (overlap) * (follow ? src->gain : 1.0f);
        const float* side = follow && ! src->side.empty() ? src->side.data() : nullptr;
        if (follow && st.smpDir[0] != 0)
            movePlayhead (st.smpPos[0], st.smpDir[0], (double) std::abs (p.grScan) * (double) n * (double) (src->sampleRate / sr), p, len);
        const float monoGain = 1.6f / std::sqrt (overlap);

        // scan moves the read position through the source in real time (1 = original speed)
        st.scan += (double) p.grScan * (double) n * (double) (src->sampleRate / sr) / (double) len;
        st.scan -= std::floor (st.scan);

        float panL, panR;
        panGains (p.pan, panL, panR);

        for (int i = 0; i < n; ++i)
        {
            st.spawnCountdown -= 1.0f;
            if (st.spawnCountdown <= 0.0f && ! (follow && st.smpDir[0] == 0))
            {
                st.spawnCountdown += sr / density * (0.75f + 0.5f * st.rng.next01());
                for (auto& g : st.grains)
                {
                    if (g.active) continue;
                    g.active = true;
                    const double centre = (double) clamp01 (p.grPos) + (follow ? st.smpPos[0] / (double) len : st.scan);
                    const double spray = (double) (p.grSpray * st.rng.nextBi()) * (double) src->sampleRate / (double) len;
                    double pos = centre + spray;
                    pos -= std::floor (pos);
                    g.pos = pos * (double) len;
                    g.rateMul = std::exp2 (p.grPitchRand * st.rng.nextBi() / 12.0f);
                    if (st.rng.next01() < p.grReverse) g.rateMul = -g.rateMul;
                    g.winPos = 0.0f;
                    g.winInc = 1.0f / grainLen;
                    float l, r;
                    panGains (clampf (p.pan + p.grStereo * st.rng.nextBi(), -1.0f, 1.0f), l, r);
                    g.gL = l; g.gR = r;
                    break;
                }
            }

            float outL = 0.0f, outR = 0.0f, outM = 0.0f;
            for (auto& g : st.grains)
            {
                if (! g.active) continue;
                const int idx = (int) g.pos;
                const float fr = (float) (g.pos - (double) idx);
                const float s = data[idx] + fr * (data[idx + 1] - data[idx]);
                const float w = lutWin (winA, g.winPos) * (1.0f - winT) + lutWin (winB, g.winPos) * winT;
                const float v = s * w;
                const float d = side != nullptr ? w * (side[idx] + fr * (side[idx + 1] - side[idx])) : 0.0f;
                outL += (v + d) * g.gL;
                outR += (v - d) * g.gR;
                outM += v;
                g.pos += (double) (baseRate * g.rateMul);
                if (g.pos >= (double) len) g.pos -= (double) len;
                if (g.pos < 0.0) g.pos += (double) len;
                g.winPos += g.winInc;
                if (g.winPos >= 1.0f) g.active = false;
            }
            L[i] += outL * gain;
            R[i] += outR * gain;
            mono[i] += outM * monoGain;
        }
        juce::ignoreUnused (panL, panR);
    }
}

namespace
{
    /** Plays a sample from start to end, optionally looped, at the pitch of the note. */
    void renderSample (OscState& st, const OscBlock& p, const UniLayout& u, float sr, int n, float* L, float* R, float* mono) noexcept
    {
        const GrainSource* src = p.grain;
        if (src == nullptr || src->length() < 16) return;
        const int len = src->length();
        const float* data = src->data.data();
        const float* side = src->side.empty() ? nullptr : src->side.data();
        const double a = (double) clamp01 (std::min (p.smpStart, p.smpEnd)) * (len - 1), b = std::max (a + 8.0, (double) clamp01 (std::max (p.smpStart, p.smpEnd)) * (len - 1));
        double la = (double) clamp01 (std::min (p.smpLoopStart, p.smpLoopEnd)) * (len - 1), lb = (double) clamp01 (std::max (p.smpLoopStart, p.smpLoopEnd)) * (len - 1);
        lb = std::max (la + 8.0, lb);
        const double loopLen = lb - la;
        const double fade = std::min (loopLen, std::max (0.0, (double) p.smpFade * loopLen));
        const float refHz = noteToHz (p.smpTrack ? p.smpRoot : (float) p.note);
        const double base = (double) (src->sampleRate / sr);

        auto read = [len] (const float* d, double pos) noexcept
        {
            const int i = juce::jlimit (0, len - 1, (int) pos);
            const float t = (float) (pos - (double) i);
            const float x0 = d[i > 0 ? i - 1 : 0], x1 = d[i], x2 = d[std::min (i + 1, len - 1)], x3 = d[std::min (i + 2, len - 1)];
            const float c1 = 0.5f * (x2 - x0), c2 = x0 - 2.5f * x1 + 2.0f * x2 - 0.5f * x3, c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
            return ((c3 * t + c2) * t + c1) * t + x1;
        };

        for (int k = 0; k < u.n; ++k)
        {
            double pos = st.smpPos[k];
            int dir = st.smpDir[k];
            if (dir == 0) continue;
            const double step = base * (double) (u.hz[k] / refHz);
            const float gl = u.gl[k] * src->gain, gr = u.gr[k] * src->gain, wm = u.w[k] * src->gain;
            for (int i = 0; i < n; ++i)
            {
                float m = read (data, pos), d = side != nullptr ? read (side, pos) : 0.0f;
                if (p.smpLoop == 1 && fade > 1.0 && pos > lb - fade && pos <= lb && la - (lb - pos) > 0.0)
                {
                    const float t = (float) ((pos - (lb - fade)) / fade);
                    m += t * (read (data, pos - loopLen) - m);
                    if (side != nullptr) d += t * (read (side, pos - loopLen) - d);
                }
                L[i] += (m + d) * gl;
                R[i] += (m - d) * gr;
                mono[i] += m * wm;
                pos += step * (double) dir;
                if (p.smpLoop == 0)
                {
                    if (pos >= b || pos < a) { dir = 0; break; }
                }
                else if (p.smpLoop == 1)
                {
                    if (dir > 0 && pos >= lb) pos -= loopLen * std::floor ((pos - la) / loopLen);
                    else if (dir < 0 && pos < la) pos += loopLen * std::ceil ((la - pos) / loopLen);
                }
                else
                {
                    if (dir > 0 && pos >= lb) { pos = std::max (la, 2.0 * lb - pos); dir = -1; }
                    else if (dir < 0 && pos < la) { pos = std::min (lb, 2.0 * la - pos); dir = 1; }
                }
            }
            st.smpPos[k] = pos;
            st.smpDir[k] = dir;
        }
    }
}

float Osc::fastSin01 (float phase) noexcept { return lutSin (phase); }

void Osc::noteOn (OscState& st, const OscBlock& p, float phaseParam, float phaseRand, bool retrig) noexcept
{
    for (int k = 0; k < kMaxUnison; ++k)
    {
        st.randDetune[k] = st.rng.nextBi();
        if (retrig)
        {
            st.phase[k] = wrap01 (phaseParam + phaseRand * st.rng.next01());
            st.fmPhase[k] = 0.0f;
            st.fmPrev[k] = 0.0f;
            st.selfPrev[k] = 0.0f;
            st.warpLp[0][k] = st.warpLp[1][k] = 0.0f;
        }
        st.drift[k] = st.rng.nextBi() * 0.5f;
        st.driftTarget[k] = st.rng.nextBi();
    }

    if (p.engine == engAdditive)
    {
        for (int k = 0; k < kMaxAddUnison; ++k)
            for (int h = 0; h < kMaxPartials; ++h)
            {
                const float ph = wrap01 (phaseParam + phaseRand * st.rng.next01());
                st.addC[k][h] = lutSin (ph + 0.25f);
                st.addS[k][h] = lutSin (ph);
                st.addA[k][h] = 0.0f;
            }
    }

    if (p.engine == engGranular)
    {
        for (auto& g : st.grains) g.active = false;
        st.scan = 0.0;
        st.spawnCountdown = 0.0f;
        st.stretchOn[0] = st.stretchOn[1] = false;
        st.stretchWin = 1.0f;
        st.stretchNew = 0;
    }

    if ((p.engine == engSample || (p.engine == engGranular && p.grPlay > 0)) && p.grain != nullptr)
    {
        const double len = (double) (p.grain->length() - 1);
        for (int k = 0; k < kMaxUnison; ++k)
        {
            const float from = p.smpReverse ? std::max (p.smpStart, p.smpEnd) : std::min (p.smpStart, p.smpEnd);
            st.smpPos[k] = (double) clamp01 (from) * len;
            st.smpDir[k] = p.smpReverse ? -1 : 1;
        }
    }

    if (p.engine == engModal)
        Physical::noteOn (st.phys, p);

    if (p.engine == engChaos || p.engine == engSpectral)
        Spectral::noteOn (st.spec, p);
}

void Osc::render (OscState& st, const OscBlock& p, float sr, int n, const float* modSrc, float* outL, float* outR, float* mono) noexcept
{
    std::fill (mono, mono + n, 0.0f);

    if (p.engine == engGranular && p.grPlay != 2)
    {
        renderGranular (st, p, sr, n, outL, outR, mono);
        return;
    }

    if (p.engine == engModal)
    {
        Physical::render (st.phys, p, sr, n, modSrc, outL, outR, mono);
        return;
    }

    if (p.engine == engChaos || p.engine == engSpectral)
    {
        Spectral::render (st.spec, p, sr, n, modSrc, outL, outR, mono);
        return;
    }

    UniLayout u;
    layoutUnison (st, p, sr, u);

    if (p.engine == engAdditive)
    {
        renderAdditive (st, p, u, sr, n, outL, outR, mono);
        return;
    }
    if (p.engine == engSample)
    {
        renderSample (st, p, u, sr, n, outL, outR, mono);
        return;
    }
    if (p.engine == engGranular)
    {
        renderStretch (st, p, u, sr, n, outL, outR, mono);
        return;
    }

    const bool warps = p.warp1 != wOff || p.warp2 != wOff;
    const bool analog = p.engine == engAnalog;
    const bool fm = p.engine == engFm;

    if (analog)
    {
        if (warps) p.fine ? renderTable<true, false, true, true> (st, p, u, sr, n, modSrc, outL, outR, mono) : renderTable<true, false, true, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
        else       p.fine ? renderTable<true, false, false, true> (st, p, u, sr, n, modSrc, outL, outR, mono) : renderTable<true, false, false, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
    }
    else if (fm)
    {
        if (warps) p.fine ? renderTable<false, true, true, true> (st, p, u, sr, n, modSrc, outL, outR, mono) : renderTable<false, true, true, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
        else       p.fine ? renderTable<false, true, false, true> (st, p, u, sr, n, modSrc, outL, outR, mono) : renderTable<false, true, false, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
    }
    else
    {
        if (warps) p.fine ? renderTable<false, false, true, true> (st, p, u, sr, n, modSrc, outL, outR, mono) : renderTable<false, false, true, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
        else       p.fine ? renderTable<false, false, false, true> (st, p, u, sr, n, modSrc, outL, outR, mono) : renderTable<false, false, false, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
    }
}

// ------------------------------------------------------------------------------------------
void Sub::render (SubState& st, const Wavetable* basic, int shape, float hz, float sr, int n, float* mono, bool fine) noexcept
{
    std::fill (mono, mono + n, 0.0f);
    if (basic == nullptr) return;
    const float inc = std::min (hz / sr, 0.45f);
    const int level = fine ? Wavetable::fineLevelFor (hz, sr) : Wavetable::levelForFrequency (hz, sr);
    const int size = fine ? Wavetable::fineSize (level) : Wavetable::sizeForLevel (level);
    auto wave = [&] (int frame) { return fine ? basic->fineFrame (level, frame) : basic->frame (level, frame); };
    auto read = [fine] (const float* f, int sz, float p) { return fine ? Wavetable::readFine (f, sz, p) : Wavetable::read (f, sz, p); };
    float ph = st.phase;

    if (shape == 4)
    {
        const float* saw = wave (2);
        const float w = 0.75f;
        for (int i = 0; i < n; ++i)
        {
            mono[i] = read (saw, size, ph) - read (saw, size, wrap01 (ph + w));  // zero-mean, like the analog pulse
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        }
    }
    else
    {
        const float* f = wave (juce::jlimit (0, 3, shape));
        for (int i = 0; i < n; ++i)
        {
            mono[i] = read (f, size, ph);
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        }
    }
    st.phase = ph;
}

void Noise::render (NoiseState& st, int type, float color, float hz, float sr, int n, float* mono) noexcept
{
    if (type == 8)
    {
        // white noise with one filter: colour below the middle closes a low-pass, above it opens a high-pass
        const float c = clampf (color, -1.0f, 1.0f);
        const float fc = c < 0.0f ? 20.0f * std::pow (1000.0f, std::pow (1.0f + c, 0.8f)) : std::pow (10.0f, 1.1f + 3.4f * c + 0.8f * c * c);
        const bool open = std::abs (c) < 0.01f;
        const float trim = fc > sr * 0.4f && c > 0.0f ? (sr * 0.4f / fc) * (sr * 0.4f / fc) : 1.0f;
        const float g = std::tan (kPi * clampf (fc, 10.0f, sr * 0.4f) / sr), k = 1.41421f;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        for (int i = 0; i < n; ++i)
        {
            const float w = st.rng.nextBi() * 0.5f;
            const float v3 = w - st.ic2, v1 = a1 * st.ic1 + a2 * v3, v2 = st.ic2 + a2 * st.ic1 + a3 * v3;
            st.ic1 = 2.0f * v1 - st.ic1; st.ic2 = 2.0f * v2 - st.ic2;
            mono[i] = open ? w : c < 0.0f ? v2 : (w - k * v1 - v2) * trim;
        }
        return;
    }
    for (int i = 0; i < n; ++i)
    {
        const float w = st.rng.nextBi();
        float y = 0.0f;
        switch (type)
        {
            case 1: // pink
            {
                st.b[0] = 0.99886f * st.b[0] + w * 0.0555179f;
                st.b[1] = 0.99332f * st.b[1] + w * 0.0750759f;
                st.b[2] = 0.96900f * st.b[2] + w * 0.1538520f;
                st.b[3] = 0.86650f * st.b[3] + w * 0.3104856f;
                st.b[4] = 0.55000f * st.b[4] + w * 0.5329522f;
                st.b[5] = -0.7616f * st.b[5] - w * 0.0168980f;
                y = (st.b[0] + st.b[1] + st.b[2] + st.b[3] + st.b[4] + st.b[5] + st.b[6] + w * 0.5362f) * 0.2f;
                st.b[6] = w * 0.115926f;
                break;
            }
            case 2: st.brown = (st.brown + 0.02f * w) / 1.02f; y = st.brown * 3.5f; break;
            case 3:
                if (st.rng.next01() < 0.0015f) st.crackleEnv = 0.4f + 0.6f * st.rng.next01();
                y = st.crackleEnv * w;
                st.crackleEnv *= 0.6f;
                break;
            case 4:
                st.holdPh += hz * 2.0f / sr;
                if (st.holdPh >= 1.0f) { st.holdPh -= std::floor (st.holdPh); st.hold = w; }
                y = st.hold;
                break;
            case 5:
            {
                if (st.rng.next01() < 0.0004f) st.crackleEnv = 0.5f + 0.5f * st.rng.next01();
                st.b[0] = 0.97f * st.b[0] + 0.03f * w;
                y = st.b[0] * 1.2f + st.crackleEnv * w + 0.05f * w;
                st.crackleEnv *= 0.7f;
                break;
            }
            case 6:
            case 7:
            {
                float fc;
                float k;
                if (type == 6)
                {
                    if ((i & 31) == 0)
                    {
                        st.windVel += (st.rng.nextBi() * 0.02f - st.windVel * 0.05f);
                        st.wind = clamp01 (st.wind + st.windVel * 0.1f);
                    }
                    fc = 300.0f * std::exp2 (st.wind * 3.3f);
                    k = 0.35f;
                }
                else { fc = hz; k = 0.015f; }
                const float g = std::tan (kPi * clampf (fc, 20.0f, sr * 0.45f) / sr);
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const float v3 = w - st.ic2, v1 = a1 * st.ic1 + a2 * v3, v2 = st.ic2 + a2 * st.ic1 + a3 * v3;
                st.ic1 = 2.0f * v1 - st.ic1; st.ic2 = 2.0f * v2 - st.ic2;
                y = k * v1 * (type == 7 ? 6.0f : 1.6f);
                break;
            }
            default: y = w * 0.5f; break;
        }
        // tilt
        st.tilt += 0.08f * (y - st.tilt);
        if (color < 0.0f) y = lerpf (y, st.tilt * 1.6f, -color);
        else if (color > 0.0f) y = lerpf (y, (y - st.tilt) * 1.4f, color);
        mono[i] = y;
    }
}

} // namespace planets
