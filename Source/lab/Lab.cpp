#include "Lab.h"
#include "../engine/AudioImport.h"
#include "../presets/HeadlessSynth.h"

namespace planets::lab
{
namespace
{
constexpr int rate = 24000, length = 18000;
struct Features
{
    std::array<float,48> envelope {};
    std::array<float,64> bands {};
    float hz = 0, noise = 0, centroid = 0, inharmonicity = 0;
    bool valid = false;
};

Features describe (const float* input)
{
    Features f;
    float peak = 0;
    int loudest = 0;
    for (int i = 0; i < length; ++i)
    {
        if (! std::isfinite (input[i])) return {};
        if (std::abs (input[i]) > peak) { peak = std::abs (input[i]); loudest = i; }
        f.envelope[(size_t) (i * 48 / length)] += input[i] * input[i];
    }
    if (peak < .00001f) return {};
    float maxEnergy = *std::max_element (f.envelope.begin(), f.envelope.end());
    for (auto& x : f.envelope) x = std::sqrt (x / maxEnergy);
    float confidence = 0;
    const float period = AudioImport::period (input + juce::jlimit (0,length-2048,loudest-512),2048,rate,confidence);
    f.hz = rate / period;
    f.noise = 1 - confidence;
    float mass = 0;
    for (int size : { 256, 2048 })
    {
        std::vector<std::complex<double>> bins ((size_t) size);
        for (int start = 0; start + size <= length; start += size / 2)
        {
            for (int i = 0; i < size; ++i)
                bins[(size_t) i] = input[start+i] * (.5 - .5 * std::cos (kTwoPiD*i/size));
            fftInPlace (bins,false);
            for (int i = 1; i < size/2; ++i)
            {
                const float hz = (float) (i * rate) / (float) size;
                const int band = juce::jlimit (0,31,(int) (4 * std::log2 (hz / 46.875f)));
                const float mag = (float) std::abs (bins[(size_t) i]);
                f.bands[(size_t) ((size == 256 ? 0 : 32) + band)] += mag;
                if (size == 2048)
                {
                    mass += mag;
                    f.centroid += mag * hz;
                    const float h = hz / f.hz;
                    f.inharmonicity += mag * std::abs (h - std::round (h));
                }
            }
        }
    }
    for (int first : { 0,32 })
    {
        float top = *std::max_element (f.bands.begin()+first,f.bands.begin()+first+32);
        for (int k = first; k < first+32; ++k)
        {
            auto& v = f.bands[(size_t) k];
            v = std::log1p (300 * v / (top + 1.e-8f)) / 5.7f;
        }
    }
    f.centroid /= mass + 1.e-8f;
    f.inharmonicity /= mass + 1.e-8f;
    f.valid = mass > 0;
    return f;
}

float distance (const Features& a, const Features& b)
{
    if (! a.valid || ! b.valid) return 100;
    float loss = .2f * std::abs (a.noise-b.noise) + .4f * std::abs (a.inharmonicity-b.inharmonicity)
                 + .12f * std::abs (std::log2 ((100+a.centroid)/(100+b.centroid)))
                 + .08f * (1-a.noise) * std::abs (std::log2 (a.hz/b.hz));
    for (size_t k = 0; k < 64; ++k) loss += std::abs (a.bands[k]-b.bands[k])/32;
    for (size_t k = 0; k < 48; ++k) loss += std::abs (a.envelope[k]-b.envelope[k])/48;
    return loss;
}

float weight (const ParamDef& d)
{
    if (d.kind != PKind::Float) return 0;
    const auto& id = d.id;
    if (id.startsWith ("osc"))
    {
        auto suffix = id.substring (5);
        if (suffix == "pos" || suffix == "an_shape" || suffix == "an_pw" || suffix == "fm_index"
            || suffix == "fm_fb" || suffix == "warp1_amt" || suffix == "warp2_amt"
            || suffix == "gr_pos" || suffix == "gr_size" || suffix == "gr_spray"
            || suffix == "md_bright" || suffix == "md_morph" || suffix == "md_pos"
            || suffix == "ch_proj" || suffix == "ch_order" || suffix == "ch_drive"
            || suffix == "sp_morph" || suffix == "sp_tilt" || suffix == "sp_fshift"
            || suffix == "add_tilt" || suffix == "add_formant" || suffix == "add_oddeven") return .65f;
    }
    if (id.startsWith ("filt") && (id.endsWith ("cutoff") || id.endsWith ("res"))) return .36f;
    if (id.startsWith ("fx_") && id.endsWith ("_mix")) return .23f;
    if (id.startsWith ("env") && (id.endsWith ("decay") || id.endsWith ("attack") || id.endsWith ("release"))) return .16f;
    return 0;
}

void vary (Preset& p, const ParamDef& d, float delta)
{
    p.set (d.id, d.fromNorm (d.toNorm (p.get (d.id,d.defV)) + delta));
}

std::vector<float> reference (const juce::File& file)
{
    auto src = AudioImport::read (file, 12);
    const auto& x = src.samples;
    if (x.empty()) return {};
    size_t start = 0;
    while (start < x.size() && std::abs (x[start]) < .02f) ++start;
    std::vector<float> y (length);
    for (int i = 0; i < length; ++i)
    {
        const double at = (double) start + i * src.rate / rate;
        auto k = (size_t) at;
        if (k+1 >= x.size()) break;
        y[(size_t) i] = lerpf (x[k],x[k+1],(float) (at-(double) k));
    }
    return y;
}
}

/** A changed sound is a new one: it is no longer the library or pack sound it came from. */
static void detach (Preset& p)
{
    p.factory = false;
    p.file = juce::File();
    p.pack.clear();
    p.slot.clear();
}

/** "A + B". Blending blends keeps each name once, and at most three of them. */
static juce::String blendName (const juce::String& a, const juce::String& b)
{
    juce::StringArray parts;
    for (auto& name : { a, b })
        for (auto rest = name; rest.isNotEmpty(); rest = rest.contains (" + ") ? rest.fromFirstOccurrenceOf (" + ", false, false) : juce::String())
            parts.addIfNotAlreadyThere (rest.upToFirstOccurrenceOf (" + ", false, false));
    if (parts.size() > 3) parts.removeRange (3, parts.size());
    return parts.joinIntoString (" + ");
}

Preset mutate (const Preset& a, float amount, Rng& rng)
{
    Preset p = a;
    detach (p);
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        const float w = weight (d);
        if (w > 0 && amount > 0) vary (p,d,w * amount * rng.nextBi());
    }
    return p;
}

Preset morph (const Preset& a, const Preset& b, float t)
{
    if (t <= 0) return a;
    if (t >= 1) return b;
    Preset p = t < .5f ? a : b;
    p.name = blendName (a.name, b.name);
    detach (p);
    const auto& reg = ParamRegistry::get();
    const auto x = resolvePresetValues (a), y = resolvePresetValues (b);
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (d.kind == PKind::Float && x[(size_t) i] != y[(size_t) i])
            p.set (d.id,d.fromNorm (lerpf (d.toNorm (x[(size_t) i]),d.toNorm (y[(size_t) i]),t)));
    }
    return p;
}

void Search::run()
{
    juce::ScopedNoDenormals noDenormals;
    const bool match = file != juce::File();
    HeadlessSynth synth;
    synth.prepare (rate);
    juce::AudioBuffer<float> audio;
    int note = 60;
    auto analyse = [&] (const Preset& patch)
    {
        synth.load (patch);
        synth.renderNote (audio,note,.8f,.58,.75);
        audio.addFrom (0,0,audio,1,0,length);
        return describe (audio.getReadPointer (0));
    };
    Features target;
    if (match)
    {
        auto samples = reference (file);
        if (! samples.empty()) target = describe (samples.data());
        if (target.valid)
            note = juce::jlimit (24,96,juce::roundToInt (69+12*std::log2 (target.hz/440)));
    }
    else target = analyse (anchor);
    if (! target.valid)
    {
        message = "No signal found. Try another sound.";
        done = true;
        return;
    }
    Rng rng (seed);
    int rendered = 0;
    auto evaluate = [&] (const Preset& p)
    {
        auto f = analyse (p);
        progress = (float) ++rendered / (match ? 120.0f : 12.0f);
        return Result { p, distance (target, f), f.envelope };
    };
    auto rank = [&] { std::sort (results.begin(), results.end(), [] (const Result& a, const Result& b) { return a.loss < b.loss; }); };
    if (! match)
    {
        for (int i = 0; i < 12 && ! cancel; ++i)
            results.push_back (evaluate (mutate (anchor,amount,rng)));
    }
    else
    {
        const auto& library = PresetLibrary::factory();
        // Explore different structures, then refine the best four independently.
        for (int i = 0; i < 48 && ! cancel; ++i)
        {
            auto patch = i == 0 ? anchor : library[rng.nextU() % library.size()];
            patch.set ("arp_on",0);
            results.push_back (evaluate (mutate (patch,.36f,rng)));
        }
        rank();
        if (results.size() > 4) results.resize (4);
        const auto& reg = ParamRegistry::get();
        for (auto& best : results)
        {
            const char* colour[] = { "pos","an_shape","fm_index","add_tilt","gr_pos","md_bright","ch_order","sp_morph" };
            const int engine = juce::jlimit (0,7,(int) best.patch.get ("oscA_engine",0));
            juce::String coords[] = { "env1_attack","env1_decay","env1_sustain","filt1_cutoff",
                                       juce::String ("oscA_")+colour[engine],"oscA_pos","env1_attack","env1_decay","filt1_cutoff" };
            for (int j = 0; j < 9 && ! cancel; ++j)
            {
                auto base = best.patch;
                for (float dir : { -1.0f, 1.0f })
                {
                    if (cancel) break;
                    auto p = base;
                    vary (p,reg.def (reg.find (coords[j])),dir * (j < 5 ? .17f : .06f));
                    auto next = evaluate (p);
                    if (next.loss < best.loss) best = std::move (next);
                }
            }
        }
    }
    if (cancel) { results.clear(); message = "Cancelled"; }
    else
    {
        rank();
        if (results.size() > 6) results.resize (6);
        int index = 0;
        for (auto& result : results)
        {
            auto& p = result.patch;
            p.description = "From " + p.name;
            p.name = (match ? file.getFileNameWithoutExtension() : anchor.name) + " " + juce::String (++index);
            detach (p);
        }
        message = match ? "Closest sounds   /   " + juce::String (juce::roundToInt (target.hz)) + " Hz" : "Closest variations first";
        progress = 1;
    }
    done = true;
}
}
