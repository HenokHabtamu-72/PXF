#include "Oscillator.h"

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

        void setup (int m, float amt) noexcept
        {
            mode = m; a = clamp01 (amt);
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

        float freqMul() const noexcept
        {
            if (mode == wSync || mode == wSyncWin) return syncMul;
            if (mode == wFm) return 1.0f + fmDepth * 0.7f;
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
                default:        return s;
            }
        }
    };

    inline float readFrames (const float* A, const float* B, int size, float p, float t) noexcept
    {
        const float a = Wavetable::read (A, size, p);
        if (t <= 0.0f) return a;
        return a + t * (Wavetable::read (B, size, p) - a);
    }

    template <bool Analog, bool Fm, bool Warps>
    void renderTable (OscState& st, const OscBlock& p, const UniLayout& u, float sr, int n, const float* mod,
                      float* L, float* R, float* mono) noexcept
    {
        const Wavetable* wt = Analog ? p.basic : p.wt;
        if (wt == nullptr) return;

        WarpConst w1, w2;
        w1.setup (p.warp1, p.warp1Amt);
        w2.setup (p.warp2, p.warp2Amt);
        const float freqMul = std::max (w1.freqMul(), w2.freqMul());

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
            const float fpos = clamp01 (p.pos) * (float) (wt->numFrames - 1);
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
            const int level = Wavetable::levelForFrequency (hz * freqMul * fmEff, sr);
            const int size = Wavetable::sizeForLevel (level);
            const float* A = wt->frame (level, f0);
            const float* B = wt->frame (level, f1);
            const float* sawF = Analog ? wt->frame (level, 2) : nullptr;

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
            const float gl = u.gl[k], gr = u.gr[k], wm = u.w[k];

            for (int i = 0; i < n; ++i)
            {
                float pp = ph;
                ph += inc;
                if (ph >= 1.0f) ph -= 1.0f;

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
                    float win = 1.0f;
                    bool zero = false;
                    float q = w1.phase (pp, pp, mv, win, zero);
                    q = w2.phase (pp, q, mv, win, zero);
                    q = wrap01 (q);
                    if (Analog)
                    {
                        if (analogSeg == 2)
                        {
                            const float sawV = Wavetable::read (sawF, size, q);
                            const float pulse = sawV - Wavetable::read (sawF, size, wrap01 (q + pulseW));  // difference of two zero-mean saws: already DC-free
                            s = sawV + ft * (pulse - sawV);
                        }
                        else s = readFrames (A, B, size, q, ft);
                    }
                    else s = readFrames (A, B, size, q, ft);
                    if (zero) s = 0.0f;
                    s = w1.output (s, pp, mv, win);
                    s = w2.output (s, pp, mv, win);
                }
                else
                {
                    if (Analog && analogSeg == 2)
                    {
                        const float sawV = Wavetable::read (sawF, size, pp);
                        const float pulse = sawV - Wavetable::read (sawF, size, wrap01 (pp + pulseW));  // difference of two zero-mean saws: already DC-free
                        s = sawV + ft * (pulse - sawV);
                    }
                    else s = readFrames (A, B, size, pp, ft);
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

    void renderGranular (OscState& st, const OscBlock& p, float sr, int n, float* L, float* R, float* mono) noexcept
    {
        const GrainSource* src = p.grain;
        if (src == nullptr || src->length() < 16) return;

        const auto& lut = luts();
        const int len = src->length();
        const float* data = src->data.data();
        const float baseRate = std::exp2 ((p.pitch - src->rootNote) / 12.0f) * (src->sampleRate / sr);
        const float shape = clamp01 (p.grShape);
        const float* winA = shape < 0.5f ? lut.hann : lut.tukey;
        const float* winB = shape < 0.5f ? lut.tukey : lut.perc;
        const float winT = shape < 0.5f ? shape * 2.0f : (shape - 0.5f) * 2.0f;
        const float grainLen = std::max (16.0f, p.grSize * sr);
        const float density = std::max (0.5f, p.grDensity);
        const float overlap = std::max (1.0f, density * p.grSize);
        const float gain = p.level * 1.6f / std::sqrt (overlap);
        const float monoGain = 1.6f / std::sqrt (overlap);

        // scan moves the read position through the source in real time (1 = original speed)
        st.scan += (double) p.grScan * (double) n * (double) (src->sampleRate / sr) / (double) len;
        st.scan -= std::floor (st.scan);

        float panL, panR;
        panGains (p.pan, panL, panR);

        for (int i = 0; i < n; ++i)
        {
            st.spawnCountdown -= 1.0f;
            if (st.spawnCountdown <= 0.0f)
            {
                st.spawnCountdown += sr / density * (0.75f + 0.5f * st.rng.next01());
                for (auto& g : st.grains)
                {
                    if (g.active) continue;
                    g.active = true;
                    const double centre = (double) clamp01 (p.grPos) + st.scan;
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
                outL += v * g.gL;
                outR += v * g.gR;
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
    }

    if (p.engine == engModal)
        Physical::noteOn (st.phys, p);

    if (p.engine == engChaos || p.engine == engSpectral)
        Spectral::noteOn (st.spec, p);
}

void Osc::render (OscState& st, const OscBlock& p, float sr, int n, const float* modSrc, float* outL, float* outR, float* mono) noexcept
{
    std::fill (mono, mono + n, 0.0f);

    if (p.engine == engGranular)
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

    const bool warps = p.warp1 != wOff || p.warp2 != wOff;
    const bool analog = p.engine == engAnalog;
    const bool fm = p.engine == engFm;

    if (analog)
    {
        if (warps) renderTable<true, false, true> (st, p, u, sr, n, modSrc, outL, outR, mono);
        else       renderTable<true, false, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
    }
    else if (fm)
    {
        if (warps) renderTable<false, true, true> (st, p, u, sr, n, modSrc, outL, outR, mono);
        else       renderTable<false, true, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
    }
    else
    {
        if (warps) renderTable<false, false, true> (st, p, u, sr, n, modSrc, outL, outR, mono);
        else       renderTable<false, false, false> (st, p, u, sr, n, modSrc, outL, outR, mono);
    }
}

// ------------------------------------------------------------------------------------------
void Sub::render (SubState& st, const Wavetable* basic, int shape, float hz, float sr, int n, float* mono) noexcept
{
    std::fill (mono, mono + n, 0.0f);
    if (basic == nullptr) return;
    const float inc = std::min (hz / sr, 0.45f);
    const int level = Wavetable::levelForFrequency (hz, sr);
    const int size = Wavetable::sizeForLevel (level);
    float ph = st.phase;

    if (shape == 4)
    {
        const float* saw = basic->frame (level, 2);
        const float w = 0.75f;
        for (int i = 0; i < n; ++i)
        {
            mono[i] = Wavetable::read (saw, size, ph) - Wavetable::read (saw, size, wrap01 (ph + w));  // zero-mean, like the analog pulse
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        }
    }
    else
    {
        const float* f = basic->frame (level, juce::jlimit (0, 3, shape));
        for (int i = 0; i < n; ++i)
        {
            mono[i] = Wavetable::read (f, size, ph);
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        }
    }
    st.phase = ph;
}

void Noise::render (NoiseState& st, int type, float color, float hz, float sr, int n, float* mono) noexcept
{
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
