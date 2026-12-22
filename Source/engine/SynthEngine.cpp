#include "SynthEngine.h"

namespace planets
{
// ============================================================================================
EngineDisplay::EngineDisplay (int numParams) : modNorm ((size_t) numParams)
{
    for (auto& a : lfoValue) a.store (0.5f);
    for (auto& a : lfoPhase) a.store (0.0f);
    for (auto& a : envValue) a.store (0.0f);
    for (auto* arr : { &orbX, &orbY, &orbZ, &orbEclipse, &orbOut })
        for (auto& a : *arr) a.store (0.0f);
    for (auto& a : wtPos) a.store (0.0f);
    for (auto& m : modNorm) m.store (-1.0f);
    for (auto& n : noteOn) n.store (false);
}

// ============================================================================================
// Arpeggiator
// ============================================================================================
void Arp::reset() noexcept
{
    numHeld = 0;
    physicalDown = 0;
    numSounding = 0;
    toNextStep = 0.0;
    toGateOff = -1.0;
    running = false;
    step = 0;
    pingPos = 0;
    for (auto& d : down) d = false;
}

void Arp::keyDown (int note, float vel, bool hold) noexcept
{
    if (note < 0 || note > 127) return;
    if (hold && physicalDown == 0) numHeld = 0;   // a new chord replaces the latched one
    if (! down[note]) { down[note] = true; ++physicalDown; }

    bool found = false;
    for (int i = 0; i < numHeld; ++i)
        if (held[i] == note) { heldVel[i] = vel; found = true; }

    if (! found && numHeld < 32)
    {
        held[numHeld] = note;
        heldVel[numHeld] = vel;
        ++numHeld;
    }

    if (! running)
    {
        running = true;
        toNextStep = 0.0;
        step = 0;
    }
}

void Arp::keyUp (int note, bool hold) noexcept
{
    if (note < 0 || note > 127) return;
    if (down[note]) { down[note] = false; --physicalDown; }
    if (hold) return;
    int w = 0;
    for (int i = 0; i < numHeld; ++i)
        if (held[i] != note) { held[w] = held[i]; heldVel[w] = heldVel[i]; ++w; }
    numHeld = w;
}

void Arp::holdReleased() noexcept
{
    int w = 0;
    for (int i = 0; i < numHeld; ++i)
        if (down[held[i]]) { held[w] = held[i]; heldVel[w] = heldVel[i]; ++w; }
    numHeld = w;
}

int Arp::poll (Event* out, double stepSamples, float gate, float swing, int mode, int octaves, int velMode) noexcept
{
    int num = 0;
    if (numSounding > 0 && toGateOff <= 0.0)
    {
        for (int i = 0; i < numSounding; ++i) out[num++] = { false, sounding[i], 0.0f };
        numSounding = 0;
        toGateOff = -1.0;
    }

    if (! running || toNextStep > 0.0) return num;

    if (numHeld == 0)
    {
        running = false;
        return num;
    }

    if (numSounding > 0)
    {
        for (int i = 0; i < numSounding; ++i) out[num++] = { false, sounding[i], 0.0f };
        numSounding = 0;
    }

    int notes[32]; float vels[32];
    for (int i = 0; i < numHeld; ++i) { notes[i] = held[i]; vels[i] = heldVel[i]; }
    if (mode != 5)
    {
        for (int i = 1; i < numHeld; ++i)
            for (int j = i; j > 0 && notes[j - 1] > notes[j]; --j)
            {
                std::swap (notes[j - 1], notes[j]);
                std::swap (vels[j - 1], vels[j]);
            }
    }

    octaves = juce::jlimit (1, 4, octaves);
    const int len = numHeld * octaves;

    auto velFor = [&] (float played) -> float
    {
        if (velMode == 1) return 0.8f;
        if (velMode == 2) return (step % 4 == 0) ? 1.0f : 0.55f;
        return played;
    };

    if (mode == 6)
    {
        const int oct = step % octaves;
        for (int i = 0; i < numHeld && numSounding < 16; ++i)
        {
            const int nn = juce::jlimit (0, 127, notes[i] + 12 * oct);
            out[num++] = { true, nn, velFor (vels[i]) };
            sounding[numSounding++] = nn;
        }
    }
    else
    {
        int idx = 0;
        switch (mode)
        {
            case 0: idx = step % len; break;
            case 1: idx = len - 1 - (step % len); break;
            case 2:
            case 3:
            {
                if (len > 1)
                {
                    const int period = 2 * len - 2;
                    const int p = step % period;
                    idx = p < len ? p : period - p;
                    if (mode == 3) idx = len - 1 - idx;
                }
                break;
            }
            case 4: idx = juce::jlimit (0, len - 1, (int) (rng.next01() * (float) len)); break;
            default: idx = step % len; break;
        }
        const int nn = juce::jlimit (0, 127, notes[idx % numHeld] + 12 * (idx / numHeld));
        out[num++] = { true, nn, velFor (vels[idx % numHeld]) };
        sounding[numSounding++] = nn;
    }

    const double stepLen = std::max (16.0, stepSamples * ((step % 2 == 0) ? (1.0 + swing) : (1.0 - swing)));
    toGateOff = std::max (8.0, (double) gate * stepLen - 1.0);
    toNextStep += stepLen;
    if (toNextStep < 1.0) toNextStep = stepLen;
    ++step;
    return num;
}

int Arp::samplesToNext() const noexcept
{
    if (! running) return 1 << 20;
    double t = toNextStep;
    if (numSounding > 0 && toGateOff > 0.0) t = std::min (t, toGateOff);
    return std::max (1, (int) std::ceil (t));
}

void Arp::advance (int n) noexcept
{
    if (! running && numSounding == 0) return;
    toNextStep -= n;
    if (numSounding > 0) toGateOff -= n;
}

void Arp::stopAll (Event* out, int& num) noexcept
{
    for (int i = 0; i < numSounding; ++i) out[num++] = { false, sounding[i], 0.0f };
    numSounding = 0;
    running = false;
}

// ============================================================================================
// Engine
// ============================================================================================
SynthEngine::SynthEngine()
    : display (ParamRegistry::get().size()), reg (ParamRegistry::get())
{
    const int np = reg.size();
    raw.assign ((size_t) np, nullptr);
    base.assign ((size_t) np, 0.0f);
    baseNorm.assign ((size_t) np, 0.0f);
    destSlot.assign ((size_t) np, -1);
    for (int i = 0; i < np; ++i) base[(size_t) i] = reg.def (i).defV;
    for (auto& u : userSample) u.store (nullptr);
    voices.resize ((size_t) kVoicePool);
}

SynthEngine::~SynthEngine() = default;

void SynthEngine::bindParameters (juce::AudioProcessorValueTreeState& apvts)
{
    for (int i = 0; i < reg.size(); ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (reg.def (i).id);
        jassert (raw[(size_t) i] != nullptr);
    }
}

void SynthEngine::bindParameters (std::atomic<float>* values)
{
    for (int i = 0; i < reg.size(); ++i)
        raw[(size_t) i] = values + i;
}

void SynthEngine::prepare (double newRate, int)
{
    sampleRate = newRate > 0.0 ? newRate : 48000.0;
    sr = (float) sampleRate;
    for (auto& v : voices)
        for (auto& f : v.filt)
            f.prepare (sr, (int) (sr / 18.0f) + 8);
    fx.prepare (sr, kBlock);
    physical.prepare (sr);
    spectral.prepare (sr);
    modx.prepare (sr);
    reset();
}

void SynthEngine::reset() noexcept
{
    for (auto& v : voices)
    {
        v.active = false;
        for (auto& f : v.filt) f.reset();
    }
    for (int l = 0; l < kNumLfos; ++l) { globalLfo[l].reset (0.0f); globalLfoVal[l] = 0.5f; }
    for (auto& p : orbitPhase) p = 0.0;
    arp.reset();
    stackSize = 0;
    heldKeys = 0;
    for (auto& k : keyHeld) k = false;
    limGain = 1.0f;
    bendSmooth = bend;
    fx.reset();
    physical.reset();
    spectral.reset();
    modx.reset();
    for (auto& n : display.noteOn) n.store (false);
}

void SynthEngine::reseed (uint32_t seed) noexcept
{
    auto next = [&seed] { seed = seed * 1664525u + 1013904223u; return Rng { seed }; };
    rng = next();
    for (auto& v : voices)
    {
        v.rng = next();
        v.noise.rng = next();
        for (auto& o : v.osc) o.rng = next();
        for (auto& l : v.lfo) l.rng = next();
    }
    for (auto& l : globalLfo) l.rng = next();
}

void SynthEngine::allNotesOff() noexcept
{
    for (auto& v : voices)
        if (v.active && ! v.stealing)
        {
            v.stealing = true;
            v.fadeStep = 1.0f / (0.005f * sr);
        }
    stackSize = 0;
    heldKeys = 0;
    for (auto& k : keyHeld) k = false;
    arp.reset();
    sustainPedal = false;
    for (auto& n : display.noteOn) n.store (false);
}

void SynthEngine::setUserSample (int osc, std::unique_ptr<GrainSource> src, const juce::String& path)
{
    if (osc < 0 || osc >= kNumOsc) return;
    const juce::ScopedLock sl (sampleLock);
    const GrainSource* p = src.get();
    if (src != nullptr) userSampleStore.push_back (std::move (src));
    userSample[(size_t) osc].store (p);
    userSamplePath[(size_t) osc] = path;

    // free samples no oscillator uses any more (they were swapped out long enough ago to be idle)
    if (userSampleStore.size() > 8)
    {
        for (auto it = userSampleStore.begin(); it != userSampleStore.end() && userSampleStore.size() > 8;)
        {
            bool inUse = false;
            for (auto& u : userSample) inUse = inUse || u.load() == it->get();
            if (! inUse) it = userSampleStore.erase (it);
            else ++it;
        }
    }
}

juce::String SynthEngine::getUserSamplePath (int osc) const
{
    const juce::ScopedLock sl (sampleLock);
    return userSamplePath[(size_t) juce::jlimit (0, kNumOsc - 1, osc)];
}

void SynthEngine::ensureResources()
{
    const auto& ix = reg.idx();
    wtBank->ensure (0);
    for (int o = 0; o < kNumOsc; ++o)
    {
        auto rd = [&] (int i) { return raw[(size_t) i] != nullptr ? raw[(size_t) i]->load() : reg.def (i).defV; };
        wtBank->ensure ((int) std::lround (rd (ix.osc[(size_t) o].table)));
        if ((int) rd (ix.osc[(size_t) o].engine) == engSpectral)
            wtBank->ensure ((int) rd (ix.spec.osc[(size_t) o].spBTable));
        const int g = (int) std::lround (rd (ix.osc[(size_t) o].grSrc));
        if (g > 0) grBank->ensure (g);
    }
}

// --------------------------------------------------------------------------------------------
void SynthEngine::snapshotParams() noexcept
{
    const int np = reg.size();
    for (int i = 0; i < np; ++i)
        if (auto* r = raw[(size_t) i])
            base[(size_t) i] = r->load (std::memory_order_relaxed);
}

void SynthEngine::prepareMatrix() noexcept
{
    int oldParams[kNumSlots];
    const int oldCount = numDests;
    for (int k = 0; k < numDests; ++k)
    {
        oldParams[k] = destParams[(size_t) k];
        destSlot[(size_t) destParams[(size_t) k]] = -1;
    }

    numDests = 0;
    numAct = 0;
    audioMods = false;
    for (int i = 0; i < kNumSlots; ++i)
    {
        const auto m = matrix.get (i);
        if (m.src <= msNone || m.src >= kNumModSrc || m.dest < 0 || m.dest >= reg.size()) continue;
        if (! reg.def (m.dest).modulatable || m.amount == 0.0f) continue;
        int d = destSlot[(size_t) m.dest];
        if (d < 0)
        {
            d = numDests++;
            destSlot[(size_t) m.dest] = d;
            destParams[(size_t) d] = m.dest;
        }
        act[(size_t) numAct++] = { m.src, juce::jlimit (0, kNumModSrc - 1, m.aux), d, m.amount, m.curve, m.bipolar,
                                   reg.def (m.dest).voiceLevel };
        if (reg.def (m.dest).voiceLevel && (m.src >= msAudioA || m.aux >= msAudioA)) audioMods = true;
    }

    for (int k = 0; k < numDests; ++k)
    {
        const int p = destParams[(size_t) k];
        baseNorm[(size_t) p] = reg.def (p).toNorm (base[(size_t) p]);
    }

    for (int k = 0; k < oldCount; ++k)
        if (destSlot[(size_t) oldParams[k]] < 0)
            display.modNorm[(size_t) oldParams[k]].store (-1.0f, std::memory_order_relaxed);
}

float SynthEngine::shapeSource (float x, float curve) const noexcept
{
    return tensionCurve (clamp01 (x), curve);
}

// --------------------------------------------------------------------------------------------
void SynthEngine::handleMidi (const juce::MidiMessage& m) noexcept
{
    if (m.isNoteOn())
        keyOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        keyOff (m.getNoteNumber());
    else if (m.isPitchWheel())
    {
        bend = clampf ((float) (m.getPitchWheelValue() - 8192) / 8191.0f, -1.0f, 1.0f);
        display.pitchBend.store (bend, std::memory_order_relaxed);
    }
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        const float val = (float) m.getControllerValue() / 127.0f;
        if (cc == 1) { modWheel = val; display.modWheel.store (val, std::memory_order_relaxed); }
        else if (cc == 64)
        {
            const bool down = val >= 0.5f;
            if (sustainPedal && ! down)
            {
                for (auto& v : voices)
                    if (v.active && v.sustained && ! v.released) releaseVoice (v);
            }
            sustainPedal = down;
        }
        else if (cc == 120 || cc == 123)
            allNotesOff();
    }
    else if (m.isChannelPressure())
        aftertouch = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())
    {
        const float val = (float) m.getAfterTouchValue() / 127.0f;
        for (auto& v : voices)
            if (v.active && v.note == m.getNoteNumber()) v.polyAt = val;
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        allNotesOff();
}

void SynthEngine::keyOn (int note, float vel) noexcept
{
    if (note < 0 || note > 127) return;
    if (! keyHeld[note]) { keyHeld[note] = true; ++heldKeys; }
    display.lastNote.store (note);
    if (base[(size_t) reg.idx().g.arpOn] >= 0.5f)
        arp.keyDown (note, vel, base[(size_t) reg.idx().g.arpHold] >= 0.5f);
    else
        startNote (note, vel);
}

void SynthEngine::keyOff (int note) noexcept
{
    if (note < 0 || note > 127) return;
    if (keyHeld[note]) { keyHeld[note] = false; --heldKeys; }
    if (base[(size_t) reg.idx().g.arpOn] >= 0.5f)
        arp.keyUp (note, base[(size_t) reg.idx().g.arpHold] >= 0.5f);
    else
        stopNote (note);
}

Voice* SynthEngine::newestVoice() noexcept
{
    Voice* best = nullptr;
    for (auto& v : voices)
        if (v.active && ! v.stealing && (best == nullptr || v.order > best->order))
            best = &v;
    return best;
}

Voice* SynthEngine::allocateVoice() noexcept
{
    const auto& g = reg.idx().g;
    const bool mono = base[(size_t) g.mono] >= 0.5f;
    const int poly = mono ? 1 : juce::jlimit (1, kMaxVoices, (int) std::lround (base[(size_t) g.poly]));

    int count = 0;
    Voice* oldestReleased = nullptr;
    Voice* oldest = nullptr;
    for (auto& v : voices)
    {
        if (! v.active || v.stealing) continue;
        ++count;
        if (v.released && (oldestReleased == nullptr || v.order < oldestReleased->order)) oldestReleased = &v;
        if (oldest == nullptr || v.order < oldest->order) oldest = &v;
    }

    while (count >= poly)
    {
        Voice* victim = oldestReleased != nullptr ? oldestReleased : oldest;
        if (victim == nullptr) break;
        victim->stealing = true;
        victim->fadeStep = 1.0f / (0.004f * sr);
        display.noteOn[(size_t) victim->note].store (false);
        --count;
        // find next victim if still over the limit (poly was lowered)
        oldestReleased = nullptr; oldest = nullptr;
        for (auto& v : voices)
        {
            if (! v.active || v.stealing) continue;
            if (v.released && (oldestReleased == nullptr || v.order < oldestReleased->order)) oldestReleased = &v;
            if (oldest == nullptr || v.order < oldest->order) oldest = &v;
        }
    }

    for (auto& v : voices)
        if (! v.active) return &v;

    Voice* o = nullptr;
    for (auto& v : voices)
        if (v.stealing && (o == nullptr || v.order < o->order)) o = &v;
    if (o == nullptr) o = &voices[0];
    o->active = false;
    return o;
}

void SynthEngine::startVoice (Voice& v, int note, float vel, float fromPitch) noexcept
{
    const auto& ix = reg.idx();
    v.active = true;
    v.released = false;
    v.stealing = false;
    v.sustained = false;
    v.note = note;
    v.vel = vel;
    v.rnd = v.rng.next01();
    v.polyAt = 0.0f;
    v.order = ++orderCounter;
    v.pitch = fromPitch;
    v.targetPitch = (float) note;
    v.fade = 1.0f;
    v.fadeStep = 0.0f;
    v.outL = v.outR = -1.0f;

    const float analog = base[(size_t) ix.g.analog];
    for (int o = 0; o < kNumOsc; ++o) v.analogPitch[o] = v.rng.nextBi() * analog * 0.15f;
    v.analogCut = std::exp2 (v.rng.nextBi() * analog * 0.2f);

    std::fill (v.off, v.off + kNumSlots, 0.0f);

    for (int e = 0; e < kNumEnvs; ++e)
    {
        const auto& ei = ix.env[(size_t) e];
        auto b = [&] (int i) { return base[(size_t) i]; };
        v.env[e].set (b (ei.delay), b (ei.attack), b (ei.hold), b (ei.decay), b (ei.sustain), b (ei.release),
                      b (ei.aCurve), b (ei.dCurve), b (ei.rCurve), sr, b (ix.vx.envExp[(size_t) e]) >= 0.5f);
        v.env[e].noteOn (false);
    }

    for (int l = 0; l < kNumLfos; ++l)
    {
        v.lfo[l].reset (base[(size_t) ix.lfo[(size_t) l].phase]);
        v.lfoGain[l] = 1.0f;
    }

    {
        const ParamView spv { base.data(), baseNorm.data(), destSlot.data(), v.off, &reg.def (0) };
        for (int o = 0; o < kNumOsc; ++o)
        {
            const auto& oi = ix.osc[(size_t) o];
            OscBlock ob = makeOscBlock (spv, v, o);
            Osc::noteOn (v.osc[o], ob, base[(size_t) oi.phase], base[(size_t) oi.phaseRand], base[(size_t) oi.retrig] >= 0.5f);
        }
    }
    modx.voiceStart (v.modv, note, vel);
    physical.noteOn (note, vel);
    v.sub.phase = 0.0f;

    for (int f = 0; f < kNumFilters; ++f)
    {
        v.filt[f].reset();
        v.lastFc[f] = -1.0f;
    }
    std::fill (std::begin (v.lastWave), std::end (v.lastWave), 0.0f);
    std::fill (std::begin (v.lastFilt), std::end (v.lastFilt), 0.0f);
    for (auto& m : v.mono) std::fill (m, m + kBlock, 0.0f);
    for (auto& s : v.src) s = 0.0f;

    display.noteOn[(size_t) note].store (true);
}

void SynthEngine::releaseVoice (Voice& v) noexcept
{
    v.released = true;
    v.sustained = false;
    for (auto& e : v.env) e.noteOff();
    display.noteOn[(size_t) v.note].store (false);
}

void SynthEngine::startNote (int note, float vel) noexcept
{
    const auto& g = reg.idx().g;
    const bool mono = base[(size_t) g.mono] >= 0.5f;
    const bool legato = base[(size_t) g.legato] >= 0.5f;
    const float glide = base[(size_t) g.glide];
    const bool glideAlways = (int) std::lround (base[(size_t) g.glideMode]) == 0;
    const bool anyHeld = stackSize > 0;

    float from = (float) note;
    if (glide > 0.0005f && lastPitch >= 0.0f && (glideAlways || anyHeld))
        from = lastPitch;

    // note stack (for mono note priority)
    {
        int w = 0;
        for (int i = 0; i < stackSize; ++i)
            if (noteStack[i] != note) { noteStack[w] = noteStack[i]; stackVel[w] = stackVel[i]; ++w; }
        stackSize = w;
        if (stackSize < 32) { noteStack[stackSize] = note; stackVel[stackSize] = vel; ++stackSize; }
    }

    if (mono)
    {
        Voice* v = newestVoice();
        if (v != nullptr)
        {
            // keep a single voice in mono mode
            for (auto& o : voices)
                if (&o != v && o.active && ! o.stealing) { o.stealing = true; o.fadeStep = 1.0f / (0.004f * sr); }

            display.noteOn[(size_t) v->note].store (false);
            if (legato && anyHeld && ! v->released)
            {
                v->note = note;
                v->targetPitch = (float) note;
                if (glide <= 0.0005f) v->pitch = (float) note;
            }
            else
            {
                const auto& ix = reg.idx();
                v->note = note;
                v->vel = vel;
                v->released = false;
                v->sustained = false;
                v->targetPitch = (float) note;
                if (! (glide > 0.0005f && (glideAlways || anyHeld))) v->pitch = (float) note;
                v->order = ++orderCounter;
                for (auto& e : v->env) e.noteOn (true);
                for (int l = 0; l < kNumLfos; ++l)
                    if ((int) std::lround (base[(size_t) ix.lfo[(size_t) l].mode]) != 0)
                        v->lfo[l].reset (base[(size_t) ix.lfo[(size_t) l].phase]);
            }
            display.noteOn[(size_t) note].store (true);
        }
        else
        {
            v = allocateVoice();
            startVoice (*v, note, vel, from);
        }
    }
    else
    {
        for (auto& v : voices)
            if (v.active && ! v.stealing && ! v.released && v.note == note)
            {
                v.stealing = true;
                v.fadeStep = 1.0f / (0.004f * sr);
            }
        Voice* v = allocateVoice();
        startVoice (*v, note, vel, from);
    }
    lastPitch = (float) note;
}

void SynthEngine::stopNote (int note) noexcept
{
    const auto& g = reg.idx().g;
    const bool mono = base[(size_t) g.mono] >= 0.5f;

    {
        int w = 0;
        for (int i = 0; i < stackSize; ++i)
            if (noteStack[i] != note) { noteStack[w] = noteStack[i]; stackVel[w] = stackVel[i]; ++w; }
        stackSize = w;
    }

    if (mono)
    {
        Voice* v = newestVoice();
        if (v == nullptr || v->note != note || v->released) return;
        if (stackSize > 0)
        {
            const int prev = noteStack[stackSize - 1];
            const float glide = base[(size_t) g.glide];
            const bool legato = base[(size_t) g.legato] >= 0.5f;
            display.noteOn[(size_t) v->note].store (false);
            v->note = prev;
            v->targetPitch = (float) prev;
            if (glide <= 0.0005f) v->pitch = (float) prev;
            if (! legato)
            {
                v->vel = stackVel[stackSize - 1];
                for (auto& e : v->env) e.noteOn (true);
            }
            display.noteOn[(size_t) prev].store (true);
            lastPitch = (float) prev;
        }
        else if (sustainPedal)
            v->sustained = true;
        else
            releaseVoice (*v);
        return;
    }

    for (auto& v : voices)
        if (v.active && ! v.released && ! v.stealing && v.note == note)
        {
            if (sustainPedal) v.sustained = true;
            else releaseVoice (v);
        }
}

void SynthEngine::runArp() noexcept
{
    const auto& g = reg.idx().g;
    const bool on = base[(size_t) g.arpOn] >= 0.5f;
    const bool hold = base[(size_t) g.arpHold] >= 0.5f;
    Arp::Event ev[48];
    int num = 0;

    if (arpWasOn && ! on)
    {
        arp.stopAll (ev, num);
        arp.reset();
        for (int i = 0; i < num; ++i) stopNote (ev[i].note);
        // keys still held start sounding normally
        for (int nn = 0; nn < 128; ++nn)
            if (keyHeld[nn]) startNote (nn, 0.8f);
        num = 0;
    }
    else if (! arpWasOn && on)
    {
        arp.reset();
        for (int nn = 0; nn < 128; ++nn)
            if (keyHeld[nn]) { stopNote (nn); arp.keyDown (nn, 0.8f, hold); }
    }
    if (arpHoldWas && ! hold) arp.holdReleased();
    arpWasOn = on;
    arpHoldWas = hold;
    if (! on) return;

    const double bpm = host.bpm > 1.0 ? host.bpm : 120.0;
    const double stepSamples = TempoDiv::beats ((int) std::lround (base[(size_t) g.arpRate])) * 60.0 / bpm * sampleRate;
    num = arp.poll (ev, stepSamples, base[(size_t) g.arpGate], base[(size_t) g.arpSwing],
                    (int) std::lround (base[(size_t) g.arpMode]), (int) std::lround (base[(size_t) g.arpOct]),
                    (int) std::lround (base[(size_t) g.arpVel]));
    for (int i = 0; i < num; ++i)
    {
        if (ev[i].on) startNote (ev[i].note, ev[i].vel);
        else stopNote (ev[i].note);
    }
}

// --------------------------------------------------------------------------------------------
void SynthEngine::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, const HostInfo& h) noexcept
{
    juce::ScopedNoDenormals noDenormals;
    UserTables::Reader scope (imports);
    host = h;
    if (host.bpm < 1.0) host.bpm = 120.0;
    snapshotParams();
    prepareMatrix();

    const int total = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() == 0 || total == 0) return;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float scratchR[kBlock];

    auto it = midi.cbegin();
    const auto end = midi.cend();
    int pos = 0;
    while (pos < total)
    {
        while (it != end)
        {
            const auto md = *it;
            if (md.samplePosition > pos) break;
            handleMidi (md.getMessage());
            ++it;
        }

        blockPos = pos;
        blockPpq = host.ppq + (double) pos / sampleRate * host.bpm / 60.0;
        runArp();

        int n = std::min (kBlock, total - pos);
        if (it != end) n = std::min (n, (*it).samplePosition - pos);
        if (base[(size_t) reg.idx().g.arpOn] >= 0.5f) n = std::min (n, arp.samplesToNext());
        n = std::max (1, std::min (n, total - pos));

        renderSubBlock (L + pos, R != nullptr ? R + pos : scratchR, n);
        if (base[(size_t) reg.idx().g.arpOn] >= 0.5f) arp.advance (n);
        pos += n;
    }

    display.voices.store (voicesSounding, std::memory_order_relaxed);
}

void SynthEngine::renderSubBlock (float* outL, float* outR, int n) noexcept
{
    const auto& ix = reg.idx();
    const float dt = (float) n / sr;
    const ParamDef* defs = &reg.def (0);

    bendSmooth += (bend - bendSmooth) * (1.0f - std::exp (-dt / 0.006f));

    // ---------------- global sources ----------------
    Voice* nv = newestVoice();
    for (int s = 0; s < kNumModSrc; ++s) gsrc[s] = nv != nullptr ? nv->src[s] : 0.0f;
    float gLfoGain[kNumLfos];
    for (int l = 0; l < kNumLfos; ++l)
    {
        const bool free = (int) std::lround (base[(size_t) ix.lfo[(size_t) l].mode]) == 0;
        if (free) gsrc[msLfo1 + l] = globalLfoVal[l];
        gLfoGain[l] = free ? 1.0f : (nv != nullptr ? nv->lfoGain[l] : 0.0f);
    }
    for (int o = 0; o < kNumOrbits; ++o) gsrc[msOrb1 + o] = orbits[o].out;
    for (int m = 0; m < kNumMacros; ++m) gsrc[msMacro1 + m] = base[(size_t) ix.macro[(size_t) m]];
    gsrc[msModWheel] = modWheel;
    gsrc[msPitchBend] = 0.5f + 0.5f * bendSmooth;
    gsrc[msAftertouch] = nv != nullptr ? std::max (aftertouch, nv->polyAt) : aftertouch;
    gsrc[msConst] = 1.0f;
    gsrc[msNone] = 0.0f;
    modx.writeGlobalSources (gsrc);

    auto globalPass = [&]
    {
        std::fill (globalOff, globalOff + kNumSlots, 0.0f);
        for (int a = 0; a < numAct; ++a)
        {
            const auto& s = act[(size_t) a];
            float x = shapeSource (gsrc[s.src], s.curve);
            if (s.bipolar) x = 2.0f * x - 1.0f;
            if (s.src >= msLfo1 && s.src <= msLfo8) x *= gLfoGain[s.src - msLfo1];
            if (s.aux != msNone) x *= gsrc[s.aux];
            globalOff[s.d] += x * s.amount;
        }
    };
    globalPass();
    {
        // macros are modulation nodes: a modulated macro passes its modulated value on, so sources
        // can be summed, scaled and fanned out through a macro (one level deep, no feedback)
        bool nodes = false;
        for (int m = 0; m < kNumMacros; ++m)
        {
            const int mp = ix.macro[(size_t) m];
            const int d = destSlot[(size_t) mp];
            if (d >= 0 && globalOff[d] != 0.0f)
            {
                gsrc[msMacro1 + m] = clamp01 (baseNorm[(size_t) mp] + globalOff[d]);
                nodes = true;
            }
        }
        if (nodes) globalPass();
    }
    const ParamView gpv { base.data(), baseNorm.data(), destSlot.data(), globalOff, defs };

    // ---------------- free-running LFOs ----------------
    for (int l = 0; l < kNumLfos; ++l)
    {
        const auto& li = ix.lfo[(size_t) l];
        if (gpv.geti (li.mode) != 0) continue;
        const bool sync = gpv.on (li.sync);
        const double beats = TempoDiv::beats (gpv.geti (li.div)) / syncSpeed (gpv.get (ix.vx.lfoSpeed[(size_t) l]));
        const double freq = sync ? host.bpm / 60.0 / beats : (double) gpv.get (li.rate);
        if (sync && host.playing)
        {
            double ph = blockPpq / beats + (double) gpv.get (li.phase);
            ph -= std::floor (ph);
            globalLfo[l].phase = ph;
        }
        globalLfo[l].chaos = gpv.get (ix.modx.lfoChaos[(size_t) l]);
        globalLfoVal[l] = globalLfo[l].advance (gpv.geti (li.type), lfoShapes.table (l), freq, dt, false, gpv.get (li.smooth));
        gsrc[msLfo1 + l] = globalLfoVal[l];
    }

    // ---------------- orbits ----------------
    {
        const float gravity = gpv.get (ix.g.orbitGravity);
        const int lock = gpv.geti (ix.g.orbitLock);
        auto freqOf = [&] (int k) -> double
        {
            const auto& q = ix.orbit[(size_t) k];
            return gpv.on (q.sync) ? host.bpm / 60.0 / TempoDiv::beats (gpv.geti (q.div)) : (double) gpv.get (q.rate);
        };
        for (int o = 0; o < kNumOrbits; ++o)
        {
            const auto& oi = ix.orbit[(size_t) o];
            double freq = lock == 0 ? freqOf (o) : freqOf (0) / (double) orbitLockRatio (lock, o);
            freq *= (double) gravity;
            const bool synced = lock == 0 ? gpv.on (oi.sync) : gpv.on (ix.orbit[0].sync);
            if (synced && host.playing)
            {
                double ph = (blockPpq + (double) n / sampleRate * host.bpm / 60.0) * 60.0 / host.bpm * freq;
                orbitPhase[o] = ph - std::floor (ph);
            }
            else
            {
                orbitPhase[o] += freq * (double) dt;
                orbitPhase[o] -= std::floor (orbitPhase[o]);
            }
            auto& ob = orbits[o];
            ob.phase = orbitPhase[o];
            ob.compute (gpv.get (oi.ecc), gpv.get (oi.tilt), gpv.get (oi.phase), gpv.get (oi.size), gpv.geti (oi.out));
            const bool e = ob.eclipse > 0.5f;
            if (e && ! inEclipse[o]) display.eclipses.fetch_add (1, std::memory_order_relaxed);
            inEclipse[o] = e;
            gsrc[msOrb1 + o] = ob.out;
        }
    }

    // ---------------- extra modulators ----------------
    modx.advanceGlobal (gpv, gsrc, dt, host.bpm, blockPpq, host.playing);

    // ---------------- voices ----------------
    std::fill (mixL, mixL + n, 0.0f);
    std::fill (mixR, mixR + n, 0.0f);
    for (auto& chain : sendMix) for (auto& side : chain) std::fill (side, side + n, 0.0f);
    int sounding = 0, numNotes = 0;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        if (audioMods) // the sound modulates itself: follow it in short steps
            for (int at = 0; at < n && v.active; at += 4) renderVoice (v, std::min (4, n - at), at);
        else renderVoice (v, n);
        ++sounding;
        if (v.active && ! v.released && ! v.stealing && numNotes < 8)
            noteHz[numNotes++] = noteToHz (v.pitch);
    }
    voicesSounding = sounding;

    // ---------------- shared resonant body ----------------
    physical.process (mixL, mixR, n, gpv);

    // ---------------- FX ----------------
    FxContext ctx;
    ctx.sr = sr;
    ctx.bpm = host.bpm;
    ctx.ppq = blockPpq;
    ctx.playing = host.playing;
    ctx.noteHz = noteHz;
    ctx.numNotes = numNotes;
    fx.process (mixL, mixR, n, gpv, ctx, sendMix);

    // ---------------- master + limiter ----------------
    const float masterDb = gpv.get (ix.g.master);
    const float master = masterDb <= -47.9f ? 0.0f : dbToGain (masterDb);
    const bool limit = gpv.on (ix.g.limiter);
    const float rel = 1.0f - std::exp (-1.0f / (0.12f * sr));
    float pkL = 0.0f, pkR = 0.0f, energy = 0.0f;
    int w = display.scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        float l = mixL[i] * master;
        float r = mixR[i] * master;
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; }
        if (limit)
        {
            const float pk = std::max (std::abs (l), std::abs (r));
            limGain += (1.0f - limGain) * rel;
            if (pk * limGain > 0.98f) limGain = 0.98f / pk;
            l *= limGain;
            r *= limGain;
        }
        l = clampf (l, -1.5f, 1.5f);
        r = clampf (r, -1.5f, 1.5f);
        outL[i] = l;
        outR[i] = r;
        pkL = std::max (pkL, std::abs (l));
        pkR = std::max (pkR, std::abs (r));
        energy += l * l + r * r;
        display.scope[(size_t) w] = 0.5f * (l + r);
        w = (w + 1) & (EngineDisplay::kScopeSize - 1);
    }
    display.scopeWrite.store (w, std::memory_order_release);

    peakHoldL = std::max (pkL, peakHoldL * std::exp (-dt / 0.3f));
    peakHoldR = std::max (pkR, peakHoldR * std::exp (-dt / 0.3f));
    display.peakL.store (peakHoldL, std::memory_order_relaxed);
    display.peakR.store (peakHoldR, std::memory_order_relaxed);
    const float rms = std::sqrt (energy / (2.0f * (float) n));
    energySmooth += (rms - energySmooth) * (1.0f - std::exp (-dt / 0.08f));
    modx.mixOutput (rms);
    display.energy.store (energySmooth, std::memory_order_relaxed);

    // ---------------- display ----------------
    for (int l = 0; l < kNumLfos; ++l)
    {
        const bool free = gpv.geti (ix.lfo[(size_t) l].mode) == 0;
        const float v = free ? globalLfoVal[l] : (nv != nullptr ? nv->src[msLfo1 + l] : 0.5f);
        const double ph = free ? globalLfo[l].phase : (nv != nullptr ? nv->lfo[l].phase : 0.0);
        display.lfoValue[(size_t) l].store (v, std::memory_order_relaxed);
        display.lfoPhase[(size_t) l].store ((float) ph, std::memory_order_relaxed);
    }
    for (int e = 0; e < kNumEnvs; ++e)
        display.envValue[(size_t) e].store (nv != nullptr ? nv->src[msEnv1 + e] : 0.0f, std::memory_order_relaxed);
    for (int o = 0; o < kNumOrbits; ++o)
    {
        display.orbX[(size_t) o].store (orbits[o].sx, std::memory_order_relaxed);
        display.orbY[(size_t) o].store (orbits[o].sy, std::memory_order_relaxed);
        display.orbZ[(size_t) o].store (orbits[o].z, std::memory_order_relaxed);
        display.orbEclipse[(size_t) o].store (orbits[o].eclipse, std::memory_order_relaxed);
        display.orbOut[(size_t) o].store (orbits[o].out, std::memory_order_relaxed);
    }

    Voice* dv = newestVoice();
    const ParamView vpv { base.data(), baseNorm.data(), destSlot.data(), dv != nullptr ? dv->off : globalOff, defs };
    for (int o = 0; o < kNumOsc; ++o)
        display.wtPos[(size_t) o].store (dv && vpv.geti (ix.osc[(size_t) o].engine) == engSpectral
                                          ? dv->osc[o].spec.pos : vpv.get (ix.osc[(size_t) o].pos), std::memory_order_relaxed);
    for (int k = 0; k < numDests; ++k)
    {
        const int p = destParams[(size_t) k];
        const float v = defs[p].voiceLevel ? (dv != nullptr ? vpv.norm (p) : gpv.norm (p)) : gpv.norm (p);
        display.modNorm[(size_t) p].store (v, std::memory_order_relaxed);
    }
}

OscBlock SynthEngine::makeOscBlock (const ParamView& pv, const Voice& v, int o) noexcept
{
    const auto& oi = reg.idx().osc[(size_t) o];
    OscBlock b;
    b.engine = pv.geti (oi.engine);
    b.basic = wtBank->get (0);
    b.fine = pv.on (reg.idx().vx.oscFine);
    if (b.engine == engWavetable || b.engine == engFm || b.engine == engSpectral)
        b.wt = lookup (pv.geti (oi.table));
    b.pos = pv.get (oi.pos);
    b.warp1 = pv.geti (oi.warp1);
    b.warp1Amt = pv.get (oi.warp1Amt);
    b.warp2 = pv.geti (oi.warp2);
    b.warp2Amt = pv.get (oi.warp2Amt);
    if (b.warp1Amt <= 0.0001f && ! warpActsAtZero (b.warp1)) b.warp1 = wOff;
    if (b.warp2Amt <= 0.0001f && ! warpActsAtZero (b.warp2)) b.warp2 = wOff;
    b.level = pv.get (oi.level);
    b.pan = pv.get (oi.pan);
    b.uni = pv.geti (oi.uni);
    b.uniMode = pv.geti (oi.uniMode);
    b.detune = pv.get (oi.detune);
    b.blend = pv.get (oi.blend);
    b.width = pv.get (oi.width);
    b.driftCents = pv.get (oi.drift) * 30.0f + base[(size_t) reg.idx().g.analog] * 6.0f;
    b.anShape = pv.get (oi.anShape);
    b.anPw = pv.get (oi.anPw);
    b.fmRatio = pv.get (oi.fmRatio);
    b.fmIndex = pv.get (oi.fmIndex);
    b.fmFb = pv.get (oi.fmFb);
    b.fmWave = pv.geti (oi.fmWave);
    b.addPartials = pv.geti (oi.addPartials);
    b.addTilt = pv.get (oi.addTilt);
    b.addOddEven = pv.get (oi.addOddEven);
    b.addStretch = pv.get (oi.addStretch);
    b.addFormant = pv.get (oi.addFormant);
    b.addFWidth = pv.get (oi.addFWidth);
    b.addFAmt = pv.get (oi.addFAmt);
    b.addComb = pv.get (oi.addComb);
    b.addCombF = pv.get (oi.addCombF);
    b.addShimmer = pv.get (oi.addShimmer);
    if (b.engine == engGranular)
    {
        const int src = pv.geti (oi.grSrc);
        b.grain = src == 0 ? userSample[(size_t) o].load (std::memory_order_acquire) : grBank->get (src);
        b.grPos = pv.get (oi.grPos);
        b.grSize = pv.get (oi.grSize);
        b.grDensity = pv.get (oi.grDensity);
        b.grSpray = pv.get (oi.grSpray);
        b.grScan = pv.get (oi.grScan);
        b.grPitchRand = pv.get (oi.grPitchRand);
        b.grShape = pv.get (oi.grShape);
        b.grReverse = pv.get (oi.grReverse);
        b.grStereo = pv.get (oi.grStereo);
        if (b.grain != nullptr && ! b.grain->zones.empty())
        {
            const auto* z = b.grain->zoneFor (v.note, (int) std::lround (v.vel * 127.0f));
            if (z != nullptr) b.grain = z->source.get(); else b.level = 0.0f;
        }
    }
    if (b.engine == engGranular && (b.grPlay = pv.geti (reg.idx().vx.grPlay[(size_t) o])) > 0)
    {
        const auto& vx = reg.idx().vx;
        const auto oo = (size_t) o;
        b.smpStart = pv.get (vx.smpStart[oo]);
        b.smpEnd = pv.get (vx.smpEnd[oo]);
        b.smpLoop = pv.geti (vx.smpLoop[oo]);
        b.smpLoopStart = pv.get (vx.smpLoopStart[oo]);
        b.smpLoopEnd = pv.get (vx.smpLoopEnd[oo]);
        b.smpRoot = pv.get (vx.smpRoot[oo]) + (b.grain != nullptr ? b.grain->rootNote - 60.0f : 0.0f);
        b.smpTrack = pv.on (vx.smpTrack[oo]);
        b.smpReverse = pv.on (vx.smpReverse[oo]);
    }
    if (b.engine == engSample)
    {
        const auto& vx = reg.idx().vx;
        const auto oo = (size_t) o;
        const int src = pv.geti (oi.grSrc);
        b.grain = src == 0 ? userSample[oo].load (std::memory_order_acquire) : grBank->get (src);
        b.smpStart = pv.get (vx.smpStart[oo]);
        b.smpEnd = pv.get (vx.smpEnd[oo]);
        b.smpLoop = pv.geti (vx.smpLoop[oo]);
        b.smpLoopStart = pv.get (vx.smpLoopStart[oo]);
        b.smpLoopEnd = pv.get (vx.smpLoopEnd[oo]);
        b.smpFade = pv.get (vx.smpFade[oo]);
        b.smpRoot = pv.get (vx.smpRoot[oo]);
        b.smpTrack = pv.on (vx.smpTrack[oo]);
        b.smpReverse = pv.on (vx.smpReverse[oo]);
        if (b.grain != nullptr && ! b.grain->zones.empty())
        {
            // a multisampled instrument: the key and velocity choose the recording
            const float vel = v.vel;
            if (const auto* z = b.grain->zoneFor (v.note + (int) std::lround (12.0f * pv.get (oi.oct) + pv.get (oi.semi) + pv.get (vx.smpZone[oo])), (int) std::lround (vel * 127.0f)))
            {
                b.grain = z->source.get();
                b.smpRoot += b.grain->rootNote - 60.0f;
                b.level *= z->gain * (1.0f - z->velTrack * (1.0f - vel * vel));
                if (b.smpLoop == 0 && z->loopEnd > z->loopStart)
                {
                    b.smpLoop = 1;
                    b.smpLoopStart = z->loopStart;
                    b.smpLoopEnd = z->loopEnd;
                    b.smpFade = z->loopFade;
                }
            }
            else b.level = 0.0f;
        }
        if (const int slice = pv.geti (vx.smpSlice[oo]); slice > 0 && b.grain != nullptr && ! b.grain->slices.empty())
        {
            // each key from the root up plays the next slice at its own speed
            const auto& cuts = b.grain->slices;
            const int k = v.note - (int) std::lround (b.smpRoot), count = (int) cuts.size();
            const float last = (float) std::max (1, b.grain->length() - 1);
            if (k < 0 || k >= count) b.level = 0.0f;
            else
            {
                b.smpStart = (float) cuts[(size_t) k] / last;
                b.smpEnd = slice == 1 && k + 1 < count ? (float) cuts[(size_t) (k + 1)] / last : 1.0f;
            }
            b.smpLoop = 0;
            b.smpTrack = false;
        }
    }
    if (const auto& vx = reg.idx().vx; (float) v.note < pv.get (vx.keyLo[(size_t) o]) || (float) v.note > pv.get (vx.keyHi[(size_t) o]))
        b.level = 0.0f;
    b.velocity = v.vel;
    b.note = v.note;
    if (b.engine == engModal)
    {
        Physical::fill (pv, o, b.phys);
        b.phys.gate = ! v.released && ! v.stealing;
    }
    if (b.engine == engChaos || b.engine == engSpectral)
        Spectral::fill (pv, o, spectral, b.spec);
    if (b.engine == engSpectral)
        b.spec.target = lookup (pv.geti (reg.idx().spec.osc[(size_t) o].spBTable));
    return b;
}

void SynthEngine::renderVoice (Voice& v, int n, int at) noexcept
{
    const auto& ix = reg.idx();
    const float dt = (float) n / sr;
    const ParamDef* defs = &reg.def (0);
    const ParamView vpv { base.data(), baseNorm.data(), destSlot.data(), v.off, defs };

    // ---------------- glide ----------------
    if (v.pitch != v.targetPitch)
    {
        const float glide = base[(size_t) ix.g.glide];
        if (glide <= 0.0005f) v.pitch = v.targetPitch;
        else
        {
            v.pitch += (v.targetPitch - v.pitch) * (1.0f - std::exp (-dt / (glide * 0.35f)));
            if (std::abs (v.targetPitch - v.pitch) < 0.002f) v.pitch = v.targetPitch;
        }
    }

    // ---------------- sources ----------------
    float* s = v.src;
    for (int k = msOrb1; k <= msOrb4; ++k) s[k] = gsrc[k];
    for (int k = msMacro1; k <= msMacro8; ++k) s[k] = gsrc[k];
    s[msModWheel] = gsrc[msModWheel];
    s[msPitchBend] = gsrc[msPitchBend];
    s[msAftertouch] = std::max (aftertouch, v.polyAt);
    s[msConst] = 1.0f;
    s[msNone] = 0.0f;
    s[msVelocity] = v.vel;
    s[msNote] = (float) v.note / 127.0f;
    s[msRandom] = v.rnd;
    s[msGate] = (v.released || v.stealing) ? 0.0f : 1.0f;

    for (int e = 0; e < kNumEnvs; ++e)
    {
        const auto& ei = ix.env[(size_t) e];
        v.env[e].set (vpv.get (ei.delay), vpv.get (ei.attack), vpv.get (ei.hold), vpv.get (ei.decay), vpv.get (ei.sustain),
                      vpv.get (ei.release), vpv.get (ei.aCurve), vpv.get (ei.dCurve), vpv.get (ei.rCurve), sr,
                      vpv.on (ix.vx.envExp[(size_t) e]));
    }
    for (int i = 0; i < n; ++i) ampBuf[i] = v.env[0].next();
    s[msEnv1] = ampBuf[n - 1];
    for (int e = 1; e < kNumEnvs; ++e) s[msEnv1 + e] = v.env[e].nextN (n);

    for (int l = 0; l < kNumLfos; ++l)
    {
        const auto& li = ix.lfo[(size_t) l];
        const int mode = vpv.geti (li.mode);
        if (mode == 0)
        {
            s[msLfo1 + l] = gsrc[msLfo1 + l];
            v.lfoGain[l] = 1.0f;
            continue;
        }
        const bool sync = vpv.on (li.sync);
        const double freq = sync ? host.bpm / 60.0 / TempoDiv::beats (vpv.geti (li.div)) * syncSpeed (vpv.get (ix.vx.lfoSpeed[(size_t) l])) : (double) vpv.get (li.rate);
        v.lfo[l].chaos = vpv.get (ix.modx.lfoChaos[(size_t) l]);
        s[msLfo1 + l] = v.lfo[l].advance (vpv.geti (li.type), lfoShapes.table (l), freq, dt, mode == 2, vpv.get (li.smooth));
        const float del = vpv.get (li.delay), rise = vpv.get (li.rise);
        const float age = v.lfo[l].age;
        v.lfoGain[l] = age < del ? 0.0f : (rise > 0.001f ? clamp01 ((age - del) / rise) : 1.0f);
    }

    modx.voiceSources (v.modv, s, gsrc, vpv, dt);
    for (int k = 0; k < 6; ++k) s[msAudioA + k] = 0.5f + 0.5f * v.lastWave[k];
    for (int k = 0; k < 2; ++k) s[msAudioFilt1 + k] = 0.5f + 0.5f * v.lastFilt[k];

    // ---------------- voice modulation ----------------
    std::fill (v.off, v.off + kNumSlots, 0.0f);
    for (int a = 0; a < numAct; ++a)
    {
        const auto& sl = act[(size_t) a];
        if (! sl.voiceDest) continue;
        float x = sl.src >= msAudioA ? s[sl.src] : shapeSource (s[sl.src], sl.curve);
        if (sl.bipolar) x = 2.0f * x - 1.0f;
        if (sl.src >= msLfo1 && sl.src <= msLfo8) x *= v.lfoGain[sl.src - msLfo1];
        if (sl.aux != msNone) x *= s[sl.aux];
        v.off[sl.d] += x * sl.amount;
    }

    // ---------------- generators ----------------
    alignas (16) float busL[4][kBlock];
    alignas (16) float busR[4][kBlock];
    bool used[4] = { false, false, false, false };
    auto useBus = [&] (int b)
    {
        if (! used[b])
        {
            std::fill (busL[b], busL[b] + n, 0.0f);
            std::fill (busR[b], busR[b] + n, 0.0f);
            used[b] = true;
        }
    };

    // where each source goes: its own route, a share to filter 2, and the two parallel effect chains
    alignas (16) float sendL[2][kBlock];
    alignas (16) float sendR[2][kBlock];
    bool sent[2] = { false, false };
    auto toSend = [&] (int c, const float* L, const float* R, float gain)
    {
        if (gain <= 0.0f) return;
        if (! sent[c])
        {
            std::fill (sendL[c], sendL[c] + n, 0.0f);
            std::fill (sendR[c], sendR[c] + n, 0.0f);
            sent[c] = true;
        }
        for (int i = 0; i < n; ++i) { sendL[c][i] += L[i] * gain; sendR[c][i] += R[i] * gain; }
    };
    auto isPlain = [&] (int source)
    {
        const auto s = (size_t) source;
        return vpv.get (ix.vx.main[s]) >= 1.0f && vpv.get (ix.vx.sendA[s]) <= 0.0f && vpv.get (ix.vx.sendB[s]) <= 0.0f
               && (source >= 6 || vpv.get (ix.vx.split[s]) <= 0.0f);
    };
    auto distribute = [&] (int source, int route, const float* L, const float* R)
    {
        const auto s = (size_t) source;
        const float level = vpv.get (ix.vx.main[s]);
        const float share = route == 0 ? vpv.get (ix.vx.split[s]) : 0.0f;
        const float a = level * (1.0f - share), b = level * share;
        if (a > 0.0f)
        {
            useBus (route);
            for (int i = 0; i < n; ++i) { busL[route][i] += L[i] * a; busR[route][i] += R[i] * a; }
        }
        if (b > 0.0f)
        {
            useBus (1);
            for (int i = 0; i < n; ++i) { busL[1][i] += L[i] * b; busR[1][i] += R[i] * b; }
        }
        toSend (0, L, R, vpv.get (ix.vx.sendA[s]));
        toSend (1, L, R, vpv.get (ix.vx.sendB[s]));
    };
    alignas (16) float partL[kBlock];
    alignas (16) float partR[kBlock];

    const auto& g = ix.g;
    const float bendSemis = bendSmooth >= 0.0f ? bendSmooth * base[(size_t) g.pbUp] : bendSmooth * base[(size_t) g.pbDown];
    const float voicePitch = v.pitch + bendSemis + base[(size_t) g.tune] * 0.01f + vpv.get (ix.vx.pitch);
    const Wavetable* basic = wtBank->get (0);

    // sub
    if (vpv.on (ix.sub.on))
    {
        const int oct = vpv.geti (ix.sub.oct);
        Sub::render (v.sub, basic, vpv.geti (ix.sub.shape), noteToHz (voicePitch + (float) (oct - 2) * 12.0f + vpv.get (reg.idx().vx.subCoarse)), sr, n, v.mono[4], vpv.on (reg.idx().vx.oscFine));
        const int route = juce::jlimit (0, 3, vpv.geti (ix.sub.route));
        float gl, gr;
        panGains (vpv.get (ix.sub.pan), gl, gr);
        const float lvl = vpv.get (ix.sub.level);
        gl *= lvl; gr *= lvl;
        if (! isPlain (4))
        {
            for (int i = 0; i < n; ++i) { partL[i] = v.mono[4][i] * gl; partR[i] = v.mono[4][i] * gr; }
            distribute (4, route, partL, partR);
        }
        else useBus (route);
        if (isPlain (4)) for (int i = 0; i < n; ++i) { busL[route][i] += v.mono[4][i] * gl; busR[route][i] += v.mono[4][i] * gr; }
    }
    else std::fill (v.mono[4], v.mono[4] + n, 0.0f);

    // noise
    if (vpv.on (ix.noise.on))
    {
        const float track = vpv.get (ix.noise.track);
        Noise::render (v.noise, vpv.geti (ix.noise.type), vpv.get (ix.noise.color), noteToHz (60.0f + (voicePitch - 60.0f) * track),
                       sr, n, v.mono[5]);
        const int route = juce::jlimit (0, 3, vpv.geti (ix.noise.route));
        float gl, gr;
        panGains (vpv.get (ix.noise.pan), gl, gr);
        const float lvl = vpv.get (ix.noise.level);
        gl *= lvl; gr *= lvl;
        if (! isPlain (5))
        {
            for (int i = 0; i < n; ++i) { partL[i] = v.mono[5][i] * gl; partR[i] = v.mono[5][i] * gr; }
            distribute (5, route, partL, partR);
        }
        else useBus (route);
        if (isPlain (5)) for (int i = 0; i < n; ++i) { busL[route][i] += v.mono[5][i] * gl; busR[route][i] += v.mono[5][i] * gr; }
    }
    else std::fill (v.mono[5], v.mono[5] + n, 0.0f);

    // oscillators
    for (int o = 0; o < kNumOsc; ++o)
    {
        const auto& oi = ix.osc[(size_t) o];
        if (! vpv.on (oi.on)) { std::fill (v.mono[o], v.mono[o] + n, 0.0f); continue; }
        OscBlock ob = makeOscBlock (vpv, v, o);
        // stepped modulation stays inside the range of the Octave and Semi knobs
        const float oct = (float) vpv.geti (oi.oct), semi = (float) vpv.geti (oi.semi);
        const float octs = juce::jlimit (std::min (-4.0f, oct), std::max (4.0f, oct), oct + std::floor (vpv.get (ix.vx.octStep[(size_t) o]) + 0.5f));
        const float semis = juce::jlimit (std::min (-12.0f, semi), std::max (12.0f, semi), semi + std::floor (vpv.get (ix.vx.semiStep[(size_t) o]) + 0.5f));
        ob.pitch = voicePitch + octs * 12.0f + semis + vpv.get (oi.fine) * 0.01f
                 + vpv.get (oi.coarse) + v.analogPitch[o];
        const int ms = vpv.geti (oi.modSrc);
        const float* modBuf = (ms >= 6 || ms == o || ms < 0) ? nullptr : v.mono[ms];
        const int ms2 = vpv.geti (ix.vx.warpSrc2[(size_t) o]);
        ob.mod2Own = ms2 < 7;
        ob.mod2 = (ms2 >= 6 || ms2 == o || ms2 < 0) ? nullptr : v.mono[ms2];
        const int route = juce::jlimit (0, 3, vpv.geti (oi.route));
        if (isPlain (o))
        {
            useBus (route);
            Osc::render (v.osc[o], ob, sr, n, modBuf, busL[route], busR[route], v.mono[o]);
        }
        else
        {
            std::fill (partL, partL + n, 0.0f);
            std::fill (partR, partR + n, 0.0f);
            Osc::render (v.osc[o], ob, sr, n, modBuf, partL, partR, v.mono[o]);
            distribute (o, route, partL, partR);
        }
    }

    for (int k = 0; k < 6; ++k) v.lastWave[k] = v.mono[k][n - 1];

    // ---------------- filters ----------------
    alignas (16) float outLb[kBlock];
    alignas (16) float outRb[kBlock];
    std::fill (outLb, outLb + n, 0.0f);
    std::fill (outRb, outRb + n, 0.0f);

    auto runFilter = [&] (int f, float* L, float* R)
    {
        const auto& fi = ix.filt[(size_t) f];
        if (! vpv.on (fi.on)) return;
        float cutoff = vpv.get (fi.cutoff) * std::exp2 ((v.pitch - 60.0f) / 12.0f * vpv.get (fi.key)) * v.analogCut;
        const float shift = vpv.get (ix.vx.filtShift[(size_t) f]);
        if (shift != 0.0f) cutoff *= std::exp2 (shift / 12.0f);
        cutoff = clampf (cutoff, 16.0f, sr * 0.49f);
        const float start = v.lastFc[f] > 0.0f ? v.lastFc[f] : cutoff;
        v.lastFc[f] = cutoff;
        const float mix = vpv.get (fi.mix);
        const float gain = dbToGain (vpv.get (fi.gain));
        float dryL[kBlock], dryR[kBlock];
        if (mix < 0.999f)
        {
            std::copy (L, L + n, dryL);
            std::copy (R, R + n, dryR);
        }
        const int fmSrc = vpv.geti (ix.modx.filtFmSrc[(size_t) f]);
        const float fmDepth = vpv.get (ix.modx.filtFmAmt[(size_t) f]) * 5.0f;
        if (fmSrc > 0 && fmDepth > 0.001f)
        {
            // audio-rate cutoff modulation from an oscillator, sub, or noise: the cutoff follows the
            // modulator's waveform in 4-sample steps (one exp2 per step)
            const float* fm = v.mono[juce::jlimit (0, 5, fmSrc - 1)];
            float prev = v.modv.filterFmFc[f] > 0.0f ? v.modv.filterFmFc[f] : start;
            for (int i0 = 0; i0 < n; i0 += 4)
            {
                const int m = std::min (4, n - i0);
                float x = 0.0f;
                for (int i = 0; i < m; ++i) x += fm[i0 + i];
                x /= (float) m;
                const float fcBase = start + (cutoff - start) * (float) (i0 + m) / (float) n;
                const float fc = clampf (fcBase * std::exp2 (fmDepth * clampf (x, -1.5f, 1.5f)), 16.0f, sr * 0.49f);
                v.filt[f].process (vpv.geti (fi.type), L + i0, R + i0, m, prev, fc, vpv.get (fi.res), vpv.get (fi.drive),
                                   vpv.get (fi.aux), vpv.get (fi.stereo));
                prev = fc;
            }
            v.modv.filterFmFc[f] = prev;
        }
        else
        {
            v.modv.filterFmFc[f] = 0.0f;
            v.filt[f].process (vpv.geti (fi.type), L, R, n, start, cutoff, vpv.get (fi.res), vpv.get (fi.drive), vpv.get (fi.aux),
                               vpv.get (fi.stereo));
        }
        if (mix < 0.999f)
        {
            for (int i = 0; i < n; ++i)
            {
                L[i] = (dryL[i] + (L[i] - dryL[i]) * mix) * gain;
                R[i] = (dryR[i] + (R[i] - dryR[i]) * mix) * gain;
            }
        }
        else if (std::abs (gain - 1.0f) > 1.0e-4f)
        {
            for (int i = 0; i < n; ++i) { L[i] *= gain; R[i] *= gain; }
        }
        if (f < 2) v.lastFilt[f] = 0.5f * (L[n - 1] + R[n - 1]);
    };

    // a filter's sends, then the level that carries on to the next filter or the output
    auto leaveFilter = [&] (int f, float* L, float* R)
    {
        if (isPlain (6 + f)) return;
        const auto s = (size_t) (6 + f);
        toSend (0, L, R, vpv.get (ix.vx.sendA[s]));
        toSend (1, L, R, vpv.get (ix.vx.sendB[s]));
        const float level = vpv.get (ix.vx.main[s]);
        for (int i = 0; i < n; ++i) { L[i] *= level; R[i] *= level; }
    };

    if (vpv.geti (g.filterMode) == 1)
    {
        bool any = false;
        alignas (16) float accL[kBlock];
        alignas (16) float accR[kBlock];
        std::fill (accL, accL + n, 0.0f);
        std::fill (accR, accR + n, 0.0f);
        for (int f = 0; f < kNumFilters; ++f)
        {
            if (used[f])
            {
                for (int i = 0; i < n; ++i) { accL[i] += busL[f][i]; accR[i] += busR[f][i]; }
                any = true;
            }
            if (! any) continue;
            runFilter (f, accL, accR);
            leaveFilter (f, accL, accR);
        }
        if (any)
            for (int i = 0; i < n; ++i) { outLb[i] += accL[i]; outRb[i] += accR[i]; }
    }
    else
    {
        // modes 2-4 feed filter 2, filter 1, or both into filter 3
        const int mode = vpv.geti (g.filterMode);
        for (int f = 0; f < kNumFilters; ++f)
        {
            if (! used[f]) continue;
            runFilter (f, busL[f], busR[f]);
            leaveFilter (f, busL[f], busR[f]);
            if ((f == 0 && mode >= 3) || (f == 1 && (mode == 2 || mode == 4)))
            {
                useBus (2);
                for (int i = 0; i < n; ++i) { busL[2][i] += busL[f][i]; busR[2][i] += busR[f][i]; }
            }
            else
                for (int i = 0; i < n; ++i) { outLb[i] += busL[f][i]; outRb[i] += busR[f][i]; }
        }
    }
    if (used[3])
        for (int i = 0; i < n; ++i) { outLb[i] += busL[3][i]; outRb[i] += busR[3][i]; }

    modx.voiceOutput (v.modv, outLb, outRb, ampBuf, n);

    // ---------------- amp ----------------
    const float velSens = base[(size_t) g.velSens];
    const float velGain = 1.0f - velSens + velSens * v.vel * (vpv.on (ix.vx.velLinear) ? 1.0f : v.vel);
    {
        // voice level and pan ramp across the block, so fast modulation stays smooth
        float pl, pr;
        panGains (vpv.get (ix.vx.pan), pl, pr);
        const float lvl = vpv.get (ix.vx.amp);
        pl *= lvl; pr *= lvl;
        if (v.outL < 0.0f) { v.outL = pl; v.outR = pr; }
        if (pl != 1.0f || pr != 1.0f || v.outL != 1.0f || v.outR != 1.0f)
        {
            const float dl = (pl - v.outL) / (float) n, dr = (pr - v.outR) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                outLb[i] *= v.outL + dl * (float) (i + 1);
                outRb[i] *= v.outR + dr * (float) (i + 1);
            }
            for (int c = 0; c < 2; ++c)
                if (sent[c])
                    for (int i = 0; i < n; ++i)
                    {
                        sendL[c][i] *= v.outL + dl * (float) (i + 1);
                        sendR[c][i] *= v.outR + dr * (float) (i + 1);
                    }
        }
        v.outL = pl; v.outR = pr;
    }
    if (v.stealing)
    {
        for (int i = 0; i < n; ++i)
        {
            v.fade = std::max (0.0f, v.fade - v.fadeStep);
            const float a = ampBuf[i] * velGain * v.fade;
            mixL[at + i] += outLb[i] * a;
            mixR[at + i] += outRb[i] * a;
            for (int c = 0; c < 2; ++c)
                if (sent[c]) { sendMix[c][0][at + i] += sendL[c][i] * a; sendMix[c][1][at + i] += sendR[c][i] * a; }
        }
        if (v.fade <= 0.0f) v.active = false;
    }
    else
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = ampBuf[i] * velGain;
            mixL[at + i] += outLb[i] * a;
            mixR[at + i] += outRb[i] * a;
            for (int c = 0; c < 2; ++c)
                if (sent[c]) { sendMix[c][0][at + i] += sendL[c][i] * a; sendMix[c][1][at + i] += sendR[c][i] * a; }
        }
    }

    if (! v.env[0].isActive())
    {
        v.active = false;
        if (! v.released) display.noteOn[(size_t) v.note].store (false);
    }
}

} // namespace planets
