#pragma once

#include "Common.h"

namespace planets
{
enum FilterType
{
    ftLp12 = 0, ftLp24, ftLadder, ftDiode, ftScreamLp, ftHp12, ftHp24, ftScreamHp, ftBp12, ftBp24,
    ftNotch, ftPeak, ftAllpass, ftFormant, ftCombPlus, ftCombMinus, ftPhaser, ftDualPeak, ftMorph,
    ftPole6, ftPole12, ftPole18, ftPole24, ftClLp6, ftClLp12, ftClLp18, ftClLp24, ftClHp6, ftClHp12, ftClHp18, ftClHp24,
    ftClBp12, ftClBp24, ftClPk12, ftClPk24, ftClNt12, ftClNt24, ftAnLp, ftAnHp, ftAnBp, ftFlangePlus, ftFlangeMinus,
    ftDampPlus, ftDampMinus, ftCombBank, ftCombSpace, ftDiffuse, ftDisperse, ftSampleHold, ftRing, kNumFilterTypes
};

/** Stereo multi-mode filter. One instance per voice per filter slot (and one per FX filter). */
class FilterUnit
{
public:
    void prepare (float sampleRate, int maxCombSamples);
    void reset() noexcept;

    /** Processes L/R in place. Cutoff ramps linearly (in Hz) from fcStart to fcEnd across the block. */
    void process (int type, float* L, float* R, int n, float fcStart, float fcEnd, float res, float drive,
                  float aux, float stereo) noexcept;

private:
    struct Svf { float ic1 = 0, ic2 = 0; };
    struct Ch
    {
        Svf s[4];
        float lad[4] = { 0, 0, 0, 0 };
        float ap[12] = {};
        float apFb = 0.0f;
        float combLp = 0.0f;
        int combW = 0;
        int bankW = 0;
        float bankLp[12] = {};
        float hold = 0.0f;
        double phase = 0.0;
        Svf disp[24];
    };

    float sr = 48000.0f;
    Ch ch[2];
    std::vector<float> comb[2];
    int combSize = 0;
    std::vector<float> bank[2];   // twelve short delay lines (comb bank, comb space, diffuser)
    int bankSize = 0;
    bool bankUsed = false;
    int lastType = -1;

    template <int Mode>
    static inline float svfTick (Svf& s, float x, float g, float k) noexcept;

    void processChannel (int c, int type, float* x, int n, float fc0, float fc1, float res, float drive, float aux) noexcept;
};

} // namespace planets
