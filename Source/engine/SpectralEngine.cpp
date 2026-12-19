#include "SpectralEngine.h"
#include "Oscillator.h"
#include "ChaosSystems.h"

namespace planets
{
void SpectralGlobal::prepare (float) noexcept {}
void SpectralGlobal::reset() noexcept {}

void Spectral::fill (const ParamView& pv, int osc, const SpectralGlobal&, SpectralOscBlock& out) noexcept
{
    const auto& i = ParamRegistry::get().idx().spec.osc[(size_t) osc];
    out.system = pv.geti (i.chSystem);
    out.order = pv.get (i.chOrder);
    out.couple = pv.get (i.chCouple);
    out.ratio = pv.get (i.chRatio);
    out.feedback = pv.get (i.chFeedback);
    out.drive = pv.get (i.chDrive);
    out.noise = pv.get (i.chNoise);
    out.proj = pv.get (i.chProj);
    out.force = pv.get (i.chForce);
}

void Spectral::noteOn (SpectralOscState& st, const OscBlock& p) noexcept
{
    st = SpectralOscState {};
    st.smooth = p.spec;
    st.system = p.spec.system;
    chaos::initialState (st.system, st.a.s);
    chaos::initialState (st.system, st.b.s);
    st.b.s[0] += 0.018f;
    st.rng.seed (freshSeed());
}

namespace
{
struct Flow
{
    int sys, steps;
    float bif, gain, step, cycles, offset[3] {}, weight[3] {};
    Flow (const SpectralOscBlock& c, float delta) noexcept
    {
        sys = c.system;
        bif = chaos::bifurcation (sys, c.order);
        gain = chaos::inputGain (sys, bif);
        cycles = delta;
        float dt = delta / chaos::cyclesPerUnit (sys, c.order);
        steps = 1 + (int) (dt / chaos::maxStep (sys));
        step = dt / (float) steps;
        if (sys == chaos::sysLogistic) return;
        for (int k = 0; k < 3; ++k)
        {
            offset[k] = chaos::table11 (chaos::kMean[sys][k], c.order);
            weight[k] = clamp01 (1 - std::abs (2 * c.proj - (float) k))
                        / chaos::table11 (chaos::kSd[sys][k], c.order);
        }
    }

    float tick (SpectralOscState::Orbit& v, float input, float projection) const noexcept
    {
        if (sys == chaos::sysLogistic)
        {
            // A cycle clock preserves pitch even at the map's fixed point.
            v.phase += cycles;
            if (v.phase >= 1)
            {
                v.phase -= 1;
                v.last = v.s[0];
                v.s[0] = clampf (bif * v.last * (1 - v.last) + 0.08f * input, 0.001f, 0.999f);
            }
            const float x = lerpf (v.last, v.s[0], 0.5f - 0.5f * std::cos (v.phase * kPi));
            v.y = Osc::fastSin01 (v.phase) * (0.25f + 1.6f * x)
                + projection * (x - 0.5f) * (1 + Osc::fastSin01 (2 * v.phase));
            return v.y;
        }
        const bool driven = chaos::isDriven (sys);
        for (int j = 0; j < steps; ++j)
        {
            const float d = cycles / (float) steps;
            const float ph = v.phase;
            if (driven)
            {
                v.phase += d;
                if (v.phase >= 1) v.phase -= 1;
            }
            chaos::rk4 (sys, v.s, bif, gain * input, step,
                        driven ? Osc::fastSin01 (ph + 0.25f) : 0,
                        driven ? Osc::fastSin01 (ph + 0.5f * d + 0.25f) : 0,
                        driven ? Osc::fastSin01 (v.phase + 0.25f) : 0);
            if (! chaos::sane (v.s)) chaos::initialState (sys, v.s);
        }
        if (sys == chaos::sysPendulum && std::abs (v.s[0]) > kPi)
            v.s[0] -= std::copysign (kTwoPi, v.s[0]);
        float obs[3];
        chaos::observe (sys, v.s, obs);
        v.y = 0;
        for (int k = 0; k < 3; ++k) v.y += (obs[k] - offset[k]) * weight[k];
        return clampf (v.y, -5, 5);
    }
};
}

void Spectral::render (SpectralOscState& st, const OscBlock& p, float sr, int n, const float* modSrc,
                       float* outL, float* outR, float* mono) noexcept
{
    if (p.engine != engChaos) { std::fill_n (mono, n, 0.0f); return; }
    if (st.system != p.spec.system) noteOn (st, p);
    auto& c = st.smooth;
    const float mix = 1 - std::exp (-(float) n / (0.005f * sr));
    for (auto m : { &SpectralOscBlock::order, &SpectralOscBlock::couple, &SpectralOscBlock::ratio,
                    &SpectralOscBlock::feedback, &SpectralOscBlock::drive, &SpectralOscBlock::noise,
                    &SpectralOscBlock::proj, &SpectralOscBlock::force })
        c.*m += mix * (p.spec.*m - c.*m);
    const float delta = clampf (noteToHz (p.pitch) / sr, 0.00001f, 0.45f);
    const Flow main (c, delta * 0.5f), twin (c, std::min (0.23f, delta * 0.5f * semitonesToRatio (c.ratio)));
    const int lag = juce::jlimit (2, 511, (int) (0.75f / delta));
    const float dcRate = 1 - std::exp (-kTwoPi * std::min (75.0f / sr, delta * 0.18f));
    float l, r;
    panGains (p.pan, l, r);
    for (int j = 0; j < n; ++j)
    {
        const float input = c.feedback * st.delay[(st.cursor + 512 - lag) & 511]
                          + (modSrc ? c.force * modSrc[j] : 0);
        float sum = 0;
        for (int pass = 0; pass < 2; ++pass)
        {
            const float u = 0.16f * fastTanh (input + c.noise * st.rng.nextBi());
            const float pull = 0.055f * c.couple * fastTanh (st.b.y - st.a.y);
            float y = main.tick (st.a, u + pull, c.proj);
            if (c.couple > 0.0001f)
                y = lerpf (y, twin.tick (st.b, u - pull, c.proj), 0.46f * c.couple);
            y = fastTanh (y * (0.74f + 3 * c.drive)) / (1 + 0.5f * c.drive);
            // Cascaded half-band averaging before decimation.
            const float lp = 0.5f * (y + st.prev);
            st.prev = y;
            sum += 0.25f * (lp + st.low);
            st.low = lp;
        }
        st.dc += dcRate * (sum - st.dc);
        mono[j] = sum - st.dc;
        st.delay[st.cursor] = mono[j];
        st.cursor = (st.cursor + 1) & 511;
        outL[j] += l * p.level * mono[j];
        outR[j] += r * p.level * mono[j];
    }
}
} // namespace planets
