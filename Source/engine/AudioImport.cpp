#include "AudioImport.h"

namespace planets
{
AudioImport::Sound AudioImport::read (const juce::File& file, double seconds)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (! reader || reader->sampleRate < 4000 || reader->sampleRate > 384000 || reader->lengthInSamples < 32) return {};
    const int n = (int) std::min ((double) reader->lengthInSamples, seconds * reader->sampleRate);
    juce::AudioBuffer<float> data (2, n);
    if (! reader->read (&data, 0, n, 0, true, true)) return {};
    Sound result;
    result.rate = reader->sampleRate;
    result.samples.resize ((size_t) n);
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        const float v = (data.getSample (0,i) + data.getSample (1,i)) * 0.5f;
        if (! std::isfinite (v)) return {};
        peak = std::max (peak, std::abs (v));
        result.samples[(size_t) i] = v;
    }
    if (peak < 1.e-7f) return {};
    for (auto& v : result.samples) v /= peak;
    result.peak = peak;
    return result;
}

// Normalised autocorrelation with a bias toward the first strong local maximum.
float AudioImport::period (const float* data, int n, float sr, float& confidence)
{
    const int last = std::min (n / 2, (int) (sr / 35));
    const int stride = std::max (1, (int) (sr / 16000));
    float best = 0, prev = 0, older = 0;
    int lag = std::max (2, (int) (sr / 220));
    for (int d = std::max (2, (int) (sr / 1600)); d <= last; d += stride)
    {
        double xy = 0, power = 1.e-12;
        for (int i = 0; i < last; i += stride)
        {
            const float x = data[i], y = data[i+d];
            xy += x*y; power += x*x + y*y;
        }
        float corr = (float) (2*xy/power);
        if (older < prev && prev >= corr && prev > best + .035f)
        {
            best = prev; lag = d - stride;
            if (best > .96f) break;
        }
        older = prev; prev = corr;
    }
    confidence = best;
    return (float) lag;
}

static int frameLength (const juce::File& f, int samples)
{
    if (! f.hasFileExtension ("wav")) return 0;
    juce::FileInputStream in (f);
    if (in.readInt() != 0x46464952) return 0;
    in.setPosition (12);
    for (int i = 0; i < 128 && in.getNumBytesRemaining() >= 8; ++i)
    {
        int tag = in.readInt();
        auto size = (juce::int64) (uint32_t) in.readInt();
        if (size > in.getNumBytesRemaining()) break;
        if (tag == 0x206d6c63)
        {
            char buf[65] {};
            in.read (buf, (int) std::min<juce::int64> (size, 64));
            auto text = juce::String::fromUTF8 (buf);
            int len = text.fromFirstOccurrenceOf ("<!>", false, false).trimStart().getIntValue();
            return len >= 32 && len <= 16384 ? len : 2048;
        }
        in.setPosition (in.getPosition() + size + (size & 1));
    }
    return samples % 2048 == 0 && samples <= 2048 * 256 ? 2048 : 0;
}

std::unique_ptr<Wavetable> AudioImport::analyse (const juce::File& file, bool keep, bool keepOffset)
{
    auto sound = read (file, 60);
    const auto& x = sound.samples;
    int n = (int) x.size();
    if (! n) return {};
    int length = frameLength (file, n);
    if (length > n) return {};
    const int frames = juce::jlimit (1, 256, length ? n / length : (int) (n * 40 / sound.rate));
    std::vector<std::vector<double>> cycles;
    std::vector<float> periods, strength;
    const int window = std::min (n, (int) (sound.rate * .06));
    for (int i = 0; i < frames; ++i)
    {
        const double t = (double) i / std::max (1,frames-1);
        float confidence = 1;
        int start = length ? (int) std::round (t * (n / length - 1)) * length : (int) (t * (n-window));
        int count = length ? length : (int) period (x.data()+start, window, (float) sound.rate, confidence);
        count = juce::jlimit (2, n-start, count);
        if (! length)
        {
            const int end = std::min (start + count, n-count-1);
            for (int j = start; j < end; ++j)
                if (x[(size_t) j] <= 0 && x[(size_t) j+1] > 0) { start = j; break; }
        }
        auto& cycle = cycles.emplace_back (2048);
        for (int j = 0; j < 2048; ++j)
        {
            float pos = (float) (j*count) / 2048;
            int k = (int) pos;
            cycle[(size_t) j] = lerpf (x[(size_t) (start+k)], x[(size_t) (start+(k+1)%count)], pos-(float) k);
        }
        if (confidence > .55f) periods.push_back ((float) count);
        strength.push_back (confidence);
    }
    auto table = std::make_unique<Wavetable>();
    table->name = file.getFileNameWithoutExtension();
    keep = keep && length != 0;
    if (keep) for (auto& c : cycles) for (auto& v : c) v *= sound.peak;
    table->buildFromTimeDomain (cycles, length != 0, keep, keep && keepOffset);
    auto& src = table->source;
    src.name = table->name;
    if (! length)
    {
        std::sort (periods.begin(), periods.end());
        if (! periods.empty()) src.refHz = (float) sound.rate / periods[periods.size()/2];
        src.frameRate = (float) (frames * sound.rate / n);
        for (size_t i = 0; i < strength.size(); ++i)
            for (auto& v : src.frames[i].noise) v = 1 - strength[i];
    }
    return table;
}

juce::String UserTables::pathFor (int slot) const
{
    std::lock_guard<std::mutex> lock (mutex);
    return paths[slot];
}

void UserTables::load (int slot, const juce::String& path, bool background)
{
    if (! juce::isPositiveAndBelow (slot, 8)) return;
    std::unique_lock<std::mutex> lock (mutex);
    if (paths[slot] == path && status[slot].load() >= 0) return;
    const int ticket = ++generation[slot];
    paths[slot] = path;
    status[slot] = 1;
    ++version;
    auto task = [this, slot, path, ticket]
    {
        {
            std::lock_guard<std::mutex> guard (mutex);
            if (ticket != generation[slot]) return;
        }
        const bool keep = path.contains (AudioImport::keepLevels);
        const auto name = keep ? path.upToLastOccurrenceOf (AudioImport::keepLevels, false, false) : path;
        auto next = juce::File::isAbsolutePath (name) ? AudioImport::analyse (juce::File (name), keep, path.contains (",offset")) : nullptr;
        if (next != nullptr && keep) next->stepping = path.endsWith (",step") ? 1 : path.endsWith (",fade") ? 2 : 0;
        std::lock_guard<std::mutex> guard (mutex);
        if (ticket != generation[slot]) return;
        pointers[slot].store (next.get());
        if (current[slot]) retired.push_back (std::move (current[slot]));
        current[slot] = std::move (next);
        if (readers.load() == 0) retired.clear();
        status[slot] = current[slot] || path.isEmpty() ? 0 : -1;
        ++version;
    };
    if (background && path.isNotEmpty())
    {
        if (! pool) pool = std::make_unique<juce::ThreadPool> (1);
        pool->addJob (std::function<void()> (task));
    }
    else { lock.unlock(); task(); }
}
}
