#pragma once

#include "Common.h"
#include "Params.h"
#include "ParamView.h"
#include "Modulators.h"
#include "ModMatrix.h"
#include "Oscillator.h"
#include "Filters.h"
#include "Wavetables.h"
#include "AudioImport.h"
#include "Granular.h"
#include "PhysicalEngine.h"
#include "SpectralEngine.h"
#include "ModulationEngine.h"
#include "../fx/FxChain.h"

namespace planets
{
struct HostInfo
{
    double bpm = 120.0;
    double ppq = 0.0;
    bool playing = false;
};

/** Values published by the audio thread for the editor. */
struct EngineDisplay
{
    EngineDisplay (int numParams);

    std::array<std::atomic<float>, kNumLfos> lfoValue, lfoPhase;
    std::array<std::atomic<float>, kNumEnvs> envValue;
    std::array<std::atomic<float>, kNumOrbits> orbX, orbY, orbZ, orbEclipse, orbOut;
    std::array<std::atomic<float>, kNumOsc> wtPos;
    std::atomic<int> voices { 0 };
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f }, energy { 0.0f };
    std::atomic<int> lastNote { -1 };
    std::atomic<int> eclipses { 0 };            // incremented whenever a moon starts a transit
    std::atomic<float> pitchBend { 0.0f }, modWheel { 0.0f };
    std::vector<std::atomic<float>> modNorm;     // modulated normalised value per parameter, -1 if unmodulated
    std::array<std::atomic<bool>, 128> noteOn;   // sounding notes (incl. arp)

    static constexpr int kScopeSize = 8192;
    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };
};

/** Arpeggiator: turns held keys into a stream of notes. */
class Arp
{
public:
    void reset() noexcept;
    void keyDown (int note, float vel, bool hold) noexcept;
    void keyUp (int note, bool hold) noexcept;
    void holdReleased() noexcept;
    bool hasNotes() const noexcept { return numHeld > 0; }

    struct Event { bool on; int note; float vel; };

    /** Emits events due now. Returns the number of events written to out (max 16). */
    int poll (Event* out, double stepSamples, float gate, float swing, int mode, int octaves, int velMode) noexcept;
    /** Samples until the next arp event (>= 1), or a large number when idle. */
    int samplesToNext() const noexcept;
    void advance (int n) noexcept;
    void stopAll (Event* out, int& num) noexcept;

private:
    int held[32] {}; float heldVel[32] {}; int numHeld = 0;
    bool down[128] {};
    int physicalDown = 0;
    int sounding[16] {}; int numSounding = 0;
    double toNextStep = 0.0, toGateOff = -1.0;
    bool running = false;
    int step = 0, pingPos = 0;
    Rng rng { freshSeed() };
};

struct Voice
{
    bool active = false, released = false, stealing = false, sustained = false;
    int note = 60;
    float vel = 0.8f, rnd = 0.5f, polyAt = 0.0f;
    uint64_t order = 0;
    float pitch = 60.0f, targetPitch = 60.0f;
    float outL = -1.0f, outR = -1.0f;   // last voice level per side
    float fade = 1.0f, fadeStep = 0.0f;

    Envelope env[kNumEnvs];
    LfoState lfo[kNumLfos];
    float lfoGain[kNumLfos] {};
    float src[kNumModSrc] {};
    float off[kNumSlots] {};

    OscState osc[kNumOsc];
    ModVoiceState modv;          // ModulationEngine.h
    SubState sub;
    NoiseState noise;
    FilterUnit filt[kNumFilters];
    float lastFc[kNumFilters] {};
    float mono[6][kBlock] {};
    float lastWave[6] {}, lastFilt[2] {};   // newest samples, as modulation sources
    float analogPitch[kNumOsc] {};
    float analogCut = 1.0f;
    Rng rng { freshSeed() };
};

class SynthEngine
{
public:
    SynthEngine();
    ~SynthEngine();

    void bindParameters (juce::AudioProcessorValueTreeState& apvts);
    /** Binds to a plain array of ParamRegistry::size() values (headless rendering). */
    void bindParameters (std::atomic<float>* values);
    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;
    void process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, const HostInfo& host) noexcept;
    void allNotesOff() noexcept;
    /** Restarts every random generator from one seed, so offline renders can be repeated exactly. */
    void reseed (uint32_t seed) noexcept;

    /** Message thread: replaces the user sample of one oscillator (nullptr clears). */
    void setUserSample (int osc, std::unique_ptr<GrainSource> src, const juce::String& path);
    juce::String getUserSamplePath (int osc) const;
    const GrainSource* getUserSample (int osc) const noexcept { return userSample[(size_t) osc].load(); }

    /** Message thread: makes sure every table/grain source the current settings use is built. */
    void ensureResources();

    UserTables imports;
    const Wavetable* lookup (int index) noexcept
    {
        int slot = index - WavetableBank::firstUser();
        return juce::isPositiveAndBelow (slot, 8) ? imports.get (slot) : wtBank->get (index);
    }
    WavetableBank& tables() noexcept { return *wtBank; }
    GrainSourceBank& grains() noexcept { return *grBank; }

    ModMatrix matrix;
    LfoShapes lfoShapes;
    FxChain fx;
    EngineDisplay display;

    PhysicalGlobal physical;     // shared resonant body (PhysicalEngine.h)

    SpectralGlobal spectral;     // analysed sources for the Spectral engine (SpectralEngine.h)

    ModulationGlobal modx;       // extra modulators (ModulationEngine.h)

private:
    struct ActiveSlot { int src, aux, d; float amount, curve; bool bipolar, voiceDest; };

    void snapshotParams() noexcept;
    void prepareMatrix() noexcept;
    void handleMidi (const juce::MidiMessage& m) noexcept;
    void keyOn (int note, float vel) noexcept;
    void keyOff (int note) noexcept;
    void startNote (int note, float vel) noexcept;
    void stopNote (int note) noexcept;
    Voice* allocateVoice() noexcept;
    void startVoice (Voice& v, int note, float vel, float fromPitch) noexcept;
    void releaseVoice (Voice& v) noexcept;
    Voice* newestVoice() noexcept;
    void renderSubBlock (float* outL, float* outR, int n) noexcept;
    void renderVoice (Voice& v, int n, int at = 0) noexcept;
    void runArp() noexcept;
    float shapeSource (float x, float curve) const noexcept;
    OscBlock makeOscBlock (const ParamView& pv, const Voice& v, int o) noexcept;

    const ParamRegistry& reg;
    std::vector<std::atomic<float>*> raw;
    std::vector<float> base, baseNorm;
    std::vector<int> destSlot;
    std::array<int, kNumSlots> destParams {};
    int numDests = 0;
    bool audioMods = false;            // a voice control follows an oscillator or filter
    std::array<ActiveSlot, kNumSlots> act {};
    int numAct = 0;
    float globalOff[kNumSlots] {};
    float gsrc[kNumModSrc] {};

    std::vector<Voice> voices;
    LfoState globalLfo[kNumLfos];
    float globalLfoVal[kNumLfos] {};
    OrbitState orbits[kNumOrbits];
    double orbitPhase[kNumOrbits] {};
    bool inEclipse[kNumOrbits] {};

    float modWheel = 0.0f, bend = 0.0f, bendSmooth = 0.0f, aftertouch = 0.0f;
    bool sustainPedal = false;
    int noteStack[32] {}; float stackVel[32] {}; int stackSize = 0;
    float lastPitch = -1.0f;
    uint64_t orderCounter = 0;
    int heldKeys = 0;
    bool keyHeld[128] {};

    Arp arp;
    bool arpWasOn = false, arpHoldWas = false;

    float mixL[kBlock] {}, mixR[kBlock] {};
    float sendMix[2][2][kBlock] {};   // chains A and B, left and right
    float ampBuf[kBlock] {};
    float limGain = 1.0f;
    float energySmooth = 0.0f;
    float peakHoldL = 0.0f, peakHoldR = 0.0f;
    int voicesSounding = 0;

    juce::SharedResourcePointer<WavetableBank> wtBank;
    juce::SharedResourcePointer<GrainSourceBank> grBank;
    std::array<std::atomic<const GrainSource*>, kNumOsc> userSample;
    std::vector<std::unique_ptr<GrainSource>> userSampleStore;
    std::array<juce::String, kNumOsc> userSamplePath;
    juce::CriticalSection sampleLock;

    double sampleRate = 48000.0;
    float sr = 48000.0f;
    HostInfo host;
    double blockPpq = 0.0;
    int blockPos = 0;
    Rng rng { freshSeed() };
    float noteHz[8] {};
};

} // namespace planets
