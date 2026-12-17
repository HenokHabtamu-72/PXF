#include "BodyView.h"
#include "../PluginProcessor.h"

namespace planets
{
BodyStrings::BodyStrings (PlanetsProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (false, false);
}

void BodyStrings::refresh()
{
    const auto& body = proc.engine.physical;
    const int n = juce::jlimit (0, kBodyStrings, body.stringCount.load (std::memory_order_relaxed));
    bool changed = n != count;
    count = n;
    float any = 0.0f;
    for (int s = 0; s < kBodyStrings; ++s)
    {
        const float raw = body.stringLevel[(size_t) s].load (std::memory_order_relaxed);
        const float db = raw > 1.0e-7f ? 20.0f * std::log10 (raw) : -140.0f;
        const float target = s < count ? juce::jlimit (0.0f, 1.0f, (db + 45.0f) / 42.0f) : 0.0f;
        level[(size_t) s] += (target - level[(size_t) s]) * (target > level[(size_t) s] ? 0.6f : 0.18f);
        const float nn = body.stringNote[(size_t) s].load (std::memory_order_relaxed);
        if (nn != note[(size_t) s]) { note[(size_t) s] = nn; changed = true; }
        // visual vibration: slow enough to see, faster for higher strings
        phase[(size_t) s] += 0.55f + 0.035f * juce::jlimit (0.0f, 60.0f, nn - 30.0f);
        if (phase[(size_t) s] > juce::MathConstants<float>::twoPi) phase[(size_t) s] -= juce::MathConstants<float>::twoPi;
        any = juce::jmax (any, level[(size_t) s]);
    }
    if (changed || any > 0.004f || moving) repaint();
    moving = any > 0.004f;
}

void BodyStrings::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const auto bounds = getLocalBounds().toFloat();
    drawWell (g, bounds, 7.0f);
    auto area = bounds.reduced (16.0f, 10.0f);
    const auto labels = area.removeFromBottom (14.0f);
    area.removeFromBottom (4.0f);

    if (count == 0)
    {
        g.setColour (wellGrid());
        const int ghost = 12;
        for (int s = 0; s < ghost; ++s)
        {
            const float x = area.getX() + area.getWidth() * ((float) s + 0.5f) / (float) ghost;
            g.drawVerticalLine ((int) x, area.getY() + 4.0f, area.getBottom());
        }
        g.setColour (wellDim());
        g.setFont (Fonts::ui (13.0f));
        g.drawText ("Switch the body on: every voice rings into it", bounds.reduced (12.0f), juce::Justification::centred, false);
        return;
    }

    const float spacing = area.getWidth() / (float) count;
    g.setFont (Fonts::mono (11.0f));
    for (int s = 0; s < count; ++s)
    {
        const float lv = level[(size_t) s];
        const float x = area.getX() + spacing * ((float) s + 0.5f);
        const float y0 = area.getY() + 5.0f, y1 = area.getBottom();
        const float bulge = lv * juce::jmin (7.0f, spacing * 0.32f) * std::sin (phase[(size_t) s]);
        juce::Path p;
        p.startNewSubPath (x, y0);
        p.quadraticTo (x + 2.0f * bulge, (y0 + y1) * 0.5f, x, y1);
        g.setColour (t.accent2.withAlpha (0.16f + 0.84f * lv));
        g.strokePath (p, juce::PathStrokeType (1.1f + 0.9f * lv));
        // the pegs the strings hang from
        g.setColour (wellDim());
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ x, y0 - 1.0f }));
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ x, y1 + 1.0f }));
        const auto name = juce::MidiMessage::getMidiNoteName (juce::roundToInt (note[(size_t) s]), true, true, 4);
        g.setColour (lv > 0.15f ? wellText() : wellDim());
        g.drawText (name, juce::Rectangle<float> (spacing + 6.0f, labels.getHeight()).withCentre ({ x, labels.getCentreY() }),
                    juce::Justification::centred, false);
    }
}
} // namespace planets
