#include "Wavetables.h"
#include "../planets/PlanetCatalog.h"
#include <BinaryData.h>
#include <juce_graphics/juce_graphics.h>

namespace planets
{
using cd = std::complex<double>;
static constexpr double kPiD = 3.14159265358979323846;

void fftInPlace (std::vector<cd>& a, bool inverse)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = 2.0 * kPiD / (double) len * (inverse ? 1.0 : -1.0);
        const cd wlen (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            cd w (1.0, 0.0);
            for (size_t j = 0; j < len / 2; ++j)
            {
                const cd u = a[i + j];
                const cd v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

// ------------------------------------------------------------------------------------------
/** What reading with the cubic curve leaves of a harmonic, for f = harmonic / table size (0 to 0.5, 512 steps). */
static const std::array<float, 513>& cubicResponse()
{
    static const std::array<float, 513> table = []
    {
        std::array<float, 513> r {};
        for (int k = 0; k <= 512; ++k)
        {
            const double w = 6.283185307179586 * k / 1024.0;
            double sum = 0.0;
            const int n = 800;
            for (int i = 0; i < n; ++i)
            {
                const double x = 2.0 * (i + 0.5) / n;
                const double y = x < 1.0 ? 1.0 + x * x * (1.5 * x - 2.5) : 2.0 + x * (-4.0 + x * (2.5 - 0.5 * x));
                sum += y * std::cos (w * x);
            }
            r[(size_t) k] = (float) (2.0 * sum * 2.0 / n);
        }
        return r;
    }();
    return table;
}

void Wavetable::buildFromSpectra (const std::vector<std::vector<cd>>& frames, bool normalisePerFrame, bool keepLevels)
{
    numFrames = (int) frames.size();
    for (int L = 0; L < kNumLevels; ++L)
        data[(size_t) L].assign ((size_t) numFrames * (size_t) (sizeForLevel (L) + 1), 0.0f);
    for (int L = 0; L < kFineLevels; ++L)
        fine[(size_t) L].assign ((size_t) numFrames * (size_t) (fineSize (L) + 3), 0.0f);

    std::vector<double> peaks ((size_t) numFrames, 1.0);
    std::vector<cd> buf;

    for (int f = 0; f < numFrames; ++f)
    {
        const auto& c = frames[(size_t) f];
        // Fit a log-frequency slope and four broad, ordered resonances once per frame.
        // Retain the fine structure separately so a moving peak need not fade out.
        if (f == 0) source.frames.resize ((size_t) numFrames);
        auto& frame = source.frames[(size_t) f];
        auto& code = frame.latent;
        frame = SpecFrame {};
        code.c1 = -0.68f;
        code.c0 = kSilentLog;
        for (int j = 0; j < kSpecPartials; ++j)
        {
            const float a = j + 1 < (int) c.size() ? (float) std::abs (c[(size_t) j + 1]) : 0;
            frame.ratio[j] = (float) (j + 1);
            frame.logAmp[j] = std::log (std::max (1.12535e-7f, a));
            frame.energy += a * a;
            code.c0 = std::max (code.c0, frame.logAmp[j] - code.c1 * std::log2 (frame.ratio[j]) - 2.2f);
        }
        for (int j = 0; j < kSpecPartials; ++j)
        {
            const float u = std::log2 (frame.ratio[j]);
            const int band = std::min (3, (int) (u / 1.5f));
            const float excess = frame.logAmp[j] - code.c0 - code.c1 * u;
            if (excess > code.pg[band])
            {
                code.pg[band] = excess;
                code.pu[band] = u;
                code.pw[band] = 0.38f;
            }
        }
        for (int j = 0; j < kSpecPartials; ++j)
            frame.resid[j] = frame.logAmp[j] - code.eval (std::log2 (frame.ratio[j]));
        for (int L = 0; L < kNumLevels; ++L)
        {
            const int n = sizeForLevel (L);
            const int maxH = std::min ({ 1024 >> L, n / 2 - 1, (int) c.size() - 1 });
            buf.assign ((size_t) n, cd (0.0, 0.0));
            for (int h = 1; h <= maxH; ++h)
                buf[(size_t) h] = c[(size_t) h];
            if (keepLevels) buf[0] = c[0];
            fftInPlace (buf, true);
            float* dst = data[(size_t) L].data() + (size_t) f * (size_t) (n + 1);
            for (int i = 0; i < n; ++i) dst[i] = (float) buf[(size_t) i].real();
            dst[n] = dst[0];

            if (L == 0)
            {
                double pk = 0.0;
                for (int i = 0; i < n; ++i) pk = std::max (pk, (double) std::abs (dst[i]));
                peaks[(size_t) f] = pk > 1.0e-9 ? pk : 1.0;
            }
        }
        for (int L = 0; L < kFineLevels; ++L)
        {
            const int n = fineSize (L), maxH = std::min ({ fineHarmonics (L), n / 2 - 1, (int) c.size() - 1 });
            const auto& kept = cubicResponse();
            buf.assign ((size_t) n, cd (0.0, 0.0));
            for (int h = 1; h <= maxH; ++h)
                buf[(size_t) h] = c[(size_t) h] / (double) kept[(size_t) std::min (512, (int) std::lround (1024.0 * h / n))];
            if (keepLevels) buf[0] = c[0];
            fftInPlace (buf, true);
            float* dst = fine[(size_t) L].data() + (size_t) f * (size_t) (n + 3) + 1;
            for (int i = -1; i < n + 2; ++i) dst[i] = (float) buf[(size_t) ((i + n) & (n - 1))].real();
        }
    }

    double globalPeak = 0.0;
    for (auto p : peaks) globalPeak = std::max (globalPeak, p);

    for (int f = 0; f < numFrames; ++f)
    {
        const float g = keepLevels ? 1.0f : (float) (1.0 / (normalisePerFrame ? peaks[(size_t) f] : globalPeak));
        for (int L = 0; L < kNumLevels; ++L)
        {
            const int n = sizeForLevel (L);
            float* dst = data[(size_t) L].data() + (size_t) f * (size_t) (n + 1);
            for (int i = 0; i <= n; ++i) dst[i] *= g;
        }
        for (int L = 0; L < kFineLevels; ++L)
        {
            const int n = fineSize (L) + 3;
            float* dst = fine[(size_t) L].data() + (size_t) f * (size_t) n;
            for (int i = 0; i < n; ++i) dst[i] *= g;
        }
    }
}

void Wavetable::buildFromTimeDomain (const std::vector<std::vector<double>>& frames, bool normalisePerFrame, bool keepLevels, bool keepOffset)
{
    std::vector<std::vector<cd>> spectra;
    spectra.reserve (frames.size());
    std::vector<cd> buf;
    for (const auto& fr : frames)
    {
        const size_t n = fr.size();
        buf.assign (n, cd (0.0, 0.0));
        for (size_t i = 0; i < n; ++i) buf[i] = cd (fr[i], 0.0);
        fftInPlace (buf, false);
        std::vector<cd> c ((size_t) kMaxHarm + 1, cd (0.0, 0.0));
        const int maxH = std::min ((int) n / 2 - 1, kMaxHarm);
        for (int h = 1; h <= maxH; ++h)
            c[(size_t) h] = buf[(size_t) h] * (2.0 / (double) n);
        if (keepOffset) c[0] = buf[0] / (double) n;      // an off-centre wave can strike a filter by itself
        spectra.push_back (std::move (c));
    }
    buildFromSpectra (spectra, normalisePerFrame, keepLevels);
}

// ------------------------------------------------------------------------------------------
// Height maps
// ------------------------------------------------------------------------------------------
HeightMap loadPlanetHeightMap (int planetIndex)
{
    HeightMap hm;
    const auto& info = planetInfo (planetIndex);
    const juce::String resName = juce::String (info.id) + "_height_png";
    int size = 0;
    const char* data = BinaryData::getNamedResource (resName.toRawUTF8(), size);

    if (data != nullptr && size > 0)
    {
        auto img = juce::ImageFileFormat::loadFrom (data, (size_t) size);
        if (img.isValid())
        {
            hm.width = img.getWidth();
            hm.height = img.getHeight();
            hm.h.resize ((size_t) (hm.width * hm.height));
            const juce::Image::BitmapData bd (img, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < hm.height; ++y)
                for (int x = 0; x < hm.width; ++x)
                    hm.h[(size_t) (y * hm.width + x)] = bd.getPixelColour (x, y).getBrightness();
            return hm;
        }
    }

    // Fallback: deterministic fractal noise, so the engine works even without resources.
    hm.width = 512; hm.height = 256;
    hm.h.resize ((size_t) (hm.width * hm.height));
    Rng rng ((uint32_t) (planetIndex * 7919 + 17));
    std::vector<float> row ((size_t) hm.width);
    for (int y = 0; y < hm.height; ++y)
    {
        float v = 0.5f;
        for (int x = 0; x < hm.width; ++x)
        {
            v += rng.nextBi() * 0.05f;
            v = clampf (v, 0.0f, 1.0f);
            hm.h[(size_t) (y * hm.width + x)] = v;
        }
    }
    return hm;
}

// ------------------------------------------------------------------------------------------
// Table library
// ------------------------------------------------------------------------------------------
static const char* const kBuiltInNames[] = {
    "Basic Shapes", "Analog Saw", "Pulse Width", "Sync Sweep", "Soft Square", "Tri Fold", "Saw Stack", "Warm Square",
    "FM Sweep", "FM Bell", "FM Growl", "Harmonic Series", "Harmonic Sweep", "Organ Drawbars", "Vowels", "Choir",
    "Glass", "Metallic", "Digital Grit", "Resonant Sweep", "Phase Dist", "Chebyshev", "Spectral Comb", "Pluck Decay",
    "Brass", "Strings", "Noise Spectra", "Sine Clusters", "Hollow", "Bitwave", "Reed", "Formant Saw"
};

int WavetableBank::numBuiltIn() { return (int) (sizeof (kBuiltInNames) / sizeof (kBuiltInNames[0])); }

const juce::StringArray& WavetableBank::tableNames()
{
    static const juce::StringArray names = []
    {
        juce::StringArray n;
        for (auto* s : kBuiltInNames) n.add (s);
        for (int i = 0; i < kNumPlanets; ++i) n.add (juce::String ("Planet: ") + planetInfo (i).name);
        for (int i = 1; i <= 8; ++i) n.add ("User " + juce::String (i));
        return n;
    }();
    return names;
}

WavetableBank::WavetableBank()
    : tables ((size_t) tableNames().size()),
      owned ((size_t) tableNames().size()),
      requested ((size_t) tableNames().size())
{
    for (auto& t : tables) t.store (nullptr);
    for (auto& r : requested) r.store (false);
    worker = std::thread ([this] { workerLoop(); });
}

WavetableBank::~WavetableBank()
{
    quit = true;
    {
        std::lock_guard<std::mutex> lk (queueMutex);
        pending = true;
    }
    queueCv.notify_all();
    if (worker.joinable()) worker.join();
}

void WavetableBank::request (int index) noexcept
{
    if (! requested[(size_t) index].exchange (true))
    {
        pending.store (true);
        queueCv.notify_one();   // notify without the lock: safe, and never blocks the audio thread
    }
}

const Wavetable* WavetableBank::ensure (int index)
{
    index = juce::jlimit (0, size() - 1, index);
    if (index >= firstUser()) return nullptr;
    if (auto* t = tables[(size_t) index].load (std::memory_order_acquire))
        return t;

    std::lock_guard<std::mutex> lk (buildMutex);
    if (auto* t = tables[(size_t) index].load (std::memory_order_acquire))
        return t;

    owned[(size_t) index] = build (index);
    tables[(size_t) index].store (owned[(size_t) index].get(), std::memory_order_release);
    return owned[(size_t) index].get();
}

void WavetableBank::workerLoop()
{
    while (! quit.load())
    {
        {
            std::unique_lock<std::mutex> lk (queueMutex);
            queueCv.wait_for (lk, std::chrono::milliseconds (50), [this] { return pending.load() || quit.load(); });
            pending = false;
        }
        if (quit.load()) break;

        for (int i = 0; i < size(); ++i)
            if (requested[(size_t) i].load() && tables[(size_t) i].load() == nullptr)
                ensure (i);
    }
}

// --- generator helpers ---------------------------------------------------------------------
namespace
{
    constexpr int H = Wavetable::kMaxHarm;
    constexpr int N = Wavetable::kBaseSize;

    inline cd sineCoef (double amp, double phase) { return cd (amp * std::sin (phase), -amp * std::cos (phase)); }

    template <typename Fn>
    std::vector<std::vector<cd>> spectral (int frames, Fn&& fn)
    {
        std::vector<std::vector<cd>> out ((size_t) frames, std::vector<cd> ((size_t) H + 1, cd (0, 0)));
        for (int f = 0; f < frames; ++f)
            fn (f, frames > 1 ? (double) f / (double) (frames - 1) : 0.0, out[(size_t) f]);
        return out;
    }

    template <typename Fn>
    std::vector<std::vector<double>> temporal (int frames, Fn&& fn)
    {
        std::vector<std::vector<double>> out ((size_t) frames, std::vector<double> ((size_t) N, 0.0));
        for (int f = 0; f < frames; ++f)
        {
            const double x = frames > 1 ? (double) f / (double) (frames - 1) : 0.0;
            auto& s = out[(size_t) f];
            for (int i = 0; i < N; ++i) s[(size_t) i] = fn (f, x, (double) i / (double) N);
        }
        return out;
    }

    inline double frac (double v) { return v - std::floor (v); }
    inline double saw (double t)  { return 1.0 - 2.0 * frac (t); }
    inline double lorentz (double f, double centre, double bw) { const double d = (f - centre) / (bw * 0.5); return 1.0 / std::sqrt (1.0 + d * d); }

    struct Vowel { double f1, f2, f3; };

    Vowel lerpVowel (const Vowel* v, int count, double x)
    {
        const double p = x * (count - 1);
        const int i = std::min ((int) p, count - 2);
        const double t = p - i;
        return { v[i].f1 + (v[i + 1].f1 - v[i].f1) * t, v[i].f2 + (v[i + 1].f2 - v[i].f2) * t, v[i].f3 + (v[i + 1].f3 - v[i].f3) * t };
    }

    double hash01 (uint32_t a)
    {
        a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; a ^= a >> 16;
        return (double) (a & 0xFFFFFF) / 16777216.0;
    }
}

std::unique_ptr<Wavetable> WavetableBank::build (int index) const
{
    auto wt = std::make_unique<Wavetable>();
    wt->name = tableNames()[index];

    const double pi = kPiD;

    if (index >= numBuiltIn())
    {
        // Planet terrain scan: each frame is one latitude ring of the world's height map.
        const int planet = index - numBuiltIn();
        const HeightMap hm = loadPlanetHeightMap (planet);
        const int frames = 64;
        const int w = hm.width;
        std::vector<std::vector<cd>> spectra;
        std::vector<cd> buf;
        int fftSize = 1;
        while (fftSize < w) fftSize <<= 1;

        for (int f = 0; f < frames; ++f)
        {
            const double lat = 0.08 + 0.84 * (double) f / (double) (frames - 1);
            const int y = juce::jlimit (1, hm.height - 2, (int) std::round (lat * (hm.height - 1)));
            buf.assign ((size_t) fftSize, cd (0, 0));
            double mean = 0.0;
            std::vector<double> row ((size_t) fftSize, 0.0);
            for (int i = 0; i < fftSize; ++i)
            {
                // resample the ring to the FFT size (nearest-neighbour; rings are already band-limited)
                const int x = (int) ((double) i * w / fftSize);
                const double v = 0.25 * hm.at (x, y - 1) + 0.5 * hm.at (x, y) + 0.25 * hm.at (x, y + 1);
                row[(size_t) i] = v;
                mean += v;
            }
            mean /= fftSize;
            for (int i = 0; i < fftSize; ++i) buf[(size_t) i] = cd (row[(size_t) i] - mean, 0.0);
            fftInPlace (buf, false);

            std::vector<cd> c ((size_t) H + 1, cd (0, 0));
            const int maxH = std::min (fftSize / 2 - 1, H);
            for (int h = 1; h <= maxH; ++h)
            {
                // gentle presence lift so terrain spectra (roughly 1/h) read like rich analog shapes
                const double lift = std::pow ((double) h, 0.25);
                c[(size_t) h] = buf[(size_t) h] * (2.0 / fftSize) * lift;
            }
            spectra.push_back (std::move (c));
        }
        wt->buildFromSpectra (spectra, true);
        return wt;
    }

    switch (index)
    {
        case 0: // Basic Shapes: sine, triangle, saw, square
            wt->buildFromSpectra (spectral (4, [&] (int f, double, std::vector<cd>& c)
            {
                for (int h = 1; h <= H; ++h)
                {
                    double a = 0.0;
                    if (f == 0) a = h == 1 ? 1.0 : 0.0;
                    else if (f == 1) a = (h % 2) ? 8.0 / (pi * pi * h * h) * ((h % 4 == 1) ? 1.0 : -1.0) : 0.0;
                    else if (f == 2) a = 2.0 / (pi * h);
                    else a = (h % 2) ? 4.0 / (pi * h) : 0.0;
                    c[(size_t) h] = sineCoef (a, 0.0);
                }
            }), true);
            break;

        case 1: // Analog Saw: capacitor-bent ramps
            wt->buildFromTimeDomain (temporal (16, [] (int, double x, double t)
            {
                const double a = x * 4.0;
                if (a < 1.0e-3) return 1.0 - 2.0 * t;
                return 1.0 - 2.0 * (1.0 - std::exp (-a * t)) / (1.0 - std::exp (-a));
            }), true);
            break;

        case 2: // Pulse Width
            wt->buildFromTimeDomain (temporal (32, [] (int, double x, double t)
            {
                const double d = 0.5 - 0.47 * x;
                return t < d ? 1.0 : -1.0;
            }), true);
            break;

        case 3: // Sync Sweep
            wt->buildFromTimeDomain (temporal (32, [] (int, double x, double t)
            {
                const double r = 1.0 + 7.0 * std::pow (x, 1.2);
                return saw (r * t);
            }), true);
            break;

        case 4: // Soft Square
            wt->buildFromTimeDomain (temporal (16, [&] (int, double x, double t)
            {
                const double k = 1.0 + 30.0 * x * x;
                return std::tanh (k * std::sin (2.0 * pi * t)) / std::tanh (k);
            }), true);
            break;

        case 5: // Tri Fold
            wt->buildFromTimeDomain (temporal (32, [&] (int, double x, double t)
            {
                const double tri = 4.0 * std::abs (frac (t + 0.25) - 0.5) - 1.0;
                const double g = 1.0 + 7.0 * x;
                return std::sin (pi * 0.5 * g * tri);
            }), true);
            break;

        case 6: // Saw Stack
            wt->buildFromSpectra (spectral (16, [&] (int, double x, std::vector<cd>& c)
            {
                const double w[4] = { 1.0, x, x * x, x * x * x };
                for (int r = 1; r <= 4; ++r)
                    for (int m = 1; r * m <= H; ++m)
                        c[(size_t) (r * m)] += sineCoef (w[r - 1] * 2.0 / (pi * m), 0.7 * r);
            }), true);
            break;

        case 7: // Warm Square
            wt->buildFromSpectra (spectral (16, [&] (int, double x, std::vector<cd>& c)
            {
                for (int h = 1; h <= H; ++h)
                {
                    const double odd = (h % 2) ? 4.0 / (pi * h) * std::exp (-h * 0.05 * x) : 0.0;
                    const double even = (h % 2) ? 0.0 : 0.12 * x / h * std::exp (-h * 0.03);
                    c[(size_t) h] = sineCoef (odd + even, 0.0);
                }
            }), true);
            break;

        case 8: // FM Sweep
            wt->buildFromTimeDomain (temporal (64, [&] (int, double x, double t)
            {
                const double I = 10.0 * std::pow (x, 1.5);
                return std::sin (2.0 * pi * t + I * std::sin (2.0 * pi * t));
            }), true);
            break;

        case 9: // FM Bell
            wt->buildFromTimeDomain (temporal (32, [&] (int, double x, double t)
            {
                const double I = 6.0 * x;
                return std::sin (2.0 * pi * t + I * 0.6 * std::sin (2.0 * pi * 3.0 * t) + I * 0.4 * std::sin (2.0 * pi * 7.0 * t));
            }), true);
            break;

        case 10: // FM Growl: feedback FM
        {
            std::vector<std::vector<double>> fr (32, std::vector<double> ((size_t) N));
            for (int f = 0; f < 32; ++f)
            {
                const double beta = 1.7 * f / 31.0;
                double y = 0.0;
                for (int pass = 0; pass < 3; ++pass)
                    for (int i = 0; i < N; ++i)
                    {
                        const double ph = 2.0 * pi * (double) i / N;
                        // average of two previous outputs tames the feedback ringing
                        const double ny = std::sin (ph + beta * y);
                        y = 0.5 * (y + ny);
                        fr[(size_t) f][(size_t) i] = ny;
                    }
            }
            wt->buildFromTimeDomain (fr, true);
            break;
        }

        case 11: // Harmonic Series
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                const int n = 1 + (int) std::round (x * 63.0);
                for (int h = 1; h <= n; ++h) c[(size_t) h] = sineCoef (1.0 / std::sqrt ((double) h), 0.0);
            }), true);
            break;

        case 12: // Harmonic Sweep
            wt->buildFromSpectra (spectral (64, [&] (int, double x, std::vector<cd>& c)
            {
                const double centre = 1.0 + x * 40.0;
                c[1] += sineCoef (0.5, 0.0);
                for (int h = 1; h <= 64; ++h)
                {
                    const double d = (h - centre) / 1.6;
                    c[(size_t) h] += sineCoef (std::exp (-0.5 * d * d), 0.0);
                }
            }), true);
            break;

        case 13: // Organ Drawbars
        {
            static const char* regs[16] = { "008000000", "008800000", "808000000", "868000000", "888000000", "888400000",
                                            "886400000", "838000000", "800000888", "880000008", "888800000", "888888000",
                                            "888888800", "888888888", "800808008", "008040300" };
            static const int harm[9] = { 1, 3, 2, 4, 6, 8, 10, 12, 16 };
            wt->buildFromSpectra (spectral (16, [&] (int f, double, std::vector<cd>& c)
            {
                for (int d = 0; d < 9; ++d)
                {
                    const int level = regs[f][d] - '0';
                    if (level > 0)
                        c[(size_t) harm[d]] += sineCoef (std::pow (10.0, (level - 8) * 3.0 / 20.0), 0.0);
                }
            }), true);
            break;
        }

        case 14: // Vowels A E I O U
        {
            static const Vowel v[5] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                const Vowel vv = lerpVowel (v, 5, x);
                for (int h = 1; h <= H; ++h)
                {
                    const double fq = h * 130.0;
                    if (fq > 12000.0) break;
                    const double env = lorentz (fq, vv.f1, 90.0) + 0.6 * lorentz (fq, vv.f2, 110.0) + 0.35 * lorentz (fq, vv.f3, 150.0);
                    c[(size_t) h] = sineCoef (env / h, 0.0);
                }
            }), true);
            break;
        }

        case 15: // Choir
        {
            static const Vowel v[5] = { { 850, 1220, 2810 }, { 590, 880, 2540 }, { 370, 950, 2670 }, { 610, 1900, 2800 }, { 300, 2700, 3300 } };
            wt->buildFromSpectra (spectral (16, [&] (int f, double x, std::vector<cd>& c)
            {
                const Vowel vv = lerpVowel (v, 5, x);
                for (int h = 1; h <= H; ++h)
                {
                    const double fq = h * 220.0;
                    if (fq > 14000.0) break;
                    const double env = lorentz (fq, vv.f1, 120.0) + 0.5 * lorentz (fq, vv.f2, 150.0) + 0.3 * lorentz (fq, vv.f3, 200.0);
                    const double air = (fq > 2500.0 && fq < 6000.0) ? 0.04 * hash01 ((uint32_t) (h * 131 + f * 7)) : 0.0;
                    c[(size_t) h] = sineCoef (env / std::pow ((double) h, 0.8) + air, 2.0 * pi * hash01 ((uint32_t) (h * 977)));
                }
            }), true);
            break;
        }

        case 16: // Glass
        {
            static const int parts[10] = { 1, 2, 4, 7, 11, 16, 22, 29, 37, 46 };
            wt->buildFromSpectra (spectral (16, [&] (int, double x, std::vector<cd>& c)
            {
                for (int k = 0; k < 10; ++k)
                    c[(size_t) parts[k]] += sineCoef (std::exp (-k * (1.0 - x) * 0.8) * std::pow (0.88, k), 0.3 * k);
            }), true);
            break;
        }

        case 17: // Metallic
        {
            static const int centres[5] = { 7, 13, 23, 31, 47 };
            wt->buildFromSpectra (spectral (16, [&] (int, double x, std::vector<cd>& c)
            {
                c[1] += sineCoef (0.3, 0.0);
                for (int k = 0; k < 5; ++k)
                {
                    const double w = std::exp (-std::pow ((k - x * 4.0) / 1.3, 2.0));
                    for (int d = -1; d <= 1; ++d)
                        c[(size_t) (centres[k] + d)] += sineCoef (w * (d == 0 ? 1.0 : 0.55), 1.3 * k + d);
                }
            }), true);
            break;
        }

        case 18: // Digital Grit
            wt->buildFromTimeDomain (temporal (16, [] (int, double x, double t)
            {
                const double levels = std::round (std::pow (2.0, 5.0 - 4.0 * x));
                const double s = saw (t);
                return std::round (s * levels * 0.5) / (levels * 0.5);
            }), true);
            break;

        case 19: // Resonant Sweep
            wt->buildFromSpectra (spectral (64, [&] (int, double x, std::vector<cd>& c)
            {
                const double hc = std::pow (2.0, 1.0 + x * 6.0);
                const double q = 5.0;
                for (int h = 1; h <= H; ++h)
                {
                    const double r = h / hc;
                    const double re = 1.0 - r * r, im = r / q;
                    const double mag = 1.0 / std::sqrt (re * re + im * im);
                    const double ph = -std::atan2 (im, re);
                    c[(size_t) h] = sineCoef (2.0 / (pi * h) * mag, ph);
                }
            }), true);
            break;

        case 20: // Phase Dist (CZ resonance)
            wt->buildFromTimeDomain (temporal (32, [&] (int, double x, double t)
            {
                const double r = 1.0 + 15.0 * x;
                return (1.0 - t) * std::cos (2.0 * pi * r * t);
            }), true);
            break;

        case 21: // Chebyshev
            wt->buildFromTimeDomain (temporal (32, [&] (int, double x, double t)
            {
                const double s = std::sin (2.0 * pi * t);
                const double ac = std::acos (juce::jlimit (-1.0, 1.0, s));
                double y = 0.0;
                for (int k = 1; k <= 7; ++k)
                {
                    const double w = std::exp (-std::pow ((k - 1 - 6.0 * x), 2.0) / 1.5);
                    y += w * std::cos (k * ac);
                }
                return y;
            }), true);
            break;

        case 22: // Spectral Comb
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                const double period = 2.0 + 10.0 * x;
                for (int h = 1; h <= H; ++h)
                    c[(size_t) h] = sineCoef (2.0 / (pi * h) * (0.5 + 0.5 * std::cos (2.0 * pi * h / period)), 0.0);
            }), true);
            break;

        case 23: // Pluck Decay
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                const double k = 0.6 * x * x;
                for (int h = 1; h <= H; ++h)
                    c[(size_t) h] = sineCoef (2.0 / (pi * h) * std::exp (-(h - 1) * k), 0.0);
            }), true);
            break;

        case 24: // Brass
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                const double p = 2.5 - 1.8 * x;
                for (int h = 1; h <= H; ++h)
                    c[(size_t) h] = sineCoef (std::pow ((double) h, -p) * (1.0 + 0.6 * x * std::exp (-std::pow (h - 5.0, 2.0) / 8.0)), 0.0);
            }), true);
            break;

        case 25: // Strings
            wt->buildFromSpectra (spectral (16, [&] (int, double x, std::vector<cd>& c)
            {
                const double beta = 1.0 / 7.0 + x * (1.0 / 4.0 - 1.0 / 7.0);
                for (int h = 1; h <= H; ++h)
                {
                    const double body = 1.0 + 0.5 * std::exp (-std::pow (h - 3.0, 2.0) / 2.0) + 0.4 * std::exp (-std::pow (h - 9.0, 2.0) / 6.0);
                    c[(size_t) h] = sineCoef ((1.0 / h) * (0.25 + std::abs (std::sin (pi * h * beta))) * body, 0.0);
                }
            }), true);
            break;

        case 26: // Noise Spectra
            wt->buildFromSpectra (spectral (32, [&] (int f, double, std::vector<cd>& c)
            {
                const int key = f / 8;
                const double t = (f % 8) / 8.0;
                for (int h = 1; h <= 256; ++h)
                {
                    auto coef = [&] (int k)
                    {
                        const double a = (0.2 + 0.8 * hash01 ((uint32_t) (h * 7919 + k * 104729))) / std::pow ((double) h, 0.8);
                        return sineCoef (a, 2.0 * pi * hash01 ((uint32_t) (h * 31337 + k * 7)));
                    };
                    c[(size_t) h] = coef (key) * (1.0 - t) + coef (key + 1) * t;
                }
            }), true);
            break;

        case 27: // Sine Clusters
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                const int centre = 2 + (int) std::round (x * 30.0);
                c[1] += sineCoef (0.7, 0.0);
                c[(size_t) (centre - 1)] += sineCoef (0.5, 0.4);
                c[(size_t) centre] += sineCoef (1.0, 0.0);
                c[(size_t) (centre + 1)] += sineCoef (0.5, 1.1);
            }), true);
            break;

        case 28: // Hollow
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                for (int h = 1; h <= H; ++h)
                {
                    double a = 2.0 / (pi * h);
                    if (h % 2 == 0) a *= 1.0 - std::min (1.0, x * 2.0);
                    if (h % 3 == 0) a *= 1.0 - std::max (0.0, x - 0.5) * 2.0;
                    c[(size_t) h] = sineCoef (a, 0.0);
                }
            }), true);
            break;

        case 29: // Bitwave: 16-step chip waveforms
            wt->buildFromTimeDomain (temporal (16, [] (int f, double, double t)
            {
                const int step = (int) (t * 16.0);
                switch (f % 8)
                {
                    case 0: return step < 2 ? 1.0 : -1.0;                                   // 12.5% pulse
                    case 1: return step < 4 ? 1.0 : -1.0;                                   // 25% pulse
                    case 2: return step < 8 ? 1.0 : -1.0;                                   // square
                    case 3: { const int tri = step < 8 ? step : 15 - step; return tri / 3.5 - 1.0; }  // 4-bit triangle
                    case 4: return 1.0 - step / 7.5;                                         // stepped saw
                    case 5: return std::sin (2.0 * kPiD * (step + 0.5) / 16.0) > 0.0 ? std::round (std::sin (2.0 * kPiD * (step + 0.5) / 16.0) * 4.0) / 4.0 : std::round (std::sin (2.0 * kPiD * (step + 0.5) / 16.0) * 4.0) / 4.0;
                    case 6: return (hash01 ((uint32_t) (step * 2654435761u + (uint32_t) f)) * 2.0 - 1.0);
                    default: return ((step * 5) % 16) / 7.5 - 1.0;
                }
            }), true);
            break;

        case 30: // Reed
            wt->buildFromSpectra (spectral (16, [&] (int, double x, std::vector<cd>& c)
            {
                for (int h = 1; h <= H; ++h)
                {
                    const double a = (h % 2) ? std::pow ((double) h, -(1.2 - 0.6 * x)) : 0.15 * x / h;
                    c[(size_t) h] = sineCoef (a, 0.0);
                }
            }), true);
            break;

        case 31: // Formant Saw
        default:
            wt->buildFromSpectra (spectral (32, [&] (int, double x, std::vector<cd>& c)
            {
                const double centre = std::log2 (2.0 + 38.0 * x);
                for (int h = 1; h <= H; ++h)
                {
                    const double d = (std::log2 ((double) h) - centre) / 0.35;
                    c[(size_t) h] = sineCoef (2.0 / (pi * h) * (0.3 + 6.0 * std::exp (-0.5 * d * d)), 0.0);
                }
            }), true);
            break;
    }
    return wt;
}

} // namespace planets
