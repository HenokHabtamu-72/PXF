#include "PreviewPlayer.h"

namespace planets
{
// ============================================================================================
class PreviewPlayer::Worker : public juce::Thread
{
public:
    explicit Worker (PreviewPlayer& o) : juce::Thread ("Planets preset preview"), owner (o) {}

    void run() override
    {
        std::unique_ptr<HeadlessSynth> synth;
        while (! threadShouldExit())
        {
            Request r;
            if (! owner.takeRequest (r))
            {
                wait (500);
                continue;
            }
            if (owner.findCached (r.key, r.sampleRate) != nullptr)
                continue;
            if (synth == nullptr)
                synth = std::make_unique<HeadlessSynth>();

            Clip::Ptr c = new Clip();
            c->key = r.key;
            c->sampleRate = r.sampleRate;
            renderClip (*synth, r.preset, r.sampleRate, c->audio);
            if (threadShouldExit()) break;
            owner.addToCache (c);
            owner.rendered.fetch_add (1);
        }
    }

private:
    PreviewPlayer& owner;
};

// ============================================================================================
PreviewPlayer::PreviewPlayer() = default;

PreviewPlayer::~PreviewPlayer()
{
    stopTimer();
    if (worker != nullptr)
    {
        worker->signalThreadShouldExit();
        worker->notify();
        worker->stopThread (4000);
    }
    for (auto& c : commands) c.clip = nullptr;
    current.clip = nullptr;
    fading.clip = nullptr;
}

// ------------------------------------------------------------------------------------------
std::vector<HeadlessSynth::NoteEvent> PreviewPlayer::phraseFor (const Preset& p, double& seconds)
{
    std::vector<HeadlessSynth::NoteEvent> n;
    const auto cat = PresetLibrary::normaliseCategory (p.category);
    const bool arp = p.get ("arp_on", 0.0f) >= 0.5f;
    auto note = [&] (int k, double start, double length, float vel = 0.85f) { n.push_back ({ k, vel, start, length }); };

    if (arp || cat == "Arps")
    {
        for (int k : { 48, 55, 60, 63 }) note (k, 0.0, 2.6);
        seconds = 3.4;
    }
    else if (cat == "Basses")
    {
        note (36, 0.00, 0.32, 0.95f);
        note (36, 0.40, 0.28, 0.75f);
        note (43, 0.75, 0.28, 0.85f);
        note (39, 1.10, 0.28, 0.80f);
        note (36, 1.45, 0.95, 0.95f);
        seconds = 3.0;
    }
    else if (cat == "Leads")
    {
        note (60, 0.00, 0.28);
        note (63, 0.30, 0.28);
        note (67, 0.60, 0.28);
        note (72, 0.90, 1.20, 0.9f);
        seconds = 3.0;
    }
    else if (cat == "Plucks")
    {
        const int seq[] = { 60, 67, 72, 75, 79, 75, 72, 67 };
        for (int i = 0; i < 8; ++i) note (seq[i], 0.2 * i, 0.15, i % 2 == 0 ? 0.9f : 0.75f);
        seconds = 3.0;
    }
    else if (cat == "Keys")
    {
        for (int k : { 48, 55, 60, 63, 67 }) note (k, 0.0, 1.05);
        for (int k : { 46, 53, 58, 62, 65 }) note (k, 1.15, 1.15, 0.8f);
        seconds = 3.2;
    }
    else    // Synths, Textures, FX
    {
        for (int k : { 48, 55, 60, 63, 67 }) note (k, 0.0, 2.4, 0.8f);
        seconds = 3.4;
    }
    return n;
}

void PreviewPlayer::renderClip (HeadlessSynth& synth, const Preset& p, double sampleRate, juce::AudioBuffer<float>& out)
{
    if (std::abs (synth.getSampleRate() - sampleRate) > 0.5)
        synth.prepare (sampleRate);
    synth.load (p);
    double seconds = 3.0;
    const auto notes = phraseFor (p, seconds);
    synth.render (out, notes, seconds, 120.0);

    const int len = out.getNumSamples();
    for (int c = 0; c < out.getNumChannels(); ++c)
    {
        auto* d = out.getWritePointer (c);
        for (int i = 0; i < len; ++i)
            if (! std::isfinite (d[i])) d[i] = 0.0f;
    }
    const float peak = out.getMagnitude (0, len);
    if (peak > 0.8f) out.applyGain (0.8f / peak);
    const int fade = std::min (len, (int) (0.3 * sampleRate));
    out.applyGainRamp (len - fade, fade, 1.0f, 0.0f);
}

juce::String PreviewPlayer::cacheKey (const Preset& p)
{
    auto k = PresetLibrary::keyFor (p);
    if (! p.factory && p.file == juce::File())
        k << "#" << juce::String (p.toTree().toXmlString().hashCode64());
    if (! p.factory && p.file.existsAsFile())
        k << "#" << juce::String (p.file.getLastModificationTime().toMilliseconds());
    return k;
}

// ------------------------------------------------------------------------------------------
double PreviewPlayer::renderRate() const noexcept
{
    const double r = hostRate.load();
    return r > 1000.0 ? r : 48000.0;
}

void PreviewPlayer::request (const Preset& p)
{
    const auto key = cacheKey (p);
    const double rate = renderRate();
    {
        const juce::ScopedLock sl (lock);
        for (auto& c : cache)
            if (c->key == key && std::abs (c->sampleRate - rate) < 1.0)
                return;
        queue.erase (std::remove_if (queue.begin(), queue.end(), [&] (const Request& r) { return r.key == key; }), queue.end());
        queue.push_back ({ p, key, rate });
        while (queue.size() > 3) queue.erase (queue.begin());
    }
    if (worker == nullptr)
    {
        worker = std::make_unique<Worker> (*this);
        worker->startThread (juce::Thread::Priority::normal);
    }
    worker->notify();
}

bool PreviewPlayer::takeRequest (Request& r)
{
    const juce::ScopedLock sl (lock);
    if (queue.empty()) return false;
    r = std::move (queue.back());
    queue.pop_back();
    return true;
}

PreviewPlayer::Clip::Ptr PreviewPlayer::findCached (const juce::String& key, double sampleRate) const
{
    const juce::ScopedLock sl (lock);
    for (auto& c : cache)
        if (c->key == key && std::abs (c->sampleRate - sampleRate) < 1.0)
            return c;
    return nullptr;
}

void PreviewPlayer::addToCache (Clip::Ptr c)
{
    const juce::ScopedLock sl (lock);
    for (auto it = cache.begin(); it != cache.end();)
    {
        if ((*it)->key == c->key) { retiring.push_back (*it); it = cache.erase (it); }
        else ++it;
    }
    cache.push_back (c);
    while ((int) cache.size() > kMaxCached)
    {
        retiring.push_back (cache.front());
        cache.erase (cache.begin());
    }
}

bool PreviewPlayer::isCached (const Preset& p) const
{
    return findCached (cacheKey (p), renderRate()) != nullptr;
}

int PreviewPlayer::numCached() const
{
    const juce::ScopedLock sl (lock);
    return (int) cache.size();
}

int PreviewPlayer::numRetiring() const
{
    const juce::ScopedLock sl (lock);
    return (int) retiring.size();
}

bool PreviewPlayer::push (int type, Clip* c)
{
    const auto w = fifo.write (1);
    if (w.blockSize1 <= 0) return false;
    auto& cmd = commands[(size_t) w.startIndex1];
    cmd.type = type;
    cmd.clip = c;
    return true;
}

// ------------------------------------------------------------------------------------------
void PreviewPlayer::prefetch (const Preset& p)
{
    if (enabled) request (p);
}

void PreviewPlayer::play (const Preset& p)
{
    if (! enabled) return;
    wantKey = cacheKey (p);
    wantPlay = true;
    wantSent = false;
    request (p);
    pump();
    startTimerHz (30);
}

void PreviewPlayer::stop()
{
    const bool was = wantPlay;
    wantPlay = false;
    wantSent = false;
    if (was || sounding.load())
        push (cmdStop, nullptr);
    startTimerHz (30);
}

bool PreviewPlayer::isWanted (const Preset& p) const
{
    return wantPlay && wantKey == cacheKey (p);
}

void PreviewPlayer::setEnabled (bool on)
{
    if (! on) stop();
    enabled = on;
}

void PreviewPlayer::setGainDb (float db) noexcept
{
    targetGain.store (juce::Decibels::decibelsToGain (juce::jlimit (-60.0f, 6.0f, db), -60.0f));
}

float PreviewPlayer::getGainDb() const noexcept
{
    return juce::Decibels::gainToDecibels (targetGain.load(), -60.0f);
}

void PreviewPlayer::pump()
{
    if (wantPlay && ! wantSent)
        if (auto c = findCached (wantKey, renderRate()))
            wantSent = push (cmdPlay, c.get());

    bool anyRetiring;
    {
        const juce::ScopedLock sl (lock);
        retiring.erase (std::remove_if (retiring.begin(), retiring.end(),
                                        [] (const Clip::Ptr& c) { return c->getReferenceCount() <= 1; }),
                        retiring.end());
        anyRetiring = ! retiring.empty();
    }

    const bool waiting = wantPlay && ! wantSent;
    if (! waiting && ! anyRetiring && ! sounding.load() && fifo.getNumReady() == 0)
        stopTimer();
}

// ------------------------------------------------------------------------------------------
void PreviewPlayer::prepare (double sampleRate, int) noexcept
{
    hostRate.store (sampleRate > 1000.0 ? sampleRate : 48000.0);
}

void PreviewPlayer::process (juce::AudioBuffer<float>& buffer) noexcept
{
    const double rate = hostRate.load() > 1000.0 ? hostRate.load() : 48000.0;
    const float fadeIn = 1.0f / (float) (0.006 * rate);
    const float fadeOut = 1.0f / (float) (0.08 * rate);

    auto retire = [] (Voice& dst, Voice& src)      // dst takes src (dst's old clip is dropped)
    {
        dst.clip = nullptr;
        dst.clip = src.clip;
        src.clip = nullptr;
        dst.pos = src.pos;
        dst.inc = src.inc;
        dst.gain = src.gain;
    };

    const int ready = fifo.getNumReady();
    if (ready > 0)
    {
        const auto r = fifo.read (ready);
        auto handle = [&] (int index)
        {
            auto& cmd = commands[(size_t) index];
            if (cmd.type == cmdPlay && cmd.clip != nullptr)
            {
                if (current.clip != nullptr) retire (fading, current);
                fading.step = -fadeOut;
                current.clip = cmd.clip;
                current.pos = 0.0;
                current.gain = 0.0f;
                current.step = fadeIn;
            }
            else if (cmd.type == cmdStop && current.clip != nullptr)
            {
                retire (fading, current);
                fading.step = -fadeOut;
            }
            cmd.clip = nullptr;   // never the last reference: the cache or retire list holds one
            cmd.type = 0;
        };
        for (int i = 0; i < r.blockSize1; ++i) handle (r.startIndex1 + i);
        for (int i = 0; i < r.blockSize2; ++i) handle (r.startIndex2 + i);
    }

    if (current.clip == nullptr && fading.clip == nullptr)
    {
        smoothGain = targetGain.load (std::memory_order_relaxed);
        sounding.store (false, std::memory_order_relaxed);
        return;
    }

    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    float* outL = nch > 0 ? buffer.getWritePointer (0) : nullptr;
    float* outR = nch > 1 ? buffer.getWritePointer (1) : nullptr;
    const float tg = targetGain.load (std::memory_order_relaxed);
    const float g0 = smoothGain;
    const float gStep = n > 0 ? (tg - g0) / (float) n : 0.0f;
    smoothGain = tg;

    auto mix = [&] (Voice& v)
    {
        if (v.clip == nullptr || outL == nullptr) return;
        const auto& a = v.clip->audio;
        const int len = a.getNumSamples();
        if (len < 2 || a.getNumChannels() == 0) { v.clip = nullptr; return; }
        const float* L = a.getReadPointer (0);
        const float* R = a.getNumChannels() > 1 ? a.getReadPointer (1) : L;
        v.inc = v.clip->sampleRate / rate;
        float g = g0;
        for (int i = 0; i < n; ++i, g += gStep)
        {
            const int idx = (int) v.pos;
            if (idx >= len - 1) { v.clip = nullptr; return; }
            const float frac = (float) (v.pos - (double) idx);
            const float l = L[idx] + frac * (L[idx + 1] - L[idx]);
            const float r = R[idx] + frac * (R[idx + 1] - R[idx]);
            v.gain = juce::jlimit (0.0f, 1.0f, v.gain + v.step);
            const float k = v.gain * g;
            if (outR != nullptr) { outL[i] += l * k; outR[i] += r * k; }
            else outL[i] += 0.5f * (l + r) * k;
            v.pos += v.inc;
            if (v.step < 0.0f && v.gain <= 0.0f) { v.clip = nullptr; return; }
        }
    };
    mix (current);
    mix (fading);
    sounding.store (current.clip != nullptr || fading.clip != nullptr, std::memory_order_relaxed);
}

} // namespace planets
