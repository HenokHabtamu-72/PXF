#include "HeadlessSynth.h"

namespace planets
{
HeadlessSynth::HeadlessSynth()
{
    const auto& reg = ParamRegistry::get();
    store.reset (new std::atomic<float>[(size_t) reg.size()]);
    for (int i = 0; i < reg.size(); ++i) store[(size_t) i].store (reg.def (i).defV);
    eng = std::make_unique<SynthEngine>();
    eng->bindParameters (store.get());
    eng->prepare (sampleRate, 512);
}

HeadlessSynth::~HeadlessSynth() = default;

void HeadlessSynth::prepare (double newRate)
{
    sampleRate = newRate > 0.0 ? newRate : 48000.0;
    eng->prepare (sampleRate, 512);
}

int HeadlessSynth::numParams() const noexcept { return ParamRegistry::get().size(); }

void HeadlessSynth::setParam (int index, float plainValue) noexcept
{
    if (index >= 0 && index < numParams()) store[(size_t) index].store (plainValue);
}

float HeadlessSynth::getParam (int index) const noexcept
{
    return index >= 0 && index < numParams() ? store[(size_t) index].load() : 0.0f;
}

void HeadlessSynth::load (const Preset& p)
{
    const auto values = resolvePresetValues (p);
    for (size_t i = 0; i < values.size(); ++i) store[i].store (values[i]);
    for (int i = 0; i < 8; ++i) eng->imports.load (i, p.tablePaths[(size_t) i], false);
    for (int o = 0; o < kNumOsc; ++o)
    {
        const auto& path = p.samplePaths[(size_t) o];
        if (path.isEmpty() || path == eng->getUserSamplePath (o)) continue;
        juce::String error;
        if (auto s = GrainSourceBank::loadFile (juce::File (path), error)) eng->setUserSample (o, std::move (s), path);
    }
    applyPresetEngineState (p, *eng);
    eng->ensureResources();
}

void HeadlessSynth::render (juce::AudioBuffer<float>& out, const std::vector<NoteEvent>& notes, double seconds, double bpm)
{
    const int total = std::max (1, (int) std::lround (seconds * sampleRate));
    out.setSize (2, total, false, false, true);
    out.clear();
    eng->reset();
    eng->ensureResources();

    struct Ev { int pos; bool on; int note; float vel; };
    std::vector<Ev> evs;
    for (auto& n : notes)
    {
        const int a = (int) std::lround (n.start * sampleRate);
        const int b = (int) std::lround ((n.start + n.length) * sampleRate);
        evs.push_back ({ a, true, n.note, n.velocity });
        evs.push_back ({ std::max (a + 1, b), false, n.note, 0.0f });
    }
    std::stable_sort (evs.begin(), evs.end(), [] (const Ev& x, const Ev& y) { return x.pos < y.pos; });

    constexpr int kChunk = 512;
    juce::AudioBuffer<float> chunk (2, kChunk);
    juce::MidiBuffer midi;
    HostInfo h;
    h.bpm = bpm;
    h.playing = false;
    size_t next = 0;
    for (int pos = 0; pos < total; pos += kChunk)
    {
        const int n = std::min (kChunk, total - pos);
        midi.clear();
        while (next < evs.size() && evs[next].pos < pos + n)
        {
            const auto& e = evs[next++];
            const int at = juce::jlimit (0, n - 1, e.pos - pos);
            midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, juce::jlimit (0.01f, 1.0f, e.vel))
                                : juce::MidiMessage::noteOff (1, e.note), at);
        }
        chunk.setSize (2, n, false, false, true);
        h.ppq = (double) pos / sampleRate * bpm / 60.0;
        eng->process (chunk, midi, h);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, chunk, c, 0, n);
    }
}

void HeadlessSynth::renderNote (juce::AudioBuffer<float>& out, int note, float velocity, double holdSeconds, double totalSeconds,
                                double bpm)
{
    render (out, { NoteEvent { note, velocity, 0.0, holdSeconds } }, totalSeconds, bpm);
}

} // namespace planets
