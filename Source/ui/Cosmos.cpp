#include "Cosmos.h"
#include "../PluginProcessor.h"

namespace planets
{
namespace
{
std::array<juce::Image, kNumPlanets>& thumbCache()
{
    static std::array<juce::Image, kNumPlanets> t;
    return t;
}

const float kMoonR[4] = { 7.0f, 5.5f, 6.5f, 4.5f };
} // namespace

void releaseCosmosCaches() { for (auto& im : thumbCache()) im = {}; }

namespace
{
} // namespace

CosmosView::CosmosView (PlanetsProcessor& p) : proc (p)
{
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);
    prevBtn.setTooltip ("Previous world");
    nextBtn.setTooltip ("Next world");
    prevBtn.onClick = [this] { if (onPlanetChosen) onPlanetChosen ((proc.planetIndex.load() + kNumPlanets - 1) % kNumPlanets); };
    nextBtn.onClick = [this] { if (onPlanetChosen) onPlanetChosen ((proc.planetIndex.load() + 1) % kNumPlanets); };
    themeBox.addItemList (themeNames(), 1);
    themeBox.setSelectedItemIndex (proc.themeIndex.load(), juce::dontSendNotification);
    themeBox.onChange = [this] { if (onThemeChosen) onThemeChosen (themeBox.getSelectedItemIndex()); };
    themeBox.setTooltip ("Colour theme");
    addAndMakeVisible (themeBox);
    planetChanged();
}

void CosmosView::planetChanged()
{
    const int pi = proc.planetIndex.load();
    worldPresets.clear();
    const auto& f = PresetLibrary::factory();
    for (size_t i = 0; i < f.size(); ++i)
        if (f[i].planet == pi) worldPresets.push_back ((int) i);
    themeBox.setSelectedItemIndex (proc.themeIndex.load(), juce::dontSendNotification);
    // keep the chosen world visible in the strip
    if (! thumbRects.empty() && stripR.getWidth() > 0)
    {
        const int cell = thumbRects[0].getWidth();
        const int x = pi * cell - stripOffset;
        if (x < 0 || x + cell > stripR.getWidth())
            stripOffset = juce::jlimit (0, juce::jmax (0, kNumPlanets * cell - stripR.getWidth()), pi * cell - stripR.getWidth() / 2);
    }
    for (auto& t : trails) t.clear();
    resized();
    repaint();
}

void CosmosView::themeChanged()
{
    themeBox.setSelectedItemIndex (proc.themeIndex.load(), juce::dontSendNotification);
    stars = {};
    repaint();
}

void CosmosView::resized()
{
    auto r = getLocalBounds();
    stripR = r.removeFromBottom (86).reduced (8, 4);
    infoR = r.removeFromRight (420).reduced (8, 6);
    sky = r;
    radius = juce::jmin ((float) sky.getHeight() * 0.33f, (float) sky.getWidth() * 0.19f);
    centre = { (float) sky.getCentreX(), (float) sky.getCentreY() + 6.0f };
    big.setup (proc.planetIndex.load(), juce::roundToInt (radius * 2.0f));

    auto head = infoR.reduced (16, 12).removeFromTop (40);
    nextBtn.setBounds (head.removeFromRight (34).withSizeKeepingCentre (32, 28));
    prevBtn.setBounds (head.removeFromRight (38).withSizeKeepingCentre (32, 28));
    auto tb = infoR.reduced (16, 12).removeFromBottom (28);
    themeBox.setBounds (tb.removeFromRight (220));
    presetListR = infoR.reduced (16, 12).withTrimmedTop (232).withTrimmedBottom (40);

    thumbRects.clear();
    const int cell = 66;
    for (int i = 0; i < kNumPlanets; ++i)
        thumbRects.push_back ({ stripR.getX() + i * cell - stripOffset, stripR.getY(), cell, stripR.getHeight() });
    stars = {};
}

void CosmosView::buildStars()
{
    const auto& t = theme();
    const int w = juce::jmax (1, sky.getWidth()), h = juce::jmax (1, sky.getHeight());
    juce::Image img (juce::Image::RGB, w, h, true);
    {
        juce::Graphics g (img);
        g.fillAll (t.bg.darker (0.6f));
        juce::Random rnd (4242);
        for (int k = 0; k < 3; ++k)
        {
            const float cx = rnd.nextFloat() * (float) w, cy = rnd.nextFloat() * (float) h;
            const float rr = (0.35f + 0.4f * rnd.nextFloat()) * (float) juce::jmax (w, h);
            const auto c = (k == 0 ? t.accent : (k == 1 ? t.accent2 : t.mod)).withAlpha (0.07f);
            juce::ColourGradient cg (c, cx, cy, c.withAlpha (0.0f), cx + rr, cy, true);
            g.setGradientFill (cg);
            g.fillEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
        }
        const int n = w * h / 700;
        for (int i = 0; i < n; ++i)
        {
            const float x = rnd.nextFloat() * (float) w, y = rnd.nextFloat() * (float) h;
            const float b = std::pow (rnd.nextFloat(), 3.0f);
            const float s = 0.6f + 1.6f * b;
            const float hue = rnd.nextFloat();
            auto c = hue < 0.2f ? juce::Colour (0xffbcd2ff) : (hue < 0.3f ? juce::Colour (0xffffe2b8) : juce::Colours::white);
            g.setColour (c.withAlpha (0.25f + 0.75f * b));
            g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
            if (b > 0.85f)
            {
                g.setColour (c.withAlpha (0.25f));
                g.drawLine (x - 5.0f, y, x + 5.0f, y, 0.6f);
                g.drawLine (x, y - 5.0f, x, y + 5.0f, 0.6f);
            }
        }
        juce::ColourGradient vig (juce::Colours::transparentBlack, (float) w * 0.5f, (float) h * 0.5f,
                                  juce::Colours::black.withAlpha (0.55f), 0.0f, 0.0f, true);
        g.setGradientFill (vig);
        g.fillRect (0, 0, w, h);
    }
    stars = juce::NativeImageType().convert (img);
}

void CosmosView::paintOrbits (juce::Graphics& g, bool front)
{
    const auto& t = theme();
    float fit = 1.0f;
    for (int i = 0; i < kNumOrbits; ++i)
    {
        const float e = proc.apvts.getRawParameterValue ("orb" + juce::String (i + 1) + "_ecc")->load();
        const float a = radius * (1.5f + 0.34f * (float) i);
        fit = juce::jmin (fit, (float) sky.getWidth() * 0.47f / ((1.0f + e) * a));
    }
    for (int i = 0; i < kNumOrbits; ++i)
    {
        const juce::String pre = "orb" + juce::String (i + 1) + "_";
        const float e = proc.apvts.getRawParameterValue (pre + "ecc")->load();
        const float incl = proc.apvts.getRawParameterValue (pre + "tilt")->load() * 1.5707963f;
        const float a = radius * (1.5f + 0.34f * (float) i) * fit;
        const float b = std::sqrt (1.0f - e * e);
        juce::Path path;
        bool started = false;
        for (int k = 0; k <= 128; ++k)
        {
            const float E = juce::MathConstants<float>::twoPi * (float) k / 128.0f;
            const float cy = b * std::sin (E);
            const bool isFront = cy * std::cos (incl) > 0.0f;
            const float x = centre.x + (std::cos (E) - e) * a, y = centre.y + cy * std::sin (incl) * a;
            if (isFront != front) { started = false; continue; }
            if (! started) { path.startNewSubPath (x, y); started = true; }
            else path.lineTo (x, y);
        }
        g.setColour (t.accent2.withAlpha (front ? 0.45f : 0.22f));
        g.strokePath (path, juce::PathStrokeType (1.0f));

        if ((mz[(size_t) i] > 0.0f) != front) continue;
        const float px = centre.x + mx[(size_t) i] * a, py = centre.y + my[(size_t) i] * a;
        auto& tr = trails[(size_t) i];
        for (size_t k = 1; k < tr.size(); ++k)
        {
            const float al = (float) k / (float) tr.size();
            g.setColour (t.accent2.withAlpha (0.25f * al));
            g.drawLine (centre.x + tr[k - 1].x * a, centre.y + tr[k - 1].y * a, centre.x + tr[k].x * a, centre.y + tr[k].y * a, 1.0f + al);
        }
        const float mr = kMoonR[i] * juce::jmax (0.8f, radius / 140.0f);
        const float out = proc.engine.display.orbOut[(size_t) i].load();
        g.setColour (t.accent2.withAlpha (0.18f + 0.3f * out));
        g.fillEllipse (px - mr * 2.2f, py - mr * 2.2f, mr * 4.4f, mr * 4.4f);
        juce::ColourGradient mg (juce::Colours::white, px - mr * 0.5f, py - mr * 0.5f, t.accent2.darker (0.7f), px + mr, py + mr, true);
        g.setGradientFill (mg);
        g.fillEllipse (px - mr, py - mr, mr * 2.0f, mr * 2.0f);
        g.setColour (wellText().withAlpha (0.6f));
        g.setFont (Fonts::ui (12.5f));
        g.drawText ("Orb " + juce::String (i + 1), (int) (px + mr + 3.0f), (int) (py - 7.0f), 50, 14, juce::Justification::centredLeft, false);
    }
}

void CosmosView::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const int resolved = resolveTheme (proc.themeIndex.load(), proc.planetIndex.load());
    if (! stars.isValid() || starsTheme != resolved) { starsTheme = resolved; buildStars(); }
    g.drawImageAt (stars, sky.getX(), sky.getY());

    g.saveState();
    g.reduceClipRegion (sky);
    paintOrbits (g, false);

    // audio halo: the output signal wrapped around the world as radial ticks
    {
        const auto& d = proc.engine.display;
        const int N = EngineDisplay::kScopeSize;
        const int w = d.scopeWrite.load();
        const int ticks = 144;
        const float r0 = radius * 1.16f;
        juce::Path halo;
        for (int k = 0; k < ticks; ++k)
        {
            float peak = 0.0f;
            for (int j = 0; j < 8; ++j)
                peak = juce::jmax (peak, std::abs (d.scope[(size_t) ((w - (ticks - k) * 8 + j + 4 * N) % N)]));
            const float len = 2.0f + juce::jmin (1.0f, peak) * radius * 0.22f;
            const float ang = juce::MathConstants<float>::twoPi * (float) k / (float) ticks;
            const float sx = std::sin (ang), cy = -std::cos (ang);
            halo.startNewSubPath (centre.x + r0 * sx, centre.y + r0 * cy);
            halo.lineTo (centre.x + (r0 + len) * sx, centre.y + (r0 + len) * cy);
        }
        g.setColour (t.accent2.withAlpha (0.12f + 0.38f * energy));
        g.strokePath (halo, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    big.draw (g, centre, time, juce::jlimit (0.0f, 1.0f, energy * 2.0f + flash));

    // eclipse shadows of moons in front of the disc
    {
        float fit = 1.0f;
        for (int i = 0; i < kNumOrbits; ++i)
        {
            const float e = proc.apvts.getRawParameterValue ("orb" + juce::String (i + 1) + "_ecc")->load();
            fit = juce::jmin (fit, (float) sky.getWidth() * 0.47f / ((1.0f + e) * radius * (1.5f + 0.34f * (float) i)));
        }
        g.saveState();
        juce::Path disc;
        disc.addEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
        g.reduceClipRegion (disc);
        for (int i = 0; i < kNumOrbits; ++i)
        {
            if (mz[(size_t) i] <= 0.0f) continue;
            const float a = radius * (1.5f + 0.34f * (float) i) * fit;
            const float px = centre.x + mx[(size_t) i] * a + 0.35f * radius, py = centre.y + my[(size_t) i] * a + 0.18f * radius;
            const float sr = kMoonR[i] * 1.8f * juce::jmax (0.8f, radius / 140.0f);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (px - sr, py - sr * 0.85f, sr * 2.0f, sr * 1.7f);
        }
        g.restoreState();
    }
    if (flash > 0.01f)
    {
        g.setColour (t.mod.withAlpha (0.5f * flash));
        const float fr = radius * (1.05f + 0.25f * (1.0f - flash));
        g.drawEllipse (centre.x - fr, centre.y - fr, fr * 2.0f, fr * 2.0f, 2.0f + 3.0f * flash);
    }
    paintOrbits (g, true);
    g.restoreState();

    // overlay text in the sky
    {
        const auto& info = planetInfo (proc.planetIndex.load());
        auto r = sky.reduced (18, 14);
        g.setColour (wellText().withAlpha (0.9f));
        g.setFont (Fonts::ui (15.0f, true));
        g.drawText ("Cosmos", r.removeFromTop (20), juce::Justification::topLeft, false);
        g.setColour (wellDim());
        g.setFont (Fonts::ui (14.0f));
        g.drawText ("Moons are the orbit modulators; a transit across the world fires an eclipse", r.removeFromTop (20),
                    juce::Justification::topLeft, false);
        auto bottom = sky.reduced (18, 12).removeFromBottom (18);
        const int lock = (int) proc.apvts.getRawParameterValue ("orb_lock")->load();
        const float grav = proc.apvts.getRawParameterValue ("orb_gravity")->load();
        g.setFont (Fonts::mono (13.0f));
        g.drawText ("Gravity " + juce::String (grav, 2) + juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) + "    Resonance "
                    + Choices::orbitLocks()[lock].toLowerCase() + "    Eclipses " + juce::String (proc.engine.display.eclipses.load()),
                    bottom, juce::Justification::centredLeft, false);
        juce::ignoreUnused (info);
    }

    // info panel
    {
        const int pi = proc.planetIndex.load();
        const auto& info = planetInfo (pi);
        drawPanel (g, infoR.toFloat(), {});
        auto a = infoR.reduced (16, 12);
        auto head = a.removeFromTop (40);
        g.setColour (t.text);
        g.setFont (Fonts::ui (26.0f, true));
        g.drawFittedText (juce::String (info.name), head.withTrimmedRight (80), juce::Justification::centredLeft, 1, 0.6f);
        g.setColour (t.dim);
        g.setFont (Fonts::ui (15.0f));
        g.drawText (sentenceCase (juce::String (info.kind)) + juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")) + juce::String (info.system),
                    a.removeFromTop (22), juce::Justification::centredLeft, false);
        a.removeFromTop (10);
        g.setFont (Fonts::ui (13.0f));
        g.drawText ("Sound", a.removeFromTop (16), juce::Justification::centredLeft, false);
        g.setColour (t.text);
        g.setFont (Fonts::regular (16.5f));
        g.drawFittedText (info.sound, a.removeFromTop (48), juce::Justification::topLeft, 3, 0.9f);
        g.setColour (t.dim);
        g.setFont (Fonts::ui (13.0f));
        g.drawText ("Fact", a.removeFromTop (16), juce::Justification::centredLeft, false);
        g.setColour (t.text.withAlpha (0.85f));
        g.setFont (Fonts::regular (16.0f));
        g.drawFittedText (info.fact, a.removeFromTop (44), juce::Justification::topLeft, 2, 0.9f);
        a.removeFromTop (8);
        g.setColour (t.dim);
        g.setFont (Fonts::ui (13.0f));
        g.drawText ("Sounds of this world", a.removeFromTop (16), juce::Justification::centredLeft, false);

        presetRows.clear();
        auto list = presetListR;
        const int rh = 24;
        const auto& f = PresetLibrary::factory();
        for (size_t k = 0; k < worldPresets.size() && list.getHeight() >= rh; ++k)
        {
            auto row = list.removeFromTop (rh);
            presetRows.push_back (row);
            const auto& pr = f[(size_t) worldPresets[k]];
            const bool cur = worldPresets[k] == proc.currentFactoryIndex;
            if (cur || (int) k == hoverPreset)
            {
                g.setColour (t.text.withAlpha (cur ? 0.075f : 0.045f));
                g.fillRoundedRectangle (row.toFloat(), 4.0f);
            }
            if (cur)
            {
                g.setColour (t.accent);
                g.fillRect (row.getX(), row.getY() + 5, 2, row.getHeight() - 10);
            }
            g.setColour (t.text);
            g.setFont (Fonts::ui (15.5f, cur));
            g.drawText (pr.name, row.withTrimmedLeft (10), juce::Justification::centredLeft, false);
            g.setColour (t.dim);
            g.setFont (Fonts::ui (13.5f));
            g.drawText (pr.category, row.withTrimmedRight (8), juce::Justification::centredRight, false);
        }
        g.setColour (t.dim);
        g.setFont (Fonts::ui (13.0f));
        g.drawText ("Finish", infoR.reduced (16, 12).removeFromBottom (28), juce::Justification::centredLeft, false);
    }

    // world strip
    {
        drawWell (g, stripR.toFloat(), 8.0f);
        g.saveState();
        g.reduceClipRegion (stripR);
        const int pi = proc.planetIndex.load();
        for (int i = 0; i < kNumPlanets; ++i)
        {
            auto r = thumbRects[(size_t) i];
            if (r.getRight() < stripR.getX() || r.getX() > stripR.getRight()) continue;
            if (i == pi)
            {
                g.setColour (wellText().withAlpha (0.08f));
                g.fillRoundedRectangle (r.reduced (2).toFloat(), 6.0f);
                g.setColour (t.accent);
                g.fillRoundedRectangle (juce::Rectangle<float> (14.0f, 2.0f).withCentre ({ (float) r.getCentreX(), (float) r.getBottom() - 3.0f }), 1.0f);
            }
            const auto& img = thumbCache()[(size_t) i];
            auto box = r.reduced (6).withTrimmedBottom (14);
            g.setOpacity (1.0f);
            if (img.isValid())
                g.drawImageWithin (img, box.getX(), box.getY(), box.getWidth(), box.getHeight(), juce::RectanglePlacement::centred);
            else
            {
                g.setColour (t.outline);
                g.drawEllipse (box.toFloat().withSizeKeepingCentre (30.0f, 30.0f), 1.0f);
            }
            g.setColour (i == pi ? wellText() : wellDim());
            g.setFont (Fonts::ui (12.5f, i == pi));
            g.drawFittedText (juce::String (planetInfo (i).name), r.removeFromBottom (18).withTrimmedBottom (4), juce::Justification::centred, 1, 0.7f);
        }
        g.restoreState();
    }
}

void CosmosView::refresh (double now)
{
    const double dt = lastNow > 0.0 ? juce::jlimit (0.0, 0.1, now - lastNow) : 0.0;
    lastNow = now;
    time += dt;
    ++frame;
    const auto& d = proc.engine.display;
    energy = energy * 0.85f + 0.15f * juce::jlimit (0.0f, 1.0f, d.energy.load() * 3.0f);
    const int ecl = d.eclipses.load();
    if (ecl != lastEclipses) { lastEclipses = ecl; flash = 1.0f; }
    flash *= 0.9f;
    for (int i = 0; i < kNumOrbits; ++i)
    {
        mx[(size_t) i] = d.orbX[(size_t) i].load();
        my[(size_t) i] = d.orbY[(size_t) i].load();
        mz[(size_t) i] = d.orbZ[(size_t) i].load();
        auto& tr = trails[(size_t) i];
        tr.push_back ({ mx[(size_t) i], my[(size_t) i] });
        if (tr.size() > 18) tr.erase (tr.begin());
    }
    auto& tc = thumbCache();
    for (int i = 0; i < kNumPlanets; ++i)
        if (! tc[(size_t) i].isValid())
        {
            tc[(size_t) i] = juce::NativeImageType().convert (PlanetRenderer::snapshot (i, 46, 2.0));
            repaint (stripR);
            break;
        }
    repaint (sky);
}

void CosmosView::mouseDown (const juce::MouseEvent& e)
{
    if (stripR.contains (e.getPosition()))
    {
        for (int i = 0; i < kNumPlanets; ++i)
            if (thumbRects[(size_t) i].contains (e.getPosition()))
            {
                if (onPlanetChosen) onPlanetChosen (i);
                return;
            }
    }
    for (size_t k = 0; k < presetRows.size(); ++k)
        if (presetRows[k].contains (e.getPosition()))
        {
            if (onLoadFactoryPreset) onLoadFactoryPreset (worldPresets[k]);
            repaint (infoR);
            return;
        }
}

void CosmosView::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (size_t k = 0; k < presetRows.size(); ++k)
        if (presetRows[k].contains (e.getPosition())) h = (int) k;
    if (h != hoverPreset) { hoverPreset = h; repaint (infoR); }
}

void CosmosView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! stripR.contains (e.getPosition())) return;
    const int cell = thumbRects.empty() ? 66 : thumbRects[0].getWidth();
    stripOffset = juce::jlimit (0, juce::jmax (0, kNumPlanets * cell - stripR.getWidth()),
                                stripOffset - juce::roundToInt ((w.deltaY + w.deltaX) * 240.0f));
    resized();
    repaint (stripR);
}

} // namespace planets
