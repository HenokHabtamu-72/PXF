// The Modal engine's display: the object's modes as a comb on a log-ratio axis.
#include "Pages.h"
#include "../PluginProcessor.h"
#include "../engine/PhysicalEngine.h"
#include "../engine/PhysicalParams.h"

namespace planets
{
void OscDisplay::paintModal (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& t = theme();
    PhysicalOscBlock b;
    b.material = juce::jlimit (0, kNumMaterials - 1, (int) std::lround (pv ("md_material")));
    b.exciter = juce::jlimit (0, kNumExciters - 1, (int) std::lround (pv ("md_exciter")));
    b.morph = pv ("md_morph");
    b.stiff = pv ("md_stiff");
    b.decay = pv ("md_decay");
    b.bright = pv ("md_bright");
    b.pos = pv ("md_pos");
    b.width = pv ("md_width");
    b.hard = pv ("md_hard");
    b.couple = pv ("md_couple");
    b.body2 = pv ("md_body2");
    b.modes = (int) std::lround (pv ("md_modes"));

    float ratios[kMaxModes] {}, levels[kMaxModes] {}, decays[kMaxModes] {};
    const int n = Physical::describe (b, 48.0f, ratios, levels, decays, kMaxModes);
    float maxR = 8.0f, maxL = 1.0e-6f;
    for (int k = 0; k < n; ++k)
    {
        maxR = juce::jmax (maxR, ratios[k]);
        maxL = juce::jmax (maxL, levels[k]);
    }
    constexpr float minR = 0.4f;
    const float top = maxR * 1.1f;
    const auto area = r.reduced (18.0f, 28.0f);
    auto xOf = [&] (float ratio) { return area.getX() + area.getWidth() * std::log (ratio / minR) / std::log (top / minR); };

    // the coupled twin: a dimmer comb behind, shifted by its tuning
    if (b.couple > 0.001f)
    {
        const float shift = std::exp2 (b.body2 / 12.0f);
        g.setColour (wellDim().withMultipliedAlpha (0.4f + 0.6f * b.couple));
        for (int k = 0; k < n / 2; ++k)
        {
            const float rr = ratios[k] * shift;
            if (rr < minR || rr > top) continue;
            const float h = area.getHeight() * 0.55f * std::sqrt (juce::jlimit (0.0f, 1.0f, levels[k] / maxL));
            const float x = xOf (rr);
            g.fillRect (juce::Rectangle<float> (x - 0.5f, area.getBottom() - h, 1.0f, h));
        }
    }

    // the object's modes: height is how loud, brightness is how long it rings
    for (int k = 0; k < n; ++k)
    {
        const float v = std::sqrt (juce::jlimit (0.0f, 1.0f, levels[k] / maxL));
        const float ring = juce::jlimit (0.0f, 1.0f, std::log10 (juce::jmax (0.01f, decays[k]) * 100.0f) / 3.3f);
        const float x = xOf (ratios[k]);
        const float h = juce::jmax (2.0f, v * area.getHeight());
        g.setColour (t.accent2.withAlpha (0.22f + 0.73f * ring));
        g.fillRect (juce::Rectangle<float> (x - 0.9f, area.getBottom() - h, 1.8f, h));
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ x, area.getBottom() - h }));
    }

    // ratio scale under the comb
    g.setFont (Fonts::mono (11.0f));
    g.setColour (wellDim());
    for (float q = 1.0f; q <= top; q *= 2.0f)
    {
        const float x = xOf (q);
        if (x > area.getRight() - 80.0f) break;
        g.drawText (juce::String ((int) q) + "x", juce::Rectangle<float> (34.0f, 12.0f).withCentre ({ x, area.getBottom() + 12.0f }),
                    juce::Justification::centred, false);
    }

    // header: the object and how it is played
    const auto& mats = PhysicalChoices::materials();
    const auto& excs = PhysicalChoices::exciters();
    juce::String obj = mats[b.material];
    if (b.morph > 0.02f)
        obj << " to " << mats[(b.material + 1) % kNumMaterials].toLowerCase() << " " << juce::String (juce::roundToInt (b.morph * 100.0f)) << "%";
    const auto head = r.reduced (12.0f, 8.0f).removeFromTop (16.0f);
    const auto f = Fonts::ui (14.0f);
    g.setFont (f);
    g.setColour (wellText());
    g.drawText (obj, head, juce::Justification::topLeft, false);
    g.setColour (wellDim());
    g.drawText (excs[b.exciter], head.withTrimmedLeft (juce::GlyphArrangement::getStringWidth (f, obj) + 12.0f),
                juce::Justification::topLeft, false);

    g.setFont (Fonts::mono (12.5f));
    g.setColour (wellDim());
    g.drawText (juce::String (n) + " modes", r.reduced (12.0f, 8.0f), juce::Justification::bottomRight, false);
    if (b.couple > 0.001f)
    {
        const int st = juce::roundToInt (b.body2);
        g.drawText (juce::String ("Twin ") + (st > 0 ? "+" : "") + juce::String (st) + " st", r.reduced (12.0f, 8.0f),
                    juce::Justification::topRight, false);
    }
}

} // namespace planets
