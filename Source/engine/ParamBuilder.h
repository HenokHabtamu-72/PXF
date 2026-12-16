#pragma once

#include "Params.h"

namespace planets
{
// ------------------------------------------------------------------------------------------
// Registry construction helper, shared by Params.cpp and the feature parameter files
// (PhysicalParams.cpp, SpectralParams.cpp, ModulationParams.cpp).
// ------------------------------------------------------------------------------------------
struct ParamBuilder
{
    ParamRegistry& r;
    juce::String group;
    bool voice = true;

    int add (ParamDef d)
    {
        d.group = group;
        d.voiceLevel = voice;
        jassert (r.byId.find (d.id.toStdString()) == r.byId.end());
        const int index = (int) r.defs.size();
        r.byId[d.id.toStdString()] = index;
        r.defs.push_back (std::move (d));
        return index;
    }

    static float skewFor (float minV, float maxV, float centre)
    {
        if (centre <= minV || centre >= maxV) return 1.0f;
        return (float) (std::log (0.5) / std::log ((centre - minV) / (maxV - minV)));
    }

    int F (const juce::String& id, const juce::String& name, float mn, float mx, float df, Disp disp, float centre = -1.0e9f, bool mod = true)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Float;
        d.minV = mn; d.maxV = mx; d.defV = df; d.disp = disp; d.modulatable = mod;
        d.skew = centre > -1.0e8f ? skewFor (mn, mx, centre) : 1.0f;
        return add (d);
    }

    int C (const juce::String& id, const juce::String& name, const juce::StringArray& choices, int df)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Choice;
        d.choices = choices; d.minV = 0; d.maxV = (float) (choices.size() - 1); d.defV = (float) df;
        d.disp = Disp::Choice;
        return add (d);
    }

    int B (const juce::String& id, const juce::String& name, bool df)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Bool;
        d.minV = 0; d.maxV = 1; d.defV = df ? 1.0f : 0.0f; d.disp = Disp::Bool;
        return add (d);
    }

    int I (const juce::String& id, const juce::String& name, int mn, int mx, int df, Disp disp = Disp::Int)
    {
        ParamDef d;
        d.id = id; d.name = name; d.kind = PKind::Int;
        d.minV = (float) mn; d.maxV = (float) mx; d.defV = (float) df; d.disp = disp;
        return add (d);
    }
};

} // namespace planets
