#pragma once

#include "Common.h"
#include "ParamView.h"

namespace planets
{
struct OscBlock;

constexpr int kMaxModes  = 32;   // resonators of the main body of one Modal oscillator (multiple of 8)
constexpr int kMaxModes2 = 16;   // resonators of the coupled second body
constexpr int kBodyStrings = 16; // sympathetic strings of the shared body
constexpr int kBodyModesPerString = 4;
constexpr int kBodyModes = kBodyStrings * kBodyModesPerString;

/** Modulated values the Modal engine needs for one sub-block (one oscillator). */
struct PhysicalOscBlock
{
    int material = 2, exciter = 1, modes = 24;
    float morph = 0.0f, stiff = 0.0f, decay = 0.55f, bright = 0.5f, pos = 0.3f, width = 0.5f;
    float hard = 0.5f, texture = 0.15f, force = 0.7f, couple = 0.0f, body2 = 7.0f;
    bool gate = true;                   // key held (continuous exciters stop on release)
};

/** Per-voice, per-oscillator state of the Modal engine. */
struct PhysicalOscState
{
    // main body: complex one-pole resonators, structure of arrays
    alignas (32) float yr[kMaxModes] {};
    alignas (32) float yi[kMaxModes] {};
    alignas (32) float cr[kMaxModes] {};
    alignas (32) float ci[kMaxModes] {};
    alignas (32) float gin[kMaxModes] {};
    alignas (32) float gl[kMaxModes] {};
    alignas (32) float gr[kMaxModes] {};
    float lnRatio[kMaxModes] {};        // warped log ratios (stage 1 cache)
    float rad[kMaxModes] {};            // pole radius per mode
    float strike[kMaxModes] {};         // strike-point weights (normalised)
    int count = 0;                      // modes below Nyquist, rounded up to the SIMD width
    int live = 0;                       // modes still worth computing (<= count)

    // coupled second body
    alignas (32) float yr2[kMaxModes2] {};
    alignas (32) float yi2[kMaxModes2] {};
    alignas (32) float cr2[kMaxModes2] {};
    alignas (32) float ci2[kMaxModes2] {};
    alignas (32) float gin2[kMaxModes2] {};
    alignas (32) float gl2[kMaxModes2] {};
    alignas (32) float gr2[kMaxModes2] {};
    int count2 = 0;

    // exciter
    bool pending = false;               // note-on waiting for the first block with a valid pitch
    float vel = 0.8f;
    int pulsePos = 0, pulseLen = 0, bouncePos = -1, bounceLen = 0;
    float pulseAmp = 0.0f, pulseCoef = 0.0f, noiseAmp = 0.0f, noiseDecay = 0.0f;
    float lp = 0.0f, lp2 = 0.0f, hpX = 0.0f, hpY = 0.0f;
    float env = 0.0f;                   // contact envelope of the continuous exciters
    float drivePh = 0.0f, flutter = 0.0f, flutterTarget = 0.0f;
    int flutterCount = 0;
    float scrapeCount = 0.0f;
    bool silent = true;
    Rng rng { freshSeed() };

    // coefficient caches (recomputed only when their inputs change)
    float k1[4] { -1.0f, -1.0f, -1.0f, -1.0f };
    float k2[3] { -1.0f, -1.0f, -1.0f };
    float k3[6] { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
    float k4[3] { -1.0f, -1.0f, -1.0f };
    float k5[3] { -1.0f, -1.0f, -1.0f };
    float fundHz = 0.0f;
};

/** Per engine instance: the resonant body shared by all voices (acoustic memory). Every voice plays into
    the same set of sympathetic strings; they keep ringing after the notes that fed them have ended, they
    retune to the notes being played (or to a fixed scale), and with bloom they ring longer and brighter the
    more energy they hold. */
class PhysicalGlobal
{
public:
    void prepare (float sampleRate) noexcept;
    void reset() noexcept;
    /** A voice started (audio thread). */
    void noteOn (int note, float velocity) noexcept;
    /** Runs on the summed voices, before the FX chain (audio thread). */
    void process (float* L, float* R, int n, const ParamView& pv) noexcept;

    /** For displays (any thread): energy and tuning of each string. */
    std::array<std::atomic<float>, kBodyStrings> stringLevel {};
    std::array<std::atomic<float>, kBodyStrings> stringNote {};
    std::atomic<int> stringCount { 0 };

private:
    void retune (const ParamView& pv) noexcept;
    void updateCoefficients (const ParamView& pv, float energy) noexcept;
    void publishDisplay() noexcept;

    float sr = 48000.0f;
    alignas (32) float yr[kBodyModes] {};
    alignas (32) float yi[kBodyModes] {};
    alignas (32) float cr[kBodyModes] {};
    alignas (32) float ci[kBodyModes] {};
    alignas (32) float gin[kBodyModes] {};
    alignas (32) float gl[kBodyModes] {};
    alignas (32) float gr[kBodyModes] {};
    float note[kBodyStrings] {};        // tuning of each string (MIDI note)
    uint32_t age[kBodyStrings] {};      // follow mode: when each string was last (re)tuned
    float strEnergy[kBodyStrings] {};
    uint32_t clock = 0;
    int numStrings = 12;
    int lastType = -1, lastTuning = -1, lastRoot = -1, lastScale = -1;
    bool wasOn = false, tuningDirty = true, silent = true;
    float bloomEnergy = 0.0f, hpX = 0.0f, hpY = 0.0f;
    float key[5] { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
    int pendingNotes[8] {};
    int numPending = 0;
    int displayCounter = 0;
};

namespace Physical
{
    /** Reads this oscillator's Modal parameters (already modulated) into the block. */
    void fill (const ParamView& pv, int osc, PhysicalOscBlock& out) noexcept;
    void noteOn (PhysicalOscState& st, const OscBlock& p) noexcept;
    /** exciterIn: optional audio from another oscillator (the warp source), may be nullptr. */
    void render (PhysicalOscState& st, const OscBlock& p, float sr, int n, const float* exciterIn,
                 float* outL, float* outR, float* mono) noexcept;

    /** For displays: the mode set a block's settings produce (ratios to the note, relative level, decay in
        seconds at the given pitch). Returns the number of modes written (<= maxModes). */
    int describe (const PhysicalOscBlock& p, float pitch, float* ratios, float* levels, float* decays, int maxModes) noexcept;
}

} // namespace planets
