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
    fxNebula, fxAtmos, fxComp, fxOtt, fxEq, fxLofi, fxShift, fxGate, fxUtility, kNumFx
};

struct FxIdx
{
    int on = -1, mix = -1;
    std::array<int, 12> p {};   // effect-specific, see Params.cpp for the order of each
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
    wFlip, wQuantize, wFold, wDrive, wRectify, wFm, wAm, wRm, kNumWarps
};

enum EngineMode { engWavetable = 0, engAnalog, engFm, engAdditive, engGranular, engModal, engChaos, engSpectral, kNumEngines };

} // namespace planets
