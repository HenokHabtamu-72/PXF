#include "Granular.h"
#include "Wavetables.h"
#include "../planets/PlanetCatalog.h"

namespace planets
{
static const char* const kTextureNames[] = { "Choir", "Glass", "Strings", "Wind", "Rain", "Pluck Run",
                                             "Metal", "Vox Chop", "Warm Pad", "Bells", "Organ", "Noise Swarm" };

int GrainSourceBank::numTextures() { return (int) (sizeof (kTextureNames) / sizeof (kTextureNames[0])); }

const juce::StringArray& GrainSourceBank::sourceNames()
{
    static const juce::StringArray names = []
    {
        juce::StringArray n;
        n.add ("User Sample");
        for (auto* s : kTextureNames) n.add (s);
        for (int i = 0; i < kNumPlanets; ++i) n.add (juce::String ("Surface: ") + planetInfo (i).name);
        return n;
    }();
    return names;
}

GrainSourceBank::GrainSourceBank()
    : sources ((size_t) sourceNames().size()),
      owned ((size_t) sourceNames().size()),
      requested ((size_t) sourceNames().size())
{
    for (auto& s : sources) s.store (nullptr);
    for (auto& r : requested) r.store (false);
    worker = std::thread ([this] { workerLoop(); });
}

GrainSourceBank::~GrainSourceBank()
{
    quit = true;
    { std::lock_guard<std::mutex> lk (qMutex); pending = true; }
    cv.notify_all();
    if (worker.joinable()) worker.join();
}

const GrainSource* GrainSourceBank::ensure (int index)
{
    if (index <= 0 || index >= (int) sources.size()) return nullptr;
    if (auto* s = sources[(size_t) index].load (std::memory_order_acquire)) return s;
    std::lock_guard<std::mutex> lk (buildMutex);
    if (auto* s = sources[(size_t) index].load (std::memory_order_acquire)) return s;
    owned[(size_t) index] = build (index);
    sources[(size_t) index].store (owned[(size_t) index].get(), std::memory_order_release);
    return owned[(size_t) index].get();
}

void GrainSourceBank::workerLoop()
{
    while (! quit.load())
    {
        {
            std::unique_lock<std::mutex> lk (qMutex);
            cv.wait_for (lk, std::chrono::milliseconds (50), [this] { return pending.load() || quit.load(); });
            pending = false;
        }
        if (quit.load()) break;
        for (int i = 1; i < (int) sources.size(); ++i)
            if (requested[(size_t) i].load() && sources[(size_t) i].load() == nullptr)
                ensure (i);
    }
}

// ------------------------------------------------------------------------------------------
namespace
{
    constexpr float SR = 48000.0f;

    struct SineTable
    {
        std::array<float, 4097> t {};
        SineTable() { for (int i = 0; i <= 4096; ++i) t[(size_t) i] = (float) std::sin (2.0 * 3.14159265358979 * i / 4096.0); }
        inline float operator() (double phase) const noexcept
        {
            const double p = (phase - std::floor (phase)) * 4096.0;
            const int i = (int) p;
            const float f = (float) (p - i);
            return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
        }
    };
    const SineTable& sine() { static const SineTable s; return s; }

    float formantEnv (float f, float f1, float f2, float f3)
    {
        auto lz = [] (float x, float c, float bw) { const float d = (x - c) / (bw * 0.5f); return 1.0f / std::sqrt (1.0f + d * d); };
        return lz (f, f1, 100.0f) + 0.55f * lz (f, f2, 130.0f) + 0.3f * lz (f, f3, 170.0f);
    }

    void normalise (std::vector<float>& d, float target = 0.9f)
    {
        float pk = 0.0f;
        for (auto v : d) pk = std::max (pk, std::abs (v));
        if (pk > 1.0e-6f)
            for (auto& v : d) v *= target / pk;
    }

    // PolyBLEP saw
    struct BlepSaw
    {
        double ph = 0.0;
        static double blep (double t, double dt)
        {
            if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
            if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
            return 0.0;
        }
        float next (double inc)
        {
            ph += inc; if (ph >= 1.0) ph -= 1.0;
            return (float) (2.0 * ph - 1.0 - blep (ph, inc));
        }
    };

    struct Svf
    {
        float ic1 = 0, ic2 = 0;
        float bp (float x, float fc, float q)
        {
            const float g = std::tan (3.14159265f * std::min (fc, 0.45f * SR) / SR);
            const float k = 1.0f / q;
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
            return v1;
        }
        float lp (float x, float fc, float q)
        {
            const float g = std::tan (3.14159265f * std::min (fc, 0.45f * SR) / SR);
            const float k = 1.0f / q;
            const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
            return v2;
        }
    };
}

std::unique_ptr<GrainSource> GrainSourceBank::build (int index) const
{
    auto src = std::make_unique<GrainSource>();
    src->name = sourceNames()[index];
    src->sampleRate = SR;
    auto& d = src->data;
    const auto& sn = sine();
    Rng rng ((uint32_t) (index * 92821 + 5));
    const float c3 = 130.8128f;

    if (index >= firstPlanetSource())
    {
        const int planet = index - firstPlanetSource();
        const HeightMap hm = loadPlanetHeightMap (planet);
        d.reserve ((size_t) (hm.width * hm.height + 4));
        for (int y = 0; y < hm.height; ++y)
        {
            float mean = 0.0f;
            for (int x = 0; x < hm.width; ++x) mean += hm.at (x, y);
            mean /= (float) hm.width;
            for (int x = 0; x < hm.width; ++x) d.push_back (hm.at (x, y) - mean);
        }
        normalise (d);
        const float rowHz = SR / (float) hm.width;
        src->rootNote = 69.0f + 12.0f * std::log2 (rowHz / 440.0f);
        for (int i = 0; i < 4; ++i) d.push_back (d[(size_t) i]);
        return src;
    }

    const int texture = index - 1;
    int len = (int) (SR * 8.0f);
    d.assign ((size_t) len, 0.0f);
    src->rootNote = 48.0f;

    switch (texture)
    {
        case 0: // Choir
        {
            const float det[4] = { -9.0f, -3.0f, 4.0f, 10.0f };
            for (int v = 0; v < 4; ++v)
            {
                const float f0 = c3 * semitonesToRatio (det[v] * 0.01f);
                const int np = std::min (60, (int) (7000.0f / f0));
                std::vector<double> ph ((size_t) np + 1);
                for (auto& p : ph) p = rng.next01();
                const float vibRate = 5.0f + 0.4f * (float) v;
                for (int i = 0; i < len; i += 64)
                {
                    const float t = (float) i / SR;
                    const float vv = 0.5f + 0.5f * std::sin (kTwoPi * t / 8.0f + (float) v);
                    const float f1 = 600.0f + 250.0f * vv, f2 = 900.0f + 300.0f * (1.0f - vv), f3 = 2600.0f;
                    const float vib = 1.0f + 0.0028f * std::sin (kTwoPi * vibRate * t);
                    for (int h = 1; h <= np; ++h)
                    {
                        const float fh = f0 * (float) h * vib;
                        const float a = formantEnv (fh, f1, f2, f3) / std::pow ((float) h, 0.6f) * 0.25f;
                        const double inc = fh / SR;
                        for (int k = i; k < std::min (len, i + 64); ++k)
                        {
                            ph[(size_t) h] += inc;
                            d[(size_t) k] += a * sn (ph[(size_t) h]);
                        }
                    }
                }
            }
            Svf air; // breath
            for (int i = 0; i < len; ++i) d[(size_t) i] += 0.02f * air.bp (rng.nextBi(), 3000.0f, 1.5f);
            break;
        }
        case 1: // Glass (root C4)
        {
            src->rootNote = 60.0f;
            const float f0 = c3 * 2.0f;
            const float ratios[5] = { 1.0f, 2.756f, 5.404f, 8.933f, 13.34f };
            for (float t0 = 0.0f; t0 < 7.6f; t0 += 0.6f)
            {
                const float amp = 0.5f + 0.5f * rng.next01();
                const int start = (int) (t0 * SR);
                for (int p = 0; p < 5; ++p)
                {
                    const float fq = f0 * ratios[p];
                    if (fq > 20000.0f) break;
                    const float decay = 2.4f / (1.0f + (float) p * 1.6f);
                    double ph = rng.next01();
                    const float a = amp * std::pow (0.6f, (float) p);
                    for (int k = start; k < len; ++k)
                    {
                        const float tt = (float) (k - start) / SR;
                        const float env = std::exp (-tt / decay);
                        if (env < 1.0e-4f) break;
                        ph += fq / SR;
                        d[(size_t) k] += a * env * sn (ph);
                    }
                }
            }
            break;
        }
        case 2: // Strings
        {
            BlepSaw s[7];
            float drift[7] {};
            for (int v = 0; v < 7; ++v) s[v].ph = rng.next01();
            Svf lp1, lp2;
            for (int i = 0; i < len; ++i)
            {
                float sum = 0.0f;
                for (int v = 0; v < 7; ++v)
                {
                    if ((i & 255) == 0) drift[v] = 0.995f * drift[v] + 0.005f * rng.nextBi();
                    const float cents = ((float) v - 3.0f) * 4.0f + drift[v] * 20.0f;
                    sum += s[v].next (c3 * semitonesToRatio (cents * 0.01f) / SR);
                }
                const float t = (float) i / SR;
                const float swell = std::min (1.0f, t / 1.5f) * (0.85f + 0.15f * std::sin (kTwoPi * 0.3f * t));
                d[(size_t) i] = lp2.lp (lp1.lp (sum * 0.15f, 3200.0f, 0.6f), 5000.0f, 0.7f) * swell;
            }
            break;
        }
        case 3: // Wind
        {
            src->rootNote = 60.0f;
            Svf bp1, bp2, lp;
            float c = 800.0f, target = 800.0f;
            for (int i = 0; i < len; ++i)
            {
                if ((i & 4095) == 0) target = 300.0f * std::pow (8.0f, rng.next01());
                c += (target - c) * 0.0002f;
                const float n = rng.nextBi();
                d[(size_t) i] = bp1.bp (n, c, 4.0f) * 0.8f + bp2.bp (n, c * 2.3f, 6.0f) * 0.3f + lp.lp (n, 180.0f, 0.7f) * 0.5f;
            }
            break;
        }
        case 4: // Rain
        {
            src->rootNote = 60.0f;
            Svf bed;
            for (int i = 0; i < len; ++i) d[(size_t) i] = 0.05f * bed.lp (rng.nextBi(), 2500.0f, 0.7f);
            const int drops = (int) (8.0f * 40.0f);
            for (int n = 0; n < drops; ++n)
            {
                const int start = (int) (rng.next01() * (float) (len - 4000));
                const float fq = 1500.0f * std::pow (3.5f, rng.next01());
                const float decay = 0.005f + 0.02f * rng.next01();
                const float amp = 0.2f + 0.8f * rng.next01();
                double ph = 0.0;
                for (int k = 0; k < (int) (decay * 6.0f * SR) && start + k < len; ++k)
                {
                    const float tt = (float) k / SR;
                    ph += (fq * (1.0f + tt * 8.0f)) / SR;
                    d[(size_t) (start + k)] += amp * std::exp (-tt / decay) * sn (ph) * 0.5f;
                }
            }
            break;
        }
        case 5: // Pluck Run (Karplus-Strong)
        {
            const float period = SR / c3;
            std::vector<float> line ((size_t) period + 4, 0.0f);
            const int n = (int) line.size();
            float frac = period - std::floor (period);
            int w = 0;
            float last = 0.0f;
            float damp = 0.996f, bright = 0.5f;
            for (int i = 0; i < len; ++i)
            {
                if (i % (int) (SR * 0.25f) == 0)
                {
                    bright = 0.3f + 0.7f * rng.next01();
                    damp = 0.993f + 0.005f * rng.next01();
                    float lpn = 0.0f;
                    for (int k = 0; k < n; ++k) { lpn += bright * (rng.nextBi() - lpn); line[(size_t) k] += lpn * 0.8f; }
                }
                const int rd = (w - (int) std::floor (period) + n) % n;
                const int rd2 = (rd - 1 + n) % n;
                const float y = line[(size_t) rd] * (1.0f - frac) + line[(size_t) rd2] * frac;
                const float filt = damp * 0.5f * (y + last);
                last = y;
                line[(size_t) w] = filt;
                w = (w + 1) % n;
                d[(size_t) i] = y;
            }
            break;
        }
        case 6: // Metal (FM hits)
        {
            for (float t0 = 0.0f; t0 < 7.5f; t0 += 1.0f)
            {
                const int start = (int) (t0 * SR);
                double pc = 0.0, pm = 0.0;
                for (int k = 0; k < (int) (SR * 1.5f) && start + k < len; ++k)
                {
                    const float tt = (float) k / SR;
                    const float idx = 0.5f + 5.5f * std::exp (-tt * 3.0f);
                    pm += c3 * 1.4142f / SR;
                    pc += c3 / SR;
                    d[(size_t) (start + k)] += std::exp (-tt * 2.2f) * sn (pc + idx * sn (pm) * 0.159f);
                }
            }
            break;
        }
        case 7: // Vox Chop
        {
            struct V { float f1, f2, f3; };
            const V vowels[5] = { { 730, 1090, 2440 }, { 570, 840, 2410 }, { 270, 2290, 3010 }, { 530, 1840, 2480 }, { 300, 870, 2240 } };
            float t = 0.05f;
            while (t < 7.6f)
            {
                const float dur = 0.18f + 0.17f * rng.next01();
                const V v = vowels[rng.nextU() % 5];
                const float glide = rng.nextBi() * 0.3f;
                const int start = (int) (t * SR), count = (int) (dur * SR);
                const int np = 50;
                for (int h = 1; h <= np; ++h)
                {
                    double ph = rng.next01();
                    for (int k = 0; k < count && start + k < len; ++k)
                    {
                        const float tt = (float) k / (float) count;
                        const float env = std::min (1.0f, tt * 12.0f) * std::min (1.0f, (1.0f - tt) * 6.0f);
                        const float f0 = c3 * semitonesToRatio (glide * (1.0f - std::min (1.0f, tt * 5.0f)));
                        const float fh = f0 * (float) h;
                        if (fh > 9000.0f) break;
                        ph += fh / SR;
                        d[(size_t) (start + k)] += env * formantEnv (fh, v.f1, v.f2, v.f3) / std::pow ((float) h, 0.7f) * 0.3f * sn (ph);
                    }
                }
                t += dur + 0.05f + 0.1f * rng.next01();
            }
            break;
        }
        case 8: // Warm Pad
        {
            BlepSaw s[6];
            const float mult[6] = { 0.5f, 1.0f, 1.0f, 1.0f, 2.0f, 2.0f };
            const float cents[6] = { 0.0f, -7.0f, 0.0f, 6.0f, -4.0f, 5.0f };
            for (auto& o : s) o.ph = rng.next01();
            Svf lp1, lp2;
            for (int i = 0; i < len; ++i)
            {
                float sum = 0.0f;
                for (int v = 0; v < 6; ++v) sum += s[v].next (c3 * mult[v] * semitonesToRatio (cents[v] * 0.01f) / SR);
                const float t = (float) i / SR;
                const float fc = 900.0f + 700.0f * (0.5f + 0.5f * std::sin (kTwoPi * 0.12f * t));
                d[(size_t) i] = lp2.lp (lp1.lp (sum * 0.15f, fc, 0.9f), fc * 1.5f, 0.6f) * std::min (1.0f, t / 0.8f);
            }
            break;
        }
        case 9: // Bells (root C4)
        {
            src->rootNote = 60.0f;
            const float f0 = c3 * 2.0f;
            const float ratios[7] = { 0.5f, 1.0f, 1.2f, 1.5f, 2.0f, 2.5f, 3.0f };
            const float decays[7] = { 4.0f, 2.5f, 1.8f, 1.5f, 1.2f, 0.8f, 0.6f };
            const float amps[7] = { 0.6f, 1.0f, 0.5f, 0.4f, 0.6f, 0.3f, 0.25f };
            for (float t0 = 0.0f; t0 < 7.0f; t0 += 1.6f)
                for (int p = 0; p < 7; ++p)
                {
                    const int start = (int) (t0 * SR);
                    double ph = rng.next01();
                    for (int k = 0; start + k < len; ++k)
                    {
                        const float tt = (float) k / SR;
                        const float env = std::exp (-tt / decays[p]);
                        if (env < 1.0e-4f) break;
                        ph += f0 * ratios[p] / SR;
                        d[(size_t) (start + k)] += amps[p] * env * sn (ph) * 0.4f;
                    }
                }
            break;
        }
        case 10: // Organ
        {
            const int harm[3] = { 1, 2, 3 };
            const float amps[3] = { 1.0f, 1.0f, 0.9f };
            len = (int) (SR * 6.0f);
            d.assign ((size_t) len, 0.0f);
            double ph[3] = { 0, 0, 0 };
            for (int i = 0; i < len; ++i)
            {
                const float t = (float) i / SR;
                const float vib = 1.0f + 0.003f * std::sin (kTwoPi * 6.5f * t);
                const float am = 0.82f + 0.18f * std::sin (kTwoPi * 6.5f * t + 1.0f);
                float s = 0.0f;
                for (int h = 0; h < 3; ++h) { ph[h] += c3 * harm[h] * vib / SR; s += amps[h] * sn (ph[h]); }
                d[(size_t) i] = s * am * 0.3f;
            }
            break;
        }
        case 11: // Noise Swarm
        default:
        {
            src->rootNote = 60.0f;
            const int grains = (int) (8.0f * 400.0f);
            for (int n = 0; n < grains; ++n)
            {
                const int start = (int) (rng.next01() * (float) (len - 6000));
                const float fq = 200.0f * std::pow (40.0f, rng.next01());
                const int dur = (int) ((0.02f + 0.06f * rng.next01()) * SR);
                const float amp = 0.05f + 0.1f * rng.next01();
                double ph = rng.next01();
                for (int k = 0; k < dur; ++k)
                {
                    const float w = 0.5f - 0.5f * std::cos (kTwoPi * (float) k / (float) dur);
                    ph += fq / SR;
                    d[(size_t) (start + k)] += amp * w * sn (ph);
                }
            }
            break;
        }
    }

    normalise (d);
    for (int i = 0; i < 4; ++i) d.push_back (d[(size_t) i]);
    return src;
}

static void findSlices (GrainSource& src, const juce::StringPairArray& info)
{
    const int len = (int) src.data.size();
    for (int i = 0, n = std::min (128, info["NumCuePoints"].getIntValue()); i < n; ++i)
    {
        const int at = info["Cue" + juce::String (i) + "Offset"].getIntValue();
        if (at >= 0 && at < len) src.slices.push_back (at);
    }
    if (! src.slices.empty()) return;

    // no cue points: a new slice starts where the level jumps
    const int hop = std::max (32, (int) (src.sampleRate * 0.01f)), hops = len / hop;
    std::vector<float> level ((size_t) hops, 0.0f);
    float top = 0.0f;
    for (int h = 0; h < hops; ++h)
    {
        float e = 0.0f;
        for (int i = 0; i < hop; ++i) { const float v = src.data[(size_t) (h * hop + i)]; e += v * v; }
        level[(size_t) h] = std::sqrt (e / (float) hop);
        top = std::max (top, level[(size_t) h]);
    }
    src.slices.push_back (0);
    for (int h = 6; h < hops && src.slices.size() < 128; ++h)
    {
        float before = 0.0f;
        for (int k = 1; k <= 6; ++k) before += level[(size_t) (h - k)] / 6.0f;
        if (level[(size_t) h] > 2.2f * before + 0.03f * top && h * hop - src.slices.back() > (int) (src.sampleRate * 0.09f))
            src.slices.push_back (std::max (0, h * hop - hop / 2));
    }
}

static std::unique_ptr<GrainSource> readAudio (const juce::File& file, juce::String& error, juce::int64 from = 0, juce::int64 most = 0)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr || ! std::isfinite (reader->sampleRate) || reader->sampleRate < 4000
        || reader->sampleRate > 384000 || reader->numChannels == 0 || reader->numChannels > 32)
    {
        error = "Unsupported or unreadable audio file";
        return {};
    }

    const auto maxLen = (juce::int64) (reader->sampleRate * 60.0);
    from = juce::jlimit ((juce::int64) 0, std::max ((juce::int64) 0, reader->lengthInSamples - 64), from);
    const int len = (int) std::min (reader->lengthInSamples - from, most > 0 ? std::min (most, maxLen) : maxLen);
    if (len < 64) { error = "File is too short"; return {}; }

    juce::AudioBuffer<float> buf ((int) reader->numChannels, len);
    if (! reader->read (&buf, 0, len, from, true, true))
    {
        error = "Could not read the sample. Try another audio file.";
        return {};
    }

    auto src = std::make_unique<GrainSource>();
    src->name = file.getFileNameWithoutExtension();
    src->sampleRate = (float) reader->sampleRate;
    src->rootNote = 60.0f;
    src->data.assign ((size_t) len, 0.0f);
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
    {
        const float* r = buf.getReadPointer (ch);
        for (int i = 0; i < len; ++i) src->data[(size_t) i] += r[i] / (float) buf.getNumChannels();
    }
    float peak = 0.0f;
    for (float v : src->data) peak = std::max (peak, std::abs (v));
    if (buf.getNumChannels() >= 2)
    {
        const float* l = buf.getReadPointer (0);
        const float* r = buf.getReadPointer (1);
        float wide = 0.0f;
        src->side.resize ((size_t) len + 4);
        for (int i = 0; i < len; ++i) wide = std::max (wide, std::abs (src->side[(size_t) i] = 0.5f * (l[i] - r[i])));
        for (int i = 0; i < 4; ++i) src->side[(size_t) (len + i)] = src->side[(size_t) i];
        if (wide < 1.0e-5f) src->side.clear();
    }
    if (peak > 1.0e-6f)
    {
        src->gain = peak / 0.95f;
        for (auto& v : src->side) v *= 0.95f / peak;
    }
    normalise (src->data, 0.95f);
    if (most == 0) findSlices (*src, reader->metadataValues);
    for (int i = 0; i < 4; ++i) src->data.push_back (src->data[(size_t) i]);
    return src;
}

/** Reads the parts of an .sfz file that place recordings on the keyboard: files, key and velocity ranges, tuning, level, and loops. */
static std::unique_ptr<GrainSource> readInstrument (const juce::File& file, juce::String& error)
{
    juce::StringPairArray global, group;
    std::vector<juce::StringPairArray> regions;
    juce::String folder;
    int where = 0;   // 0 global, 1 group, 2 region, 3 anything else
    for (auto line : juce::StringArray::fromLines (file.loadFileAsString()))
    {
        line = line.upToFirstOccurrenceOf ("//", false, false);
        int pos = 0;
        while (pos < line.length())
        {
            if (juce::CharacterFunctions::isWhitespace (line[pos])) { ++pos; continue; }
            if (line[pos] == '<')
            {
                const int end = line.indexOfChar (pos, '>');
                if (end < 0) break;
                const auto tag = line.substring (pos + 1, end).trim().toLowerCase();
                if (tag == "global") { where = 0; global.clear(); group.clear(); }
                else if (tag == "group" || tag == "master") { where = 1; group.clear(); }
                else if (tag == "region") { where = 2; auto all = global; all.addArray (group); regions.push_back (all); }
                else where = 3;
                pos = end + 1;
                continue;
            }
            const int eq = line.indexOfChar (pos, '=');
            if (eq < 0) break;
            int end = line.length();
            if (const int next = line.indexOfChar (eq + 1, '='); next > 0)
            {
                int w = next - 1;
                while (w > eq && (juce::CharacterFunctions::isLetterOrDigit (line[w]) || line[w] == '_')) --w;
                if (juce::CharacterFunctions::isWhitespace (line[w])) end = w;
            }
            if (const int tag = line.indexOfChar (eq + 1, '<'); tag > 0) end = std::min (end, tag);
            const auto key = line.substring (pos, eq).trim().toLowerCase(), value = line.substring (eq + 1, end).trim();
            if (key == "default_path") folder = value.replaceCharacter ('\\', '/');
            else if (where == 0) global.set (key, value);
            else if (where == 1) group.set (key, value);
            else if (where == 2) regions.back().set (key, value);
            pos = end;
        }
    }

    auto number = [] (const juce::StringPairArray& r, const char* key, float fallback)
    {
        const auto v = r[key];
        if (v.isEmpty()) return fallback;
        if (! juce::CharacterFunctions::isLetter (v[0])) return v.getFloatValue();
        static constexpr int step[7] = { 9, 11, 0, 2, 4, 5, 7 };   // a to g
        const int letter = (int) juce::CharacterFunctions::toLowerCase (v[0]) - 'a';
        if (letter < 0 || letter > 6) return fallback;
        const int sharp = v[1] == '#' ? 1 : v[1] == 'b' ? -1 : 0;
        return (float) (step[letter] + sharp + 12 * (v.substring (sharp != 0 ? 2 : 1).getIntValue() + 1));
    };
    struct Part { GrainSource::Zone zone; juce::File file; juce::int64 from = 0, length = 0; float root = 60.0f; double loopA = 0.0, loopB = 0.0, fade = 0.0; };
    std::vector<Part> parts;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    for (auto& r : regions)
    {
        const auto name = r["sample"].replaceCharacter ('\\', '/');
        if (name.isEmpty() || name.startsWithChar ('*') || parts.size() >= 512) continue;
        Part p;
        const auto base = file.getParentDirectory();
        p.file = juce::File::isAbsolutePath (name) ? juce::File (name) : base.getChildFile (folder + name);
        if (! p.file.existsAsFile()) p.file = base.getChildFile (folder + "/" + name);
        if (! p.file.existsAsFile()) p.file = base.getChildFile (name);
        std::unique_ptr<juce::AudioFormatReader> reader (p.file.existsAsFile() ? fm.createReaderFor (p.file) : nullptr);
        if (reader == nullptr || reader->lengthInSamples < 64) continue;
        const float key = number (r, "key", -1.0f);
        p.zone.loKey = (int) number (r, "lokey", key >= 0.0f ? key : 0.0f);
        p.zone.hiKey = (int) number (r, "hikey", key >= 0.0f ? key : 127.0f);
        p.zone.loVel = (int) number (r, "lovel", 0.0f);
        p.zone.hiVel = (int) number (r, "hivel", 127.0f);
        p.zone.gain = juce::Decibels::decibelsToGain (juce::jlimit (-60.0f, 24.0f, number (r, "volume", 0.0f)));
        p.zone.velTrack = juce::jlimit (0.0f, 1.0f, 0.01f * number (r, "amp_veltrack", 100.0f));
        p.root = number (r, "pitch_keycenter", key >= 0.0f ? key : 60.0f) - number (r, "transpose", 0.0f) - 0.01f * number (r, "tune", 0.0f);
        p.from = juce::jlimit ((juce::int64) 0, reader->lengthInSamples - 64, (juce::int64) number (r, "offset", 0.0f));
        const auto end = std::min (reader->lengthInSamples, (juce::int64) number (r, "end", (float) reader->lengthInSamples) + 1);
        p.length = std::max ((juce::int64) 64, end - p.from);
        if (r["loop_mode"].startsWith ("loop"))
        {
            p.loopA = (double) number (r, "loop_start", 0.0f) - (double) p.from;
            p.loopB = (double) number (r, "loop_end", (float) end) - (double) p.from;
            p.fade = number (r, "loop_crossfade", 0.0f) * reader->sampleRate;
        }
        parts.push_back (std::move (p));
    }
    if (parts.empty()) { error = "None of the samples of this instrument were found"; return {}; }

    // a large instrument keeps two velocity layers, then the first seconds of each recording
    constexpr juce::int64 budget = 14'000'000;
    auto total = [&parts] { juce::int64 t = 0; for (auto& p : parts) t += p.length; return t; };
    if (total() > budget)
    {
        std::vector<char> used (parts.size(), 0);
        for (int vel : { 100, 45 })
            for (int note = 0; note < 128; ++note)
                for (size_t i = 0; i < parts.size(); ++i)
                    if (const auto& z = parts[i].zone; note >= z.loKey && note <= z.hiKey && vel >= z.loVel && vel <= z.hiVel) { used[i] = 1; break; }
        std::vector<Part> kept;
        for (size_t i = 0; i < parts.size(); ++i) if (used[i]) kept.push_back (std::move (parts[i]));
        if (! kept.empty()) parts = std::move (kept);
    }
    const juce::int64 most = total() > budget ? std::max ((juce::int64) 90'000, budget / (juce::int64) parts.size()) : std::numeric_limits<int>::max();

    std::atomic<size_t> next { 0 };
    auto work = [&parts, &next, most]
    {
        for (size_t i = next++; i < parts.size(); i = next++)
        {
            auto& p = parts[i];
            const auto length = p.loopB > p.loopA ? p.length : std::min (p.length, most);
            juce::String ignored;
            auto s = readAudio (p.file, ignored, p.from, length);
            if (s == nullptr) continue;
            if (length < p.length)
                for (int k = 0, n = std::min (s->length(), 9000); k < n; ++k)
                {
                    const float g = (float) k / (float) n;
                    s->data[(size_t) (s->length() - 1 - k)] *= g;
                    if (! s->side.empty()) s->side[(size_t) (s->length() - 1 - k)] *= g;
                }
            s->rootNote = p.root;
            const double last = std::max (1, s->length() - 1);
            if (p.loopB > p.loopA)
            {
                p.zone.loopStart = (float) juce::jlimit (0.0, 1.0, p.loopA / last);
                p.zone.loopEnd = (float) juce::jlimit (0.0, 1.0, p.loopB / last);
                p.zone.loopFade = (float) juce::jlimit (0.0, 1.0, p.fade / (p.loopB - p.loopA));
            }
            p.zone.source = std::move (s);
        }
    };
    std::vector<std::thread> helpers;
    for (int i = 0; i < 3 && parts.size() > 3; ++i) helpers.emplace_back (work);
    work();
    for (auto& h : helpers) h.join();

    auto out = std::make_unique<GrainSource>();
    const GrainSource* middle = nullptr;
    float distance = 1.0e9f;
    for (auto& p : parts)
    {
        if (p.zone.source == nullptr) continue;
        if (const float d = std::abs (p.root - 60.0f); d < distance) { distance = d; middle = p.zone.source.get(); }
        out->zones.push_back (std::move (p.zone));
    }
    if (middle == nullptr) { error = "Could not read the samples of this instrument"; return {}; }
    out->data = middle->data;   // shown on the display
    out->sampleRate = middle->sampleRate;
    out->rootNote = middle->rootNote;
    out->gain = middle->gain;
    out->name = file.getFileNameWithoutExtension();
    return out;
}

std::unique_ptr<GrainSource> GrainSourceBank::loadFile (const juce::File& file, juce::String& error)
{
    return file.hasFileExtension ("sfz") ? readInstrument (file, error) : readAudio (file, error);
}

} // namespace planets
