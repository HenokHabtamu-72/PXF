#include "ModulationEngine.h"
#include "Modulators.h"

namespace planets
{
// ============================================================================================
// MotionStore
// ============================================================================================
MotionStore::MotionStore()
{
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        cur[(size_t) k].store (0);
        has[(size_t) k].store (0);
        for (auto& t : tab[(size_t) k]) t.fill (0.0f);
    }
}

float MotionStore::read (const float* t, float phase) noexcept
{
    const float x = clamp01 (phase) * (float) (kPoints - 1);
    const int i = std::min ((int) x, kPoints - 2);
    const float f = x - (float) i;
    return t[i] + f * (t[i + 1] - t[i]);
}

bool MotionStore::publish (int lane, const float* points, bool mayWait) noexcept
{
    if (lane < 0 || lane >= kNumMotionLanes) return true;
    int expected = 0;
    while (! busy.compare_exchange_weak (expected, 1, std::memory_order_acquire))
    {
        if (! mayWait) return false;
        expected = 0;
        juce::Thread::yield();
    }
    const int back = 1 - cur[(size_t) lane].load();
    auto& t = tab[(size_t) lane][(size_t) back];
    if (points != nullptr)
        for (int i = 0; i < kPoints; ++i) t[(size_t) i] = clamp01 (points[i]);
    else
        t.fill (0.0f);
    cur[(size_t) lane].store (back, std::memory_order_release);
    has[(size_t) lane].store (points != nullptr ? 1 : 0, std::memory_order_release);
    busy.store (0, std::memory_order_release);
    version.fetch_add (1);
    return true;
}

bool MotionStore::tryPublish (int lane, const float* points) noexcept { return publish (lane, points, false); }

void MotionStore::setLane (int lane, const std::vector<float>& points)
{
    if (points.empty()) { clearLane (lane); return; }
    std::array<float, kPoints> r {};
    const int n = (int) points.size();
    for (int i = 0; i < kPoints; ++i)
    {
        // resample to kPoints
        const float x = n > 1 ? (float) i * (float) (n - 1) / (float) (kPoints - 1) : 0.0f;
        const int a = std::min ((int) x, n - 1);
        const int b = std::min (a + 1, n - 1);
        const float f = x - (float) a;
        r[(size_t) i] = points[(size_t) a] + f * (points[(size_t) b] - points[(size_t) a]);
    }
    publish (lane, r.data(), true);
}

void MotionStore::clearLane (int lane) { publish (lane, nullptr, true); }

std::vector<float> MotionStore::getLane (int lane) const
{
    if (lane < 0 || lane >= kNumMotionLanes || ! hasData (lane)) return {};
    const float* t = table (lane);
    return std::vector<float> (t, t + kPoints);
}

juce::String MotionStore::toString() const
{
    // 12-bit values, three hex digits each; lanes separated by '|', an empty lane is empty
    static const char* hex = "0123456789abcdef";
    juce::String out;
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        if (k > 0) out << "|";
        if (! hasData (k)) continue;
        const float* t = table (k);
        juce::String s;
        s.preallocateBytes ((size_t) kPoints * 3 + 4);
        for (int i = 0; i < kPoints; ++i)
        {
            const int q = juce::jlimit (0, 4095, (int) std::lround (clamp01 (t[i]) * 4095.0f));
            const char c[4] = { hex[(q >> 8) & 15], hex[(q >> 4) & 15], hex[q & 15], 0 };
            s << c;
        }
        out << s;
    }
    return out;
}

void MotionStore::fromString (const juce::String& s)
{
    auto parts = juce::StringArray::fromTokens (s, "|", "");
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        const auto p = k < parts.size() ? parts[k].trim() : juce::String();
        if (p.length() < kPoints * 3) { clearLane (k); continue; }
        std::vector<float> v ((size_t) kPoints);
        for (int i = 0; i < kPoints; ++i)
            v[(size_t) i] = (float) p.substring (i * 3, i * 3 + 3).getHexValue32() / 4095.0f;
        setLane (k, v);
    }
}

// ============================================================================================
// ModulationGlobal
// ============================================================================================
ModulationGlobal::ModulationGlobal()
{
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        recordRequest[(size_t) k].store (reqNone);
        recState[(size_t) k].store (recIdle);
        recProgress[(size_t) k].store (0.0f);
        dispMotion[(size_t) k].store (0.0f);
        dispPhase[(size_t) k].store (0.0f);
    }
}

void ModulationGlobal::prepare (float sampleRate) noexcept
{
    sr = sampleRate > 0.0f ? sampleRate : 48000.0f;
    LfoState::warm();   // builds the attractor seed tables off the audio thread
}

void ModulationGlobal::reset() noexcept
{
    for (auto& l : lanes)
    {
        l.loopPhase = 0.0;
        l.value = 0.0f;
        l.state = recIdle;
        l.pending = false;
        l.recLast = -1;
    }
    for (int k = 0; k < kNumMotionLanes; ++k) recState[(size_t) k].store (recIdle);
    cx = 0.1; cy = 0.0; cz = -0.1;
    meanX = meanY = meanZ = 0.0;
    varX = varY = varZ = 1.0;
    chaosFresh = true;
    mixLevel = mixFollow = 0.0f;
    energy = 0.0f;
    lastNote = -1;
}

float ModulationGlobal::smoothCoef (float smooth, float dt) noexcept
{
    if (smooth <= 0.0005f) return 0.0f;
    const float tau = smooth * smooth * 0.5f + 1.0e-4f;
    return std::exp (-dt / tau);
}

void ModulationGlobal::writeGlobalSources (float* src) noexcept
{
    // per-voice values (Retrig / One-shot lanes, the voice follower, the interval) stay as the
    // engine copied them from the newest voice
    for (int k = 0; k < kNumMotionLanes; ++k)
        if (laneMode[(size_t) k] == motLoop || lanes[(size_t) k].state == recRecording)
            src[msMotion1 + k] = lanes[(size_t) k].value;
    src[msChaosX] = chaosX;
    src[msChaosY] = chaosY;
    if (followMode == 1) src[msFollow] = mixFollow;
    src[msEnergy] = energy;
}

float ModulationGlobal::inputValue (int lane, int input, const float* src) const noexcept
{
    juce::ignoreUnused (lane);
    const int s = ModChoices::motionInputSource (input);
    if (s == -1) return padX.load (std::memory_order_relaxed);
    if (s == -2) return padY.load (std::memory_order_relaxed);
    return s > msNone && s < kNumModSrc ? clamp01 (src[s]) : 0.0f;
}

float ModulationGlobal::laneSeconds (const ParamView& pv, int lane, double bpm) const noexcept
{
    const auto& li = ParamRegistry::get().idx().modx.lane[(size_t) lane];
    if (pv.on (li.sync)) return (float) (TempoDiv::beats (pv.geti (li.div)) * 60.0 / std::max (1.0, bpm));
    return std::max (0.05f, pv.get (li.time));
}

void ModulationGlobal::advanceGlobal (const ParamView& pv, const float* src, float dt, double bpm, double ppq, bool playing) noexcept
{
    const auto& ix = ParamRegistry::get().idx().modx;

    // ---------------- motion lanes ----------------
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        auto& L = lanes[(size_t) k];
        const auto& li = ix.lane[(size_t) k];
        const int mode = pv.geti (li.mode);
        const bool sync = pv.on (li.sync);
        const double len = laneSeconds (pv, k, bpm);
        laneMode[(size_t) k] = mode;
        laneLen[(size_t) k] = len;
        laneSmooth[(size_t) k] = pv.get (li.smooth);
        const float in = inputValue (k, pv.geti (li.input), src);
        liveValue[(size_t) k] = in;

        // the shared loop clock (Loop mode plays it; recordings are placed on it)
        if (sync && playing)
        {
            const double beats = TempoDiv::beats (pv.geti (li.div));
            double ph = ppq / beats;
            L.loopPhase = ph - std::floor (ph);
        }
        else
        {
            L.loopPhase += (double) dt / len;
            L.loopPhase -= std::floor (L.loopPhase);
        }

        // requests from the Lab page
        const int req = recordRequest[(size_t) k].exchange (reqNone);
        if (req == reqArm && L.state == recIdle) { L.state = recArmed; L.armBase = in; }
        else if (req == reqStart || (req == reqArm && L.state == recArmed))
        {
            L.state = recRecording; L.recElapsed = 0.0; L.recLast = -1;
            L.recStartPhase = mode == motLoop ? L.loopPhase : 0.0;
        }
        else if (req == reqStop)
        {
            if (L.state == recRecording)
            {
                // hold the last value over the part not performed
                const float last = L.recLast >= 0 ? L.buf[(size_t) L.recLast] : in;
                const int start = (int) (L.recStartPhase * (double) MotionStore::kPoints);
                const int done = L.recLast >= 0 ? L.recLast : start;
                for (int i = done + 1; i < done + MotionStore::kPoints; ++i)
                {
                    const int w = i % MotionStore::kPoints;
                    if (w == start) break;
                    L.buf[(size_t) w] = last;
                }
                L.pending = true;
            }
            L.state = recIdle;
        }

        if (L.state == recArmed && std::abs (in - L.armBase) > 0.004f)
        {
            L.state = recRecording; L.recElapsed = 0.0; L.recLast = -1;
            L.recStartPhase = mode == motLoop ? L.loopPhase : 0.0;
        }

        if (L.state == recRecording)
        {
            L.recElapsed += (double) dt;
            const double prog = std::min (1.0, L.recElapsed / len);
            double wp = L.recStartPhase + prog;
            const int idx = (int) ((wp - std::floor (wp)) * (double) MotionStore::kPoints) % MotionStore::kPoints;
            if (L.recLast < 0) L.buf[(size_t) idx] = in;
            else
            {
                // fill every point passed since the last block
                int i = L.recLast;
                int guard = 0;
                while (i != idx && guard++ < MotionStore::kPoints)
                {
                    i = (i + 1) % MotionStore::kPoints;
                    L.buf[(size_t) i] = in;
                }
            }
            L.recLast = idx;
            recProgress[(size_t) k].store ((float) prog, std::memory_order_relaxed);
            if (prog >= 1.0)
            {
                L.state = recIdle;
                L.pending = true;
            }
        }
        if (L.pending && motion.tryPublish (k, L.buf.data())) L.pending = false;
        recState[(size_t) k].store (L.state, std::memory_order_relaxed);

        // the lane's value: live input while recording, else the curve
        float target;
        if (L.state == recRecording) target = in;
        else if (mode == motLoop) target = motion.hasData (k) ? MotionStore::read (motion.table (k), (float) L.loopPhase) : 0.0f;
        else target = L.value;   // per voice
        const float c = smoothCoef (laneSmooth[(size_t) k], dt);
        L.value = target + c * (L.value - target);
        if (mode == motLoop || L.state == recRecording)
        {
            dispMotion[(size_t) k].store (L.value, std::memory_order_relaxed);
            dispPhase[(size_t) k].store ((float) L.loopPhase, std::memory_order_relaxed);
        }
    }

    // ---------------- gravity pair ----------------
    {
        const double freq = pv.on (ix.chaosSync) ? bpm / 60.0 / TempoDiv::beats (pv.geti (ix.chaosDiv)) : (double) pv.get (ix.chaosRate);
        const double b = 0.32 - 0.27 * (double) clamp01 (pv.get (ix.chaosAmount));
        const double sim = freq * 12.0 * (double) dt;          // one loop of the attractor is about 12 time units
        const int steps = juce::jlimit (1, 32, (int) std::ceil (sim / 0.05));
        const double h = sim / (double) steps;
        for (int s = 0; s < steps; ++s)
        {
            const double dx = std::sin (cy) - b * cx, dy = std::sin (cz) - b * cy, dz = std::sin (cx) - b * cz;
            const double mx = cx + 0.5 * h * dx, my = cy + 0.5 * h * dy, mz = cz + 0.5 * h * dz;
            cx += h * (std::sin (my) - b * mx);
            cy += h * (std::sin (mz) - b * my);
            cz += h * (std::sin (mx) - b * mz);
        }
        if (! (std::abs (cx) + std::abs (cy) + std::abs (cz) < 1.0e4)) { cx = 0.1; cy = 0.0; cz = -0.1; chaosFresh = true; }

        // follow the attractor's own centre and size, so every regime uses the full range
        const double a = 1.0 - std::exp (-sim / 40.0);
        if (chaosFresh) { meanX = cx; meanY = cy; meanZ = cz; varX = varY = varZ = 0.25; chaosFresh = false; }
        meanX += a * (cx - meanX); meanY += a * (cy - meanY); meanZ += a * (cz - meanZ);
        varX += a * ((cx - meanX) * (cx - meanX) - varX);
        varY += a * ((cy - meanY) * (cy - meanY) - varY);
        varZ += a * ((cz - meanZ) * (cz - meanZ) - varZ);
        auto norm = [] (double v, double m, double var)
        {
            return 0.5f + 0.5f * (float) std::tanh ((v - m) / (1.6 * std::sqrt (std::max (var, 1.0e-4))));
        };
        const float tx = norm (cx, meanX, varX), ty = norm (cy, meanY, varY), tz = norm (cz, meanZ, varZ);
        const float c = smoothCoef (pv.get (ix.chaosSmooth), dt);
        chaosX = tx + c * (chaosX - tx);
        chaosY = ty + c * (chaosY - ty);
        chaosZ = tz + c * (chaosZ - tz);
        dispChaosX.store (chaosX, std::memory_order_relaxed);
        dispChaosY.store (chaosY, std::memory_order_relaxed);
        dispChaosZ.store (chaosZ, std::memory_order_relaxed);
    }

    // ---------------- follower, energy ----------------
    followMode = pv.geti (ix.followMode);
    followAtk = pv.get (ix.followAttack);
    followRel = pv.get (ix.followRelease);
    followGain = dbToGain (pv.get (ix.followGain));
    {
        const float target = clamp01 (mixLevel * followGain);
        const float tau = target > mixFollow ? followAtk : followRel;
        mixFollow = target + std::exp (-dt / std::max (1.0e-4f, tau)) * (mixFollow - target);
        if (followMode == 1) dispFollow.store (mixFollow, std::memory_order_relaxed);
    }
    energyRise = pv.get (ix.energyRise);
    energy *= std::exp (-dt / std::max (0.05f, pv.get (ix.energyDecay)));
    dispEnergy.store (energy, std::memory_order_relaxed);
}

void ModulationGlobal::voiceStart (ModVoiceState& st, int note, float velocity) noexcept
{
    juce::ignoreUnused (velocity);
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        st.motionPhase[k] = 0.0f;
        st.motionVal[k] = motion.hasData (k) ? motion.table (k)[0] : 0.0f;
    }
    st.follow = 0.0f;
    st.level = 0.0f;
    for (auto& f : st.filterFmFc) f = 0.0f;
    st.intervalSemis = lastNote >= 0 ? (float) (note - lastNote) : 0.0f;
    lastNote = note;
    st.fresh = true;
    energy += energyRise * (1.0f - energy);
}

void ModulationGlobal::voiceSources (ModVoiceState& st, float* src, const float* globalSrc, const ParamView& pv, float dt) noexcept
{
    const auto& ix = ParamRegistry::get().idx().modx;

    // motion: Loop lanes are shared, Retrig / One-shot lanes play one copy per voice
    for (int k = 0; k < kNumMotionLanes; ++k)
    {
        const int mode = laneMode[(size_t) k];
        if (mode == motLoop || lanes[(size_t) k].state == recRecording)
        {
            src[msMotion1 + k] = globalSrc[msMotion1 + k];
            continue;
        }
        st.motionPhase[k] += (float) ((double) dt / std::max (0.01, laneLen[(size_t) k]));
        if (st.motionPhase[k] >= 1.0f)
            st.motionPhase[k] = mode == motOneShot ? 1.0f : st.motionPhase[k] - std::floor (st.motionPhase[k]);
        const float target = motion.hasData (k) ? MotionStore::read (motion.table (k), st.motionPhase[k]) : 0.0f;
        const float c = st.fresh ? 0.0f : smoothCoef (laneSmooth[(size_t) k], dt);
        st.motionVal[k] = target + c * (st.motionVal[k] - target);
        src[msMotion1 + k] = st.motionVal[k];
        dispMotion[(size_t) k].store (st.motionVal[k], std::memory_order_relaxed);
        dispPhase[(size_t) k].store (st.motionPhase[k], std::memory_order_relaxed);
    }

    src[msChaosX] = globalSrc[msChaosX];
    src[msChaosY] = globalSrc[msChaosY];
    src[msEnergy] = globalSrc[msEnergy];

    // follower: each voice listens to itself, or to the whole mix
    if (followMode == 0)
    {
        const float target = clamp01 (st.level * followGain);
        const float tau = target > st.follow ? followAtk : followRel;
        st.follow = target + std::exp (-dt / std::max (1.0e-4f, tau)) * (st.follow - target);
        src[msFollow] = st.follow;
        dispFollow.store (st.follow, std::memory_order_relaxed);
    }
    else src[msFollow] = globalSrc[msFollow];

    // interval: 0.5 = same note, 1 = a full range up, 0 = a full range down
    const float range = (float) std::max (1, pv.geti (ix.intervalRange));
    src[msInterval] = 0.5f + 0.5f * clampf (st.intervalSemis / range, -1.0f, 1.0f);
    dispInterval.store (src[msInterval], std::memory_order_relaxed);
    st.fresh = false;
}

void ModulationGlobal::voiceOutput (ModVoiceState& st, const float* L, const float* R, const float* amp, int n) noexcept
{
    float e = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float a = amp[i];
        e += (L[i] * L[i] + R[i] * R[i]) * a * a;
    }
    st.level = std::sqrt (e / (2.0f * (float) std::max (1, n)));
}

} // namespace planets
