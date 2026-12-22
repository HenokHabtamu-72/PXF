#pragma once

#include "Common.h"
#include "PhysicalParams.h"
#include "SpectralParams.h"
#include "ModulationParams.h"

namespace planets
{
enum class PKind { Float, Choice, Bool, Int };

enum class Disp { Plain, Percent, Hz, Seconds, Db, Semitones, Cents, Ratio, Pan, Bipolar, Int, Octaves, Degrees, Ms, Choice, Bool, Gain };

struct ParamDef
{
    juce::String id, name, group;
    PKind kind = PKind::Float;
    float minV = 0.0f, maxV = 1.0f, defV = 0.0f, skew = 1.0f;
    juce::StringArray choices;
    Disp disp = Disp::Plain;
    bool modulatable = false;
    bool voiceLevel  = false;   // true: evaluated per voice (osc, filter, env, lfo...), false: global (fx, master...)

    float fromNorm (float n) const noexcept
    {
        n = clamp01 (n);
        switch (kind)
        {
            case PKind::Bool:   return n >= 0.5f ? 1.0f : 0.0f;
            case PKind::Choice: return (float) juce::roundToInt (n * (float) (choices.size() - 1));
            case PKind::Int:    return (float) juce::roundToInt (minV + n * (maxV - minV));
            case PKind::Float:  break;
        }
        if (skew != 1.0f && n > 0.0f)
            n = std::exp (std::log (n) / skew);
        return minV + (maxV - minV) * n;
    }

    float toNorm (float v) const noexcept
    {
        switch (kind)
        {
            case PKind::Bool:   return v >= 0.5f ? 1.0f : 0.0f;
            case PKind::Choice: return choices.size() > 1 ? clamp01 (v / (float) (choices.size() - 1)) : 0.0f;
            case PKind::Int:    return maxV > minV ? clamp01 ((v - minV) / (maxV - minV)) : 0.0f;
            case PKind::Float:  break;
        }
        float n = maxV > minV ? clamp01 ((v - minV) / (maxV - minV)) : 0.0f;
        if (skew != 1.0f && n > 0.0f)
            n = std::pow (n, skew);
        return n;
    }

    juce::String format (float v, int maxLen = 12) const;
};

// --------------------------------------------------------------------------------------------
// Index tables: every parameter's position in the registry, grouped by module.
// --------------------------------------------------------------------------------------------
struct OscIdx
{
    int on, engine, table, pos, warp1, warp1Amt, warp2, warp2Amt, modSrc;
    int level, pan, oct, semi, fine, coarse, phase, phaseRand, retrig;
    int uni, detune, blend, width, uniMode, route, drift;
    int anShape, anPw;
    int fmRatio, fmIndex, fmFb, fmWave;
    int addPartials, addTilt, addOddEven, addStretch, addFormant, addFWidth, addFAmt, addComb, addCombF, addShimmer;
    int grSrc, grPos, grSize, grDensity, grSpray, grScan, grPitchRand, grShape, grReverse, grStereo;
};

struct SubIdx    { int on, shape, oct, level, pan, route; };
struct NoiseIdx  { int on, type, level, pan, color, track, route; };
struct FilterIdx { int on, type, cutoff, res, drive, aux, key, mix, stereo, gain; };
struct EnvIdx    { int delay, attack, hold, decay, sustain, release, aCurve, dCurve, rCurve; };
struct LfoIdx    { int type, rate, sync, div, mode, phase, delay, rise, smooth; };
struct OrbitIdx  { int rate, sync, div, ecc, tilt, phase, out, size; };

struct GlobalIdx
{
    int master, poly, mono, legato, glide, glideMode, pbUp, pbDown, velSens, analog, tune, filterMode;
    int orbitGravity, orbitLock;
    int arpOn, arpMode, arpOct, arpRate, arpGate, arpSwing, arpHold, arpVel;
    int limiter;
};

enum FxType
{
    fxDrive = 0, fxRings, fxFilter, fxChorus, fxFlanger, fxPhaser, fxDimension, fxDelay, fxRedshift,
    fxNebula, fxAtmos, fxComp, fxOtt, fxEq, fxLofi, fxShift, fxGate, fxUtility,
    // second, third, and fourth copies of an effect, and the tone shaper (always appended)
    fxDrive2, fxDrive3, fxDrive4, fxEq2, fxEq3, fxEq4, fxFilter2, fxFilter3, fxFilter4, fxOtt2, fxOtt3, fxComp2,
    fxDelay2, fxAtmos2, fxUtility2, fxUtility3, fxChorus2, fxPhaser2, fxFlanger2, fxShift2, fxDimension2, fxTone,
    fxDrive5, fxDrive6, fxEq5, fxEq6, fxEq7, fxEq8, fxFilter5, fxFilter6,
    fxOtt4, fxOtt5, fxComp3, fxDelay3, fxUtility4, fxUtility5, fxUtility6, fxUtility7,
    kNumFx
};

constexpr int kNumFxFirst = fxUtility + 1;   // the effects every chain shows

/** The kind of effect a slot runs: copies share the code and the controls of the first one. */
inline int fxBase (int unit) noexcept
{
    static constexpr int base[] = { fxDrive, fxDrive, fxDrive, fxEq, fxEq, fxEq, fxFilter, fxFilter, fxFilter, fxOtt, fxOtt, fxComp,
                                    fxDelay, fxAtmos, fxUtility, fxUtility, fxChorus, fxPhaser, fxFlanger, fxShift, fxDimension, fxTone,
                                    fxDrive, fxDrive, fxEq, fxEq, fxEq, fxEq, fxFilter, fxFilter, fxOtt, fxOtt, fxComp, fxDelay, fxUtility, fxUtility, fxUtility, fxUtility };
    return unit < kNumFxFirst ? unit : base[unit - kNumFxFirst];
}

/** Voice-level destinations, sample playback, and other additions (registered after everything else). */
struct VoiceIdx
{
    int amp = -1, pan = -1, pitch = -1, velLinear = -1;
    std::array<int, kNumEnvs> envExp {};
    std::array<int, kNumFilters> filtShift {};
    std::array<int, kNumOsc> warpSrc2 {}, smpStart {}, smpEnd {}, smpLoop {}, smpLoopStart {}, smpLoopEnd {}, smpFade {},
                             smpRoot {}, smpTrack {}, smpReverse {}, smpSlice {}, keyLo {}, keyHi {}, smpZone {}, grPlay {}, octStep {}, semiStep {};
    int subCoarse = -1, oscFine = -1;
    std::array<int, kNumLfos> lfoSpeed {};
    // where each sound source goes: Osc A-D, Sub, Noise, Filter 1-3
    std::array<int, 9> main {}, sendA {}, sendB {};
    std::array<int, 6> split {};
};

struct FxIdx
{
    int on = -1, mix = -1, chain = -1;
    std::array<int, 16> p {};   // effect-specific, see Params.cpp for the order of each
    int numP = 0;
};

struct ParamIndices
{
    std::array<OscIdx, kNumOsc> osc {};
    SubIdx sub {};
    NoiseIdx noise {};
    std::array<FilterIdx, kNumFilters> filt {};
    std::array<EnvIdx, kNumEnvs> env {};
    std::array<LfoIdx, kNumLfos> lfo {};
    std::array<OrbitIdx, kNumOrbits> orbit {};
    std::array<int, kNumMacros> macro {};
    GlobalIdx g {};
    std::array<FxIdx, kNumFx> fx {};

    PhysicalParamIdx phys {};      // PhysicalParams.h

    SpectralParamIdx spec {};      // SpectralParams.h

    ModulationParamIdx modx {};    // ModulationParams.h

    VoiceIdx vx {};
};

class ParamRegistry
{
public:
    static const ParamRegistry& get();

    int size() const noexcept                      { return (int) defs.size(); }
    const ParamDef& def (int i) const noexcept     { return defs[(size_t) i]; }
    int find (const juce::String& id) const;
    const ParamIndices& idx() const noexcept       { return indices; }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout() const;

    static const juce::StringArray& fxNames();
    /** What the parameter names of an effect start with, including the space. */
    static juce::String fxPrefix (int fx);
    static const juce::StringArray& fxIds();
    static const juce::StringArray& modSourceNames();
    static const juce::StringArray& modSourceShortNames();

private:
    ParamRegistry();
    std::vector<ParamDef> defs;
    std::unordered_map<std::string, int> byId;
    ParamIndices indices;

    friend struct ParamBuilder;
};

/** Modulation sources. Values are produced in [0,1]; the matrix can map them bipolar. */
enum ModSrc
{
    msNone = 0,
    msEnv1, msEnv2, msEnv3, msEnv4,
    msLfo1, msLfo2, msLfo3, msLfo4, msLfo5, msLfo6, msLfo7, msLfo8,
    msOrb1, msOrb2, msOrb3, msOrb4,
    msMacro1, msMacro2, msMacro3, msMacro4, msMacro5, msMacro6, msMacro7, msMacro8,
    msVelocity, msNote, msModWheel, msPitchBend, msAftertouch, msRandom, msGate, msConst,
    // ModulationEngine.h: recorded motion, the gravity pair, follower, note interval, playing energy
    msMotion1, msMotion2, msChaosX, msChaosY, msFollow, msInterval, msEnergy,
    // the sound itself, at audio speed: the raw wave of each generator (before its level) and the filter outputs
    msAudioA, msAudioB, msAudioC, msAudioD, msAudioSub, msAudioNoise, msAudioFilt1, msAudioFilt2,
    kNumModSrc
};

namespace Choices
{
    const juce::StringArray& engines();
    const juce::StringArray& warps();
    const juce::StringArray& warpSources();
    const juce::StringArray& unisonModes();
    const juce::StringArray& routes();
    const juce::StringArray& fmWaves();
    const juce::StringArray& subShapes();
    const juce::StringArray& noiseTypes();
    const juce::StringArray& filterTypes();
    const juce::StringArray& lfoTypes();
    const juce::StringArray& lfoModes();
    const juce::StringArray& orbitOutputs();
    const juce::StringArray& orbitLocks();
    const juce::StringArray& arpModes();
    const juce::StringArray& driveTypes();
    const juce::StringArray& delayModes();
    const juce::StringArray& reverbModes();
    const juce::StringArray& gatePatterns();
}

enum WarpMode
{
    wOff = 0, wSync, wSyncWin, wBendPlus, wBendMinus, wPwm, wAsym, wPd, wMirror, wSqueeze,
    wFlip, wQuantize, wFold, wDrive, wRectify, wFm, wAm, wRm,
    wLowPass, wHighPass, wBend, wBendOut, wBendIn, wSkew, wSkewPlus, wSkewMinus, wPulseWidth, wHardSync, wFlipPoint, wOddEven, wSteps,
    wShaper,                                   // the 14 curves of Shapers.h, in order
    wFreqMod = wShaper + 14, wPhaseMod, wSelfMod, wAmpMod, wMirrorSweep, kNumWarps
};

/** Warps that still change the sound when their amount is zero (filters and two-sided controls). */
inline bool warpActsAtZero (int w) noexcept
{
    if (w >= wShaper && w < wFreqMod)   // some curves bend the wave even at their lowest amount
        return w == wShaper || (w >= wShaper + 4 && w <= wShaper + 10);
    return w == wLowPass || w == wHighPass || w == wBend || w == wSkew || w == wOddEven;
}

// the value comes back from its normalised form a hair off; untouched must mean exactly the synced speed
inline double syncSpeed (float v) noexcept { return std::abs (v - 1.0f) < 1.0e-4f ? 1.0 : (double) std::max (0.1f, v); }

enum EngineMode { engWavetable = 0, engAnalog, engFm, engAdditive, engGranular, engModal, engChaos, engSpectral, engSample, kNumEngines };

} // namespace planets
