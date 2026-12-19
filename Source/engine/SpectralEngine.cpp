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
    if (pv.geti (ParamRegistry::get().idx().osc[(size_t) osc].engine) == engSpectral)
    {
        out.count = pv.geti (i.spPartials);
        out.arrange = pv.geti (i.spArrange);
        out.seed = pv.geti (i.spSeed);
        out.freeze = pv.on (i.spFreeze);
        out.stretch = pv.get (i.spStretch); out.shift = pv.get (i.spShift);
        out.odd = pv.get (i.spOddEven); out.tilt = pv.get (i.spTilt);
        out.breath = pv.get (i.spNoise); out.lock = pv.get (i.spFormant); out.formant = pv.get (i.spFShift);
        out.amount = pv.get (i.spArrAmt); out.scan = pv.get (i.spScan); out.warp = pv.get (i.spTWarp);
        out.decay = pv.get (i.spDecay); out.morph = pv.get (i.spMorph);
        out.posB = pv.get (i.spBPos); out.attack = pv.get (i.spAttack);
        return;
    }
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
    st.smooth.target = nullptr;
    if (p.engine == engSpectral)
    {
        st.system = -2;
        st.pos = p.pos;
        std::fill_n (st.cs, 64, 1.0f);
        return;
    }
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

namespace
{
struct Slice
{
    const SpecFrame *a, *b;
    float t;
    SpecLatent envelope;
    Slice (const SpectralSource& src, float pos)
    {
        float frame = clamp01 (pos) * (float) (src.numFrames() - 1);
        int index = (int) frame;
        a = &src.frames[(size_t) index];
        b = &src.frames[(size_t) std::min (index + 1, src.numFrames() - 1)];
        t = frame - (float) index;
        envelope = SpecLatent::lerp (a->latent, b->latent, t);
    }
    float residual (int k) const { return lerpf (a->resid[k], b->resid[k], t); }
};
}

void Spectral::partials (const OscBlock& p, float pos, float hz, float sr, float time, float* levels, float* frequencies) noexcept
{
    const auto& c = p.spec;
    std::fill_n (levels, 64, 0.0f);
    std::fill_n (frequencies, 64, 0.0f);
    if (! p.wt || p.wt->source.frames.empty()) return;
    const auto& src = p.wt->source;
    const auto& dest = c.target && ! c.target->source.frames.empty() ? c.target->source : src;
    Slice a (src, pos), b (dest, c.posB);
    const auto shape = SpecLatent::lerp (a.envelope, b.envelope, c.morph);
    const float offset = c.lock * std::log2 (hz / lerpf (src.refHz, dest.refHz, c.morph)) - c.formant;
    const float hit = c.attack * (2 * std::exp (-time * 18) - 1);
    float raw[64] {};
    int map[64];
    for (int k = 0; k < c.count; ++k)
    {
        map[k] = k;
        const float u = std::log2 ((float) (k+1));
        const float detail = lerpf (a.residual (k), b.residual (k), c.morph);
        const float logLevel = shape.eval (u + offset) + detail;
        raw[k] = std::exp (clampf (logLevel, -16, 3));
    }
    if (c.amount > 0)
    {
        if (c.arrange == 1) std::reverse (map, map + c.count);
        if (c.arrange == 2)
        {
            Rng random (0x3743ab1u ^ (0x9e3779b9u * (uint32_t) (c.seed - 1)));
            for (int k = c.count-1; k > 0; --k)
                std::swap (map[k], map[random.nextU() % (uint32_t) (k+1)]);
        }
        if (c.arrange == 3)
            std::sort (map, map + c.count, [&] (int x, int y) { return raw[x] > raw[y]; });
    }
    float power = 0;
    for (int k = 0; k < c.count; ++k)
    {
        const float h = (float) (k+1);
        const float u = std::log2 (h);
        float ratio = h * std::exp2 (0.11f * c.stretch * u) + 0.9f * c.shift;
        if (c.arrange == 0) ratio += c.amount * 0.52f * (float) k;
        float freq = hz * ratio;
        if (freq > .49f * sr || freq < 8) continue;
        frequencies[k] = freq;
        const float edge = clamp01 ((.49f - freq / sr) * 25);
        float amp = lerpf (raw[k], raw[map[k]], c.amount) * edge;
        amp *= 1 + (k % 2 == 0 ? c.odd : -c.odd);
        amp *= std::exp2 (u * (c.tilt * .7f + hit * .12f));
        power += amp * amp;
        const float damping = c.decay > 0 ? u : 6-u;
        levels[k] = amp * std::exp (-std::abs (c.decay) * damping * time * .55f);
    }
    const float gain = std::min (8.0f, .83f / std::sqrt (power + .0001f)) * (1 + .54f * hit);
    for (int k = 0; k < c.count; ++k) levels[k] *= gain;
}

static void resynth (SpectralOscState& st, const OscBlock& p, float sr, int n,
                     float* mono, float* left, float* right) noexcept
{
    if (st.system != -2) Spectral::noteOn (st, p);
    const auto& c = p.spec;
    const float dt = (float) n / sr;
    if (! c.freeze && p.wt)
    {
        const auto& source = p.wt->source;
        st.scan += dt * c.scan * source.scanRate() / (float) std::max (1, source.numFrames()-1);
        st.scan -= 2 * std::floor (st.scan * .5f);
        float x = p.pos + st.scan;
        x -= 2 * std::floor (x * .5f);
        st.pos = clamp01 (tensionCurve (1 - std::abs (x - 1), c.warp));
        st.time += dt;
    }
    alignas (16) float amp[64], freq[64], ds[64], dc[64], da[64];
    Spectral::partials (p, st.pos, noteToHz (p.pitch), sr, st.time, amp, freq);
    const float glide = st.started ? 1 - std::exp (-dt / .003f) : 1;
    st.started = true;
    int count = 0;
    for (int k = 0; k < 64; ++k)
    {
        if (amp[k] < 1.e-6f && st.amp[k] < 1.e-6f) { st.amp[k] = 0; continue; }
        count = k + 1;
    }
    for (int k = 0; k < count; ++k)
    {
        const float phase = freq[k] / sr;
        ds[k] = Osc::fastSin01 (phase); dc[k] = Osc::fastSin01 (phase + .25f);
        const float mag = 1.5f - .5f * (st.sn[k]*st.sn[k] + st.cs[k]*st.cs[k]);
        st.sn[k] *= mag; st.cs[k] *= mag;
        da[k] = glide * (amp[k] - st.amp[k]) / (float) n;
    }
    float l,r;
    panGains (p.pan, l,r);
    float air = 0;
    if (p.wt && ! p.wt->source.frames.empty())
    {
        const auto& src = p.wt->source;
        float noise = src.frames[(size_t) (st.pos * (float) (src.numFrames()-1))].noise[0];
        air = clamp01 (noise + c.breath);
    }
    for (int j = 0; j < n; ++j)
    {
        float sum = 0;
        for (int k = 0; k < count; ++k)
        {
            st.amp[k] += da[k];
            sum += st.sn[k] * st.amp[k];
            const float sn = st.sn[k]*dc[k] + st.cs[k]*ds[k];
            st.cs[k] = st.cs[k]*dc[k] - st.sn[k]*ds[k];
            st.sn[k] = sn;
        }
        mono[j] = lerpf (sum, st.rng.nextBi() * .62f, air * .65f);
        left[j] += l * p.level * mono[j];
        right[j] += r * p.level * mono[j];
    }
}

void Spectral::render (SpectralOscState& st, const OscBlock& p, float sr, int n, const float* modSrc,
                       float* outL, float* outR, float* mono) noexcept
{
    if (p.engine == engSpectral) { resynth (st, p, sr, n, mono, outL, outR); return; }
    if (st.system != p.spec.system) noteOn (st, p);
    auto& c = st.smooth;
    const float mix = 1 - std::exp (-(float) n / (0.005f * sr));
    for (auto m : { &SpectralOscBlock::order, &SpectralOscBlock::couple, &SpectralOscBlock::ratio,
                    &SpectralOscBlock::feedback, &SpectralOscBlock::drive, &SpectralOscBlock::noise,
                    &SpectralOscBlock::proj, &SpectralOscBlock::force })
        c.*m += mix * (p.spec.*m - c.*m);
    const float delta = clampf (noteToHz (p.pitch) / sr, 0.00001f, 0.45f);
    // At low pitches, integrate once and interpolate the midpoint before the nonlinear stage.
    const float detuned = delta * semitonesToRatio (c.ratio);
    const bool slow = std::max (delta, detuned) < .016f && c.noise < .01f && c.force < .01f;
    const float scale = slow ? 1.0f : .5f;
    const Flow main (c, delta * scale), twin (c, std::min (0.23f, detuned * scale));
    const int lag = juce::jlimit (2, 511, (int) (0.75f / delta));
    const float dcRate = 1 - std::exp (-kTwoPi * std::min (75.0f / sr, delta * 0.18f));
    float l, r;
    panGains (p.pan, l, r);
    for (int j = 0; j < n; ++j)
    {
        const float input = c.feedback * st.delay[(st.cursor + 512 - lag) & 511]
                          + (modSrc ? c.force * modSrc[j] : 0);
        float sum = 0;
        auto advance = [&]
        {
            const float u = 0.16f * fastTanh (input + c.noise * st.rng.nextBi());
            const float pull = 0.055f * c.couple * fastTanh (st.b.y - st.a.y);
            float y = main.tick (st.a, u + pull, c.proj);
            if (c.couple > 0.0001f)
                y = lerpf (y, twin.tick (st.b, u - pull, c.proj), 0.46f * c.couple);
            return y;
        };
        const float before = lerpf (st.a.y, st.b.y, .46f * c.couple);
        const float next = advance();
        for (int pass = 0; pass < 2; ++pass)
        {
            float y = slow ? (pass == 0 ? .5f * (before + next) : next) : (pass == 0 ? next : advance());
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
