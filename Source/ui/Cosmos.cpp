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

void paintStars (juce::Graphics& g, juce::Random& rnd, int w, int h, bool large)
{
    const int n = w * h / 510;
    for (int i = 0; i < n; ++i)
    {
        const float x = rnd.nextFloat() * (float) w, y = rnd.nextFloat() * (float) h;
        const float b = std::pow (rnd.nextFloat(), 3.0f);
        const float s = (large ? 0.9f : 0.7f) + 1.6f * b;
        const float hue = rnd.nextFloat();
        auto c = hue < 0.2f ? juce::Colour (0xffbcd2ff) : (hue < 0.3f ? juce::Colour (0xffffe2b8) : juce::Colours::white);
        g.setColour (c.withAlpha ((large ? 0.46f : 0.33f) * (1.0f - b) + b));
        g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
        if (b > 0.85f)
        {
            g.setColour (c.withAlpha (large ? 0.42f : 0.32f));
            g.drawLine (x - 5.0f, y, x + 5.0f, y, 0.6f);
            g.drawLine (x, y - 5.0f, x, y + 5.0f, 0.6f);
        }
    }
}
} // namespace

void releaseCosmosCaches() { for (auto& im : thumbCache()) im = {}; }

// A borderless, editor-owned window keeps the host's plug-in bounds and DPI unchanged.
class CosmosView::PlanetScreen final : public juce::Component
{
public:
    explicit PlanetScreen (CosmosView& v) : owner (v)
    {
        setOpaque (true);
        setWantsKeyboardFocus (true);
        setName ("Planets");
    }

    void open()
    {
        auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto* monitor = displays.getDisplayForRect (owner.getScreenBounds());
        if (monitor == nullptr) return;
        const auto bounds = monitor->logicalBounds.toNearestInt();
        setBounds (bounds);
        addToDesktop (0);
        setBounds (bounds);
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
        reveal();
    }

    void close()
    {
        owner.turning = false;
        setVisible (false);
        owner.repaint();
    }

    void userTriedToCloseWindow() override { close(); }

    void resized() override
    {
        backdrop = {};
        exitArea = { getWidth() - 185, 18, 160, 46 };
        previous = { 24, getHeight() - 70, 105, 46 };
        next = { 140, getHeight() - 70, 85, 46 };
        prepare();
    }

    void prepare()
    {
        if (getWidth() < 1 || getHeight() < 1) return;
        const int pi = owner.proc.planetIndex.load();
        const auto& info = planetInfo (pi);
        const float outer = juce::jmax (1.0f, info.ringOuter);
        const float tilt = juce::degreesToRadians (info.tiltDeg);
        // Project the ring ellipse to fit both wide and portrait monitors.
        const float v = std::sin (tilt), u = std::cos (tilt);
        const float ry = juce::jmax (1.0f, outer * std::sqrt (v*v + 0.13f*u*u));
        const float rx = juce::jmax (1.0f, outer * std::sqrt (u*u + 0.13f*v*v));
        diameter = juce::jmin (0.84f * (float) getWidth() / rx, 0.76f * (float) getHeight() / ry);
        const float limit = juce::jmin (800.0f, 1560.0f / outer);
        globe.setup (pi, juce::roundToInt (juce::jmin (limit, diameter)));
        repaint();
    }

    void tick (double dt)
    {
        if (globe.planet() != owner.proc.planetIndex.load()) prepare();
        const double before = controls;
        controls = juce::jmax (0.0, controls - dt);
        if (before > 0 && controls < 0.4) repaint();
        else
        {
            const int size = juce::roundToInt ((float) globe.canvasSize() * diameter / (float) globe.diameter()) + 4;
            repaint (getLocalBounds().withSizeKeepingCentre (size, size));
        }
    }

    void paint (juce::Graphics& g) override
    {
        if (! backdrop.isValid())
        {
            juce::Image img (juce::Image::RGB, getWidth(), getHeight(), true);
            {
                juce::Graphics bg (img);
                const float x = (float) getWidth() * 0.46f, y = (float) getHeight() * 0.4f;
                bg.setGradientFill (juce::ColourGradient (juce::Colour (0xff102039), x, y,
                                                          juce::Colour (0xff020408), x + (float) getWidth() * 0.58f, y, true));
                bg.fillAll();
                juce::Random random (4242);
                paintStars (bg, random, getWidth(), getHeight(), true);
            }
            backdrop = juce::NativeImageType().convert (img);
        }
        g.drawImageAt (backdrop, 0, 0);
        if (globe.diameter() <= 0) return;
        {
            juce::Graphics::ScopedSaveState state (g);
            const auto mid = getLocalBounds().getCentre().toFloat();
            const float scale = diameter / (float) globe.diameter();
            g.addTransform (juce::AffineTransform::scale (scale, scale, mid.x, mid.y));
            globe.draw (g, mid, owner.time, owner.energy, owner.turns);
        }
        if (controls <= 0) return;
        const float alpha = (float) juce::jmin (1.0, controls / 0.4);
        g.setColour (juce::Colours::white.withAlpha (alpha));
        g.setFont (Fonts::title (31));
        g.drawText (planetInfo (globe.planet()).name, 38, 18, getWidth() - 255, 46, juce::Justification::centredLeft);
        g.setFont (Fonts::ui (19, true));
        g.drawText ("Exit full screen", exitArea, juce::Justification::centred);
        g.drawText ("Previous", previous, juce::Justification::centred);
        g.drawText ("Next", next, juce::Justification::centred);
        if (getWidth() > 680)
        {
            g.setFont (Fonts::ui (16));
            g.setColour (juce::Colours::white.withAlpha (alpha * 0.76f));
            g.drawText (owner.spinPaused ? "Space to resume     /     Esc to exit" : "Drag to rotate     /     Space to pause     /     Esc to exit",
                        getWidth() - 490, getHeight() - 70, 452, 46, juce::Justification::centredRight);
        }
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::spaceKey) { owner.spinPaused = ! owner.spinPaused; reveal(); return true; }
        if (key == juce::KeyPress::escapeKey) { close(); return true; }
        if (key == juce::KeyPress::leftKey) { step (-1); return true; }
        if (key == juce::KeyPress::rightKey) { step (1); return true; }
        return false;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        reveal();
        setMouseCursor (overControl (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::DraggingHandCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pt = e.getPosition();
        if (controls > 0)
        {
            if (exitArea.contains (pt)) { close(); return; }
            if (previous.contains (pt)) { step (-1); return; }
            if (next.contains (pt)) { step (1); return; }
        }
        reveal();
        owner.beginSpin();
    }
    void mouseDrag (const juce::MouseEvent& e) override { owner.dragSpin (e, diameter); repaint(); }
    void mouseUp (const juce::MouseEvent&) override { owner.endSpin(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! overControl (e.getPosition())) close(); }

private:
    bool overControl (juce::Point<int> p) const { return exitArea.contains (p) || previous.contains (p) || next.contains (p); }
    void reveal() { if (controls < 0.4) repaint(); controls = 2.7; }
    void step (int delta)
    {
        reveal();
        if (owner.onPlanetChosen) owner.onPlanetChosen ((owner.proc.planetIndex.load() + kNumPlanets + delta) % kNumPlanets);
    }
    CosmosView& owner;
    PlanetRenderer globe;
    juce::Image backdrop;
    juce::Rectangle<int> exitArea, next, previous;
    double controls = 0;
    float diameter = 1;
};

CosmosView::~CosmosView() = default;

#if defined (PLANETS_OFFLINE_TOOL)
juce::Image CosmosView::fullScreenSnapshot()
{
    PlanetScreen preview (*this);
    preview.setSize (1600, 900);
    return preview.createComponentSnapshot (preview.getLocalBounds());
}
#endif

void CosmosView::visibilityChanged()
{
    if (! isShowing() && screen) screen->close();
}

void CosmosView::openScreen()
{
    turning = false;
    if (screen && screen->isVisible()) return;
    spinPaused = reducedMotion;
    screen = std::make_unique<PlanetScreen> (*this);
    screen->open();
}

void CosmosView::beginSpin()
{
    turning = true;
    velocity = 0;
    reveal = 1.0f;
    lastDragTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    previousDrag = dragStart = turns;
}

void CosmosView::dragSpin (const juce::MouseEvent& e, float diameter)
{
    if (! turning) return;
    const float tilt = std::fmod (planetInfo (proc.planetIndex.load()).tiltDeg, 180.0f);
    const float angle = juce::degreesToRadians (tilt > 90.0f ? tilt - 180.0f : tilt);
    const float dx = (float) e.getDistanceFromDragStartX(), dy = (float) e.getDistanceFromDragStartY();
    const float distance = dx * std::cos (angle) - dy * std::sin (angle);
    turns = dragStart + (double) distance / (double) juce::jmax (1.0f, diameter * 1.8f);
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const double dt = now - lastDragTime;
    if (dt >= 0.005)
    {
        velocity = juce::jlimit (-0.8, 0.8, (turns - previousDrag) / dt);
        previousDrag = turns;
        lastDragTime = now;
    }
}

void CosmosView::endSpin()
{
    if (reducedMotion || spinPaused || juce::Time::getMillisecondCounterHiRes() * 0.001 - lastDragTime > 0.08)
        velocity = 0;
    turning = false;
}

void CosmosView::setReducedMotion (bool reduce)
{
    spinPaused = reducedMotion = reduce;
    reveal = 1.0f;
    velocity = 0;
    repaint();
}

void CosmosView::mouseUp (const juce::MouseEvent&) { endSpin(); }
void CosmosView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (sky.contains (e.getPosition())) openScreen();
}

CosmosView::CosmosView (PlanetsProcessor& p) : proc (p)
{
    setButtonStyle (expand, ButtonStyle::overlay);
    setButtonStyle (orbitData, ButtonStyle::overlay);
    for (auto* b : { &prevBtn, &nextBtn, &scrollLeft, &scrollRight, &expand, &orbitData })
        b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
    prevBtn.setTitle ("Previous world");
    nextBtn.setTitle ("Next world");
    scrollLeft.setTitle ("Earlier worlds");
    scrollRight.setTitle ("Later worlds");
    addAndMakeVisible (expand);
    expand.onClick = [this] { openScreen(); };
    expand.setTooltip ("Double-click the sky for full screen. Escape returns to Cosmos.");
    addAndMakeVisible (orbitData);
    orbitData.setClickingTogglesState (true);
    orbitData.onClick = [this] { repaint (sky); };
    orbitData.setTooltip ("Show gravity, resonance, eclipses and the four orbit outputs");
    addAndMakeVisible (scrollLeft);
    addAndMakeVisible (scrollRight);
    scrollLeft.setTooltip ("Scroll to earlier worlds");
    scrollRight.setTooltip ("Scroll to later worlds");
    scrollLeft.onClick = [this] { scrollStrip (-9 * cell); };
    scrollRight.onClick = [this] { scrollStrip (9 * cell); };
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
    if (lastPlanet != pi)
    {
        reveal = lastPlanet < 0 || reducedMotion || screen != nullptr ? 1.0f : 0.0f;
        turns = velocity = 0;
        turning = false;
        lastPlanet = pi;
    }
    hoverPreset = -1;
    firstRow = 0;
    worldPresets.clear();
    const auto& f = PresetLibrary::factory();
    for (size_t i = 0; i < f.size(); ++i)
        if (f[i].planet == pi) worldPresets.push_back ((int) i);
    themeBox.setSelectedItemIndex (proc.themeIndex.load(), juce::dontSendNotification);
    for (int k = visibleRows; k < (int) worldPresets.size(); ++k)
        if (worldPresets[(size_t) k] == proc.currentFactoryIndex) firstRow = k - visibleRows + 1;
    // keep the chosen world visible in the strip
    if (! thumbRects.empty() && stripR.getWidth() > 0)
    {
        const int x = pi * cell - stripOffset;
        if (x < 0 || x + cell > stripR.getWidth())
            stripOffset = juce::jlimit (0, juce::jmax (0, kNumPlanets * cell - stripR.getWidth()), (pi - 4) * cell);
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
    if (r.isEmpty()) return;
    const bool initialLayout = stripR.isEmpty();
    infoR = r.removeFromRight (420);
    auto film = r.removeFromBottom (102).reduced (6, 7);
    scrollLeft.setBounds (film.removeFromLeft (28).reduced (2, 14));
    scrollRight.setBounds (film.removeFromRight (28).reduced (2, 14));
    stripR = film;
    const int world = proc.planetIndex.load();
    if (initialLayout && world >= 9)
        stripOffset = juce::jmin (kNumPlanets - 9, world - 4) * cell;
    sky = r;
    radius = juce::jmin ((float) sky.getHeight() * 0.33f, (float) sky.getWidth() * 0.19f);
    centre = { (float) sky.getCentreX(), (float) sky.getCentreY() + 6.0f };
    big.setup (proc.planetIndex.load(), juce::roundToInt (radius * 2.0f));

    orbitData.setBounds (24, sky.getBottom() - 56, 100, 36);
    expand.setBounds (sky.getRight() - 132, 20, 108, 36);
    prevBtn.setBounds (infoR.getRight() - 112, 21, 42, 42);
    nextBtn.setBounds (infoR.getRight() - 70, 21, 42, 42);
    auto inner = infoR.reduced (30, 24);
    themeBox.setBounds (inner.removeFromBottom (30).removeFromRight (220));
    presetListR = inner.withTrimmedTop (103).withHeight (visibleRows * rowH);
    scrollLeft.setEnabled (stripOffset > 0);
    scrollRight.setEnabled (stripOffset + stripR.getWidth() < kNumPlanets * cell);
    thumbRects.clear();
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
        g.fillAll (t.bg.interpolatedWith (juce::Colour (0xff060d19), 0.46f));
        juce::Random rnd (4242);
        for (int k = 0; k < 3; ++k)
        {
            const float cx = rnd.nextFloat() * (float) w, cy = rnd.nextFloat() * (float) h;
            const float rr = (0.35f + 0.4f * rnd.nextFloat()) * (float) juce::jmax (w, h);
            const auto c = (k == 0 ? t.accent2 : juce::Colour (0xff48628a)).withAlpha (0.085f);
            juce::ColourGradient cg (c, cx, cy, c.withAlpha (0.0f), cx + rr, cy, true);
            g.setGradientFill (cg);
            g.fillEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
        }
        // Fixed registration marks are baked into the sky, outside the animation loop.
        const float cx = centre.x, cy = centre.y;
        g.setColour (t.accent2.withAlpha (0.045f));
        for (int i = 0; i < 3; ++i)
        {
            const float rr = radius * (1.23f + (float) i * 0.36f);
            g.drawEllipse (cx - rr, cy - rr, rr * 2, rr * 2, 0.85f);
        }
        g.drawHorizontalLine ((int) cy, 10, (float) w - 10);
        g.drawVerticalLine ((int) cx, 10, (float) h - 10);
        g.setColour (t.accent2.withAlpha (0.22f));
        for (int y = -2; y <= 2; ++y)
            for (int x = -4; x <= 4; ++x)
            {
                const int a = (int) cx + x * 94, b = (int) cy + y * 87;
                g.fillRect (a - 3, b, 7, 1);
                g.fillRect (a, b - 3, 1, 7);
            }
        paintStars (g, rnd, w, h, false);
        juce::ColourGradient vig (juce::Colours::transparentBlack, (float) w * 0.5f, (float) h * 0.5f,
                                  juce::Colours::black.withAlpha (0.55f), 0.0f, 0.0f, true);
        g.setGradientFill (vig);
        g.fillRect (0, 0, w, h);
        g.setColour (wellText().withAlpha (0.23f));
        for (int j = -13; j <= 13; ++j)
        {
            const int len = j % 5 == 0 ? 8 : 3;
            for (int x : { 12, w - 12 - len }) g.fillRect (x, h / 2 + j * 10, len, 1);
        }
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
        g.setColour (t.accent2.withAlpha (0.10f + 0.16f * std::abs (out)));
        g.fillEllipse (px - mr * 2.2f, py - mr * 2.2f, mr * 4.4f, mr * 4.4f);
        juce::ColourGradient mg (juce::Colours::white, px - mr * 0.5f, py - mr * 0.5f, t.accent2.darker (0.7f), px + mr, py + mr, true);
        g.setGradientFill (mg);
        g.fillEllipse (px - mr, py - mr, mr * 2.0f, mr * 2.0f);
        if (! orbitData.getToggleState()) continue;
        g.setColour (wellText().withAlpha (0.84f));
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
            const float len = (k % 6 == 0 ? 9.0f : 3.0f) + juce::jmin (1.0f, peak) * radius * 0.22f;
            const float ang = juce::MathConstants<float>::twoPi * (float) k / (float) ticks;
            const float sx = std::sin (ang), cy = -std::cos (ang);
            halo.startNewSubPath (centre.x + r0 * sx, centre.y + r0 * cy);
            halo.lineTo (centre.x + (r0 + len) * sx, centre.y + (r0 + len) * cy);
        }
        g.setColour (t.accent2.withAlpha (0.26f + 0.52f * energy));
        g.strokePath (halo, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    {
        juce::Graphics::ScopedSaveState state (g);
        const float remaining = 1.0f - reveal;
        const float scale = 1.0f - 0.075f * remaining * remaining * remaining;
        if (scale < 1) g.addTransform (juce::AffineTransform::scale (scale, scale, centre.x, centre.y));
        big.draw (g, centre, time, juce::jlimit (0.0f, 1.0f, energy * 2.0f + flash), turns);
    }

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

    const int pi = proc.planetIndex.load();
    const auto& info = planetInfo (pi);
    if (orbitData.getToggleState())
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xed05080c), 40, 58, juce::Colour (0x0005080c), 310, 58, true));
        g.fillRect (0, 0, 355, 335);
        g.setColour (wellText());
        g.setFont (Fonts::ui (17, true));
        g.drawFittedText (juce::String (info.kind) + ", " + info.system, 32, 31, 278, 24, juce::Justification::centredLeft, 1);
        g.setFont (Fonts::regular (16));
        g.drawFittedText (info.fact, 32, 61, 232, 64, juce::Justification::topLeft, 3);
        auto bar = sky.reduced (30, 24).withTrimmedLeft (121).removeFromBottom (20);
        const int lock = (int) proc.apvts.getRawParameterValue ("orb_lock")->load();
        const float grav = proc.apvts.getRawParameterValue ("orb_gravity")->load();
        auto reading = [&] (const juce::String& label, const juce::String& value, int width)
        {
            auto field = bar.removeFromLeft (width);
            g.setFont (Fonts::ui (14));
            g.setColour (wellDim());
            g.drawText (label, field.removeFromLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label)) + 9),
                        juce::Justification::centredLeft);
            g.setFont (Fonts::mono (14));
            g.setColour (wellText());
            g.drawText (value, field, juce::Justification::centredLeft);
        };
        reading ("Gravity", juce::String (grav, 2) + juce::String (juce::CharPointer_UTF8 ("\xc3\x97")), 120);
        reading ("Resonance", Choices::orbitLocks()[lock], 210);
        reading ("Eclipses", juce::String (proc.engine.display.eclipses.load()), 114);

        // Monitor the modulation signals sent by the four moons.
        const int x = sky.getRight() - 147;
        for (int i = 0; i < kNumOrbits; ++i)
        {
            const int y = sky.getBottom() - 82 + i * 18;
            g.setFont (Fonts::mono (13));
            g.setColour (wellDim());
            g.drawText ("Orb " + juce::String (i + 1), x, y - 8, 40, 16, juce::Justification::centredLeft);
            float level = std::abs (proc.engine.display.orbOut[(size_t) i].load());
            for (int k = 0; k < 18; ++k)
            {
                g.setColour (t.accent2.withAlpha (level * 18 > (float) k ? 0.93f : 0.17f));
                g.fillRect (x + 45 + k * 4, y - 3, 2, 6);
            }
        }
    }

    {
        auto inner = infoR.reduced (30, 24);
        auto header = inner.removeFromTop (40).withTrimmedRight (88);
        g.setColour (t.text);
        g.setFont (Fonts::title (37).withExtraKerningFactor (-0.012f));
        g.drawFittedText (info.name, header, juce::Justification::centredLeft, 1);
        g.setColour (t.dim);
        g.setFont (Fonts::regular (17.5f));
        g.drawFittedText (info.sound, inner.removeFromTop (50), juce::Justification::centredLeft, 2);
        drawWell (g, presetListR.expanded (4, 4).toFloat(), 6.0f);
        presetRows.clear();
        auto list = presetListR;
        const auto& f = PresetLibrary::factory();
        for (int k = firstRow; k < (int) worldPresets.size() && list.getHeight() >= rowH; ++k)
        {
            auto row = list.removeFromTop (rowH);
            presetRows.push_back (row);
            const int index = worldPresets[(size_t) k];
            const auto& pr = f[(size_t) index];
            const bool cur = index == proc.currentFactoryIndex;
            if (cur || k - firstRow == hoverPreset)
            {
                g.setColour (wellText().withAlpha (cur ? 0.13f : 0.065f));
                g.fillRoundedRectangle (row.toFloat(), 3.0f);
            }
            if (cur)
            {
                g.setColour (t.accent);
                g.fillEllipse ((float) row.getX() + 11, (float) row.getCentreY() - 3, 6, 6);
            }
            row.removeFromLeft (27);
            g.setColour (wellDim());
            g.setFont (Fonts::ui (14));
            g.drawText (pr.category, row.removeFromRight (92).withTrimmedRight (13), juce::Justification::centredRight);
            g.setColour (wellText());
            g.setFont (Fonts::ui (17, cur));
            g.drawFittedText (pr.name, row, juce::Justification::centredLeft, 1);
        }
        if ((int) worldPresets.size() > visibleRows)
        {
            const float unit = (float) presetListR.getHeight() / (float) worldPresets.size();
            g.setColour (wellDim());
            g.fillRect ((float) presetListR.getRight() - 2, (float) presetListR.getY() + unit * (float) firstRow, 2.0f, unit * visibleRows);
        }
        auto finish = inner.removeFromBottom (30);
        g.setColour (t.text);
        g.setFont (Fonts::ui (16, true));
        g.drawText ("Finish", finish, juce::Justification::centredLeft);
        drawGroove (g, (float) inner.getX(), (float) inner.getRight(), (float) finish.getY() - 12);
        g.setFont (Fonts::title (23));
        g.setColour (t.text);
        g.drawText ("Macros", inner.getX(), 461, 170, 36, juce::Justification::centredLeft);
    }

    // world strip
    {
        g.setColour (theme().frame);
        g.fillRect (0, sky.getBottom(), sky.getWidth(), 102);
        g.saveState();
        g.reduceClipRegion (stripR);
        for (int i = 0; i < kNumPlanets; ++i)
        {
            auto r = thumbRects[(size_t) i];
            if (r.getRight() < stripR.getX() || r.getX() > stripR.getRight()) continue;
            const auto& img = thumbCache()[(size_t) i];
            const auto growth = juce::roundToInt (hoverLevel[(size_t) i] * 4);
            auto box = r.reduced (9).withTrimmedBottom (17).expanded (growth);
            if (i == pi)
            {
                g.setColour (t.accent.withAlpha (0.86f));
                g.drawEllipse (box.toFloat().withSizeKeepingCentre (50.0f + growth * 1.5f, 50.0f + growth * 1.5f), 1.4f);
            }
            g.setOpacity (1.0f);
            if (img.isValid())
                g.drawImageWithin (img, box.getX(), box.getY(), box.getWidth(), box.getHeight(), juce::RectanglePlacement::centred);
            else
            {
                g.setColour (t.outline);
                g.drawEllipse (box.toFloat().withSizeKeepingCentre (30.0f, 30.0f), 1.0f);
            }
            g.setColour (i == pi ? t.text : t.dim);
            g.setFont (Fonts::ui (15.0f, i == pi));
            g.drawFittedText (juce::String (planetInfo (i).name), r.removeFromBottom (18).withTrimmedBottom (4), juce::Justification::centred, 1, 0.7f);
        }
        g.restoreState();
    }
}

void CosmosView::refresh (double now)
{
    const double dt = lastNow > 0.0 ? juce::jlimit (0.0, 0.1, now - lastNow) : 0.0;
    lastNow = now;
    if (screen && ! screen->isVisible())
    {
        screen.reset();
        spinPaused = reducedMotion;
        lastEclipses = proc.engine.display.eclipses.load();
    }
    if (! turning && ! spinPaused)
    {
        time += dt * (screen ? 2.0 : 1.0);
        if (std::abs (velocity) > 0.0001)
        {
            turns += velocity * dt;
            velocity *= std::exp (-5.5 * dt);
        }
    }
    reveal = juce::jmin (1.0f, reveal + (float) dt / 0.24f);
    for (int i = 0; i < kNumPlanets; ++i)
    {
        auto& h = hoverLevel[(size_t) i];
        const float target = i == hoveredWorld && ! reducedMotion ? 1.0f : 0.0f;
        if (h == target) continue;
        h += (target - h) * (1.0f - std::exp (-19.0f * (float) dt));
        if (std::abs (target - h) < 0.01f) h = target;
        if ((size_t) i < thumbRects.size()) repaint (thumbRects[(size_t) i].getIntersection (stripR));
    }
    if (screen)
    {
        energy = juce::jlimit (0.0f, 1.0f, proc.engine.display.energy.load() * 3.0f);
        screen->tick (dt);
        return;
    }
    ++frame;
    const auto& d = proc.engine.display;
    energy = energy * 0.85f + 0.15f * juce::jlimit (0.0f, 1.0f, d.energy.load() * 3.0f);
    const int ecl = d.eclipses.load();
    if (ecl != lastEclipses) { lastEclipses = ecl; flash = reducedMotion ? 0.0f : 1.0f; }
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
    if (sky.contains (e.getPosition())) { beginSpin(); draggingScroll = false; return; }
    draggingScroll = (int) worldPresets.size() > visibleRows && presetListR.contains (e.getPosition())
                     && e.x >= presetListR.getRight() - 10;
    if (draggingScroll) { mouseDrag (e); return; }
    if (stripR.contains (e.getPosition()))
    {
        for (int i = 0; i < kNumPlanets; ++i)
            if (thumbRects[(size_t) i].contains (e.getPosition()))
            {
                if (onPlanetChosen) onPlanetChosen (i);
                return;
            }
    }
    for (size_t k = 0; k < presetRows.size() && k + (size_t) firstRow < worldPresets.size(); ++k)
        if (presetRows[k].contains (e.getPosition()))
        {
            if (onLoadFactoryPreset) onLoadFactoryPreset (worldPresets[(size_t) firstRow + k]);
            repaint (infoR);
            return;
        }
}

void CosmosView::mouseDrag (const juce::MouseEvent& e)
{
    if (turning) { dragSpin (e, radius * 2); repaint (sky); return; }
    if (! draggingScroll || (int) worldPresets.size() <= visibleRows) return;
    const float fraction = (float) (e.y - presetListR.getY()) / (float) presetListR.getHeight();
    firstRow = juce::jlimit (0, (int) worldPresets.size() - visibleRows,
                             juce::roundToInt (fraction * (float) worldPresets.size()) - visibleRows / 2);
    repaint (infoR);
}

void CosmosView::mouseMove (const juce::MouseEvent& e)
{
    hoveredWorld = -1;
    if (stripR.contains (e.getPosition()))
        for (size_t i = 0; i < thumbRects.size(); ++i)
            if (thumbRects[i].contains (e.getPosition())) hoveredWorld = (int) i;
    int h = -1;
    for (size_t k = 0; k < presetRows.size(); ++k)
        if (presetRows[k].contains (e.getPosition())) h = (int) k;
    setTooltip (sky.contains (e.getPosition()) ? "Drag to rotate. Double-click for full screen. Each moon is an orbit modulator." : "");
    if (sky.contains (e.getPosition())) setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else setMouseCursor (h >= 0 || stripR.contains (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (h != hoverPreset) { hoverPreset = h; repaint (infoR); }
}

void CosmosView::mouseExit (const juce::MouseEvent&)
{
    hoveredWorld = hoverPreset = -1;
    repaint (infoR);
}

void CosmosView::scrollStrip (int delta)
{
    stripOffset = juce::jlimit (0, juce::jmax (0, kNumPlanets * cell - stripR.getWidth()), stripOffset + delta);
    for (int i = 0; i < (int) thumbRects.size(); ++i)
        thumbRects[(size_t) i].setX (stripR.getX() + i * cell - stripOffset);
    scrollLeft.setEnabled (stripOffset > 0);
    scrollRight.setEnabled (stripOffset + stripR.getWidth() < kNumPlanets * cell);
    repaint (stripR);
}

void CosmosView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (stripR.contains (e.getPosition()))
        scrollStrip (-juce::roundToInt ((w.deltaY + w.deltaX) * 240.0f));
    if (presetListR.contains (e.getPosition()) && w.deltaY != 0.0f)
    {
        firstRow = juce::jlimit (0, juce::jmax (0, (int) worldPresets.size() - visibleRows), firstRow + (w.deltaY > 0 ? -1 : 1));
        repaint (infoR);
    }
}

} // namespace planets
