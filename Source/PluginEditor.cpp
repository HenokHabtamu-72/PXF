#include "PluginEditor.h"
#include "ui/Pages.h"
#include "ui/Cosmos.h"
#include "ui/Browser.h"
#include "planets/PlanetRenderer.h"

namespace planets
{
namespace
{
constexpr int W = PlanetsEditor::kWidth, H = PlanetsEditor::kHeight;
constexpr int kHeaderH = 56, kMacroH = 70, kStripH = 30, kKeysH = 96;
constexpr int kContentY = kHeaderH;
constexpr int kContentH = H - kHeaderH - kMacroH - kStripH - kKeysH;
constexpr int kNumTabs = 6;
const char* const kTabNames[kNumTabs] = { "OSC", "FILTER", "MOD", "MATRIX", "FX", "GLOBAL" };

// --------------------------------------------------------------------------------------------
/** Keyboard drawn in the instance's palette (kept in its own colour ids, so other instances don't leak in). */
class Keys : public juce::MidiKeyboardComponent
{
public:
    explicit Keys (juce::MidiKeyboardState& s) : MidiKeyboardComponent (s, horizontalKeyboard)
    {
        setScrollButtonWidth (16);
        setBlackNoteLengthProportion (0.62f);
        setOctaveForMiddleC (5);
        setKeyPressBaseOctave (5);
        setAvailableRange (12, 120);
    }

    void style (const Theme& t)
    {
        setColour (whiteNoteColourId, juce::Colour (0xffe8eaf0).interpolatedWith (t.text, 0.35f));
        setColour (blackNoteColourId, t.bg.brighter (0.06f));
        setColour (keySeparatorLineColourId, t.outline);
        setColour (mouseOverKeyOverlayColourId, t.accent.withAlpha (0.25f));
        setColour (keyDownOverlayColourId, t.accent);
        setColour (textLabelColourId, t.dim);
        setColour (shadowColourId, juce::Colours::black.withAlpha (0.3f));
        setColour (upDownButtonBackgroundColourId, t.panel);
        setColour (upDownButtonArrowColourId, t.accent);
        repaint();
    }

    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour, juce::Colour) override
    {
        auto r = a.reduced (0.6f, 0.0f);
        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 3.0f, 3.0f, false, false, true, true);
        auto base = findColour (whiteNoteColourId);
        if (down) base = findColour (keyDownOverlayColourId).interpolatedWith (base, 0.25f);
        juce::ColourGradient cg (base.darker (0.12f), r.getX(), r.getY(), base, r.getX(), r.getY() + r.getHeight() * 0.25f, false);
        g.setGradientFill (cg);
        g.fillPath (p);
        if (over && ! down)
        {
            g.setColour (findColour (mouseOverKeyOverlayColourId));
            g.fillPath (p);
        }
        if (note % 12 == 0)
        {
            g.setColour (down ? base.contrasting (0.6f) : findColour (textLabelColourId));
            g.setFont (Fonts::ui (11.0f, true));
            g.drawText (getWhiteNoteText (note), r.removeFromBottom (14.0f), juce::Justification::centred, false);
        }
    }

    void drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour) override
    {
        auto r = a.reduced (1.0f, 0.0f);
        auto base = findColour (blackNoteColourId);
        if (down) base = findColour (keyDownOverlayColourId);
        else if (over) base = base.brighter (0.25f);
        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 2.5f, 2.5f, false, false, true, true);
        juce::ColourGradient cg (base.brighter (0.25f), r.getX(), r.getY(), base.darker (0.3f), r.getX(), r.getBottom(), false);
        g.setGradientFill (cg);
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (down ? 0.25f : 0.08f));
        g.fillRect (r.reduced (r.getWidth() * 0.22f, 0.0f).removeFromBottom (r.getHeight() * 0.12f).translated (0.0f, -2.0f));
    }
};

// --------------------------------------------------------------------------------------------
/** The preset name in the header: click to open the browser. */
class PresetButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PresetButton (PlanetsProcessor& p) : proc (p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Browse presets");
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (t.bg.brighter (isMouseOver() ? 0.09f : 0.04f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (isMouseOver() ? t.accent : t.outline);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        auto a = getLocalBounds().reduced (12, 5);
        auto arrow = a.removeFromRight (14).toFloat();
        juce::Path tri;
        tri.addTriangle (arrow.getCentreX() - 4.0f, arrow.getCentreY() - 2.0f, arrow.getCentreX() + 4.0f, arrow.getCentreY() - 2.0f,
                         arrow.getCentreX(), arrow.getCentreY() + 3.0f);
        g.setColour (t.accent);
        g.fillPath (tri);
        g.setColour (t.text);
        g.setFont (Fonts::ui (19.0f, true));
        g.drawFittedText (proc.currentPresetName, a.removeFromTop (20), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (t.dim);
        g.setFont (Fonts::ui (12.5f, true));
        juce::String sub = proc.currentPresetCategory.toUpperCase() + "   /   "
                         + juce::String (planetInfo (proc.planetIndex.load()).name).toUpperCase();
        if (proc.currentFactoryIndex >= 0)
            sub += "   /   " + juce::String (proc.currentFactoryIndex + 1) + " OF " + juce::String ((int) PresetLibrary::factory().size());
        g.drawText (sub, a, juce::Justification::centredLeft, false);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }

    std::function<void()> onClick;

private:
    PlanetsProcessor& proc;
};

/** Three-line menu icon. */
class MenuButton : public juce::Button
{
public:
    MenuButton() : juce::Button ("menu") { setTooltip ("Menu: themes, window size, init"); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto& t = theme();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (t.panel.brighter (over ? 0.15f : 0.07f).darker (down ? 0.1f : 0.0f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (t.outline);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (over ? t.accent : t.text);
        const float cx = r.getCentreX(), cy = r.getCentreY();
        for (int i = -1; i <= 1; ++i)
            g.fillRoundedRectangle (cx - 8.0f, cy + (float) i * 5.0f - 1.0f, 16.0f, 2.0f, 1.0f);
    }
};
} // namespace

// ============================================================================================
class MainView : public juce::Component, public juce::DragAndDropContainer
{
public:
    MainView (PlanetsProcessor& p, PlanetsLookAndFeel& l)
        : proc (p), lnf (l), presetBtn (p), modStrip (p), pitchWheel (p, true), modWheel (p, false),
          keys (p.keyboardState), meter (p)
    {
        // header
        for (auto* b : { &synthBtn, &cosmosBtn })
        {
            addAndMakeVisible (b);
            b->setConnectedEdges (b == &synthBtn ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
        }
        synthBtn.setTooltip ("Sound design");
        cosmosBtn.setTooltip ("The worlds, their moons and their sounds");
        synthBtn.onClick = [this] { setCosmos (false); };
        cosmosBtn.onClick = [this] { setCosmos (true); };
        for (int i = 0; i < kNumTabs; ++i)
        {
            auto* b = tabs.add (new juce::TextButton (kTabNames[i]));
            b->onClick = [this, i] { setCosmos (false); setTab (i); };
            addAndMakeVisible (b);
        }
        addAndMakeVisible (prevBtn);
        addAndMakeVisible (nextBtn);
        prevBtn.setTooltip ("Previous preset");
        nextBtn.setTooltip ("Next preset");
        prevBtn.onClick = [this] { step (-1); };
        nextBtn.onClick = [this] { step (1); };
        addAndMakeVisible (presetBtn);
        presetBtn.onClick = [this] { openBrowser (! browser->isVisible()); };
        addAndMakeVisible (menuBtn);
        menuBtn.onClick = [this] { showMenu(); };

        // pages
        pages[0] = std::make_unique<OscPage> (proc);
        pages[1] = std::make_unique<FilterPage> (proc);
        pages[2] = std::make_unique<ModPage> (proc);
        pages[3] = std::make_unique<MatrixPage> (proc);
        pages[4] = std::make_unique<FxPage> (proc);
        pages[5] = std::make_unique<GlobalPage> (proc);
        for (auto& pg : pages) addChildComponent (*pg);

        cosmos = std::make_unique<CosmosView> (proc);
        cosmos->onPlanetChosen = [this] (int i) { proc.planetIndex.store (juce::jlimit (0, kNumPlanets - 1, i)); };
        cosmos->onLoadFactoryPreset = [this] (int i) { loadFactory (i); };
        cosmos->onThemeChosen = [this] (int i) { proc.themeIndex.store (juce::jlimit (0, numThemes() - 1, i)); };
        addChildComponent (*cosmos);

        // macros
        for (int i = 0; i < kNumMacros; ++i)
        {
            macroKnobs[(size_t) i] = std::make_unique<Knob> (proc, "macro" + juce::String (i + 1));
            macroKnobs[(size_t) i]->label = {};
            addAndMakeVisible (*macroKnobs[(size_t) i]);
            macroChips[(size_t) i] = std::make_unique<ModChip> (proc, msMacro1 + i);
            addAndMakeVisible (*macroChips[(size_t) i]);
            auto& lb = macroLabels[(size_t) i];
            lb.setEditable (false, true, false);
            lb.setFont (Fonts::ui (15.0f, true));
            lb.setJustificationType (juce::Justification::centredLeft);
            lb.setTooltip ("Double-click to rename");
            lb.onTextChange = [this, i] { proc.setMacroName (i, macroLabels[(size_t) i].getText()); };
            addAndMakeVisible (lb);
        }
        addAndMakeVisible (modStrip);
        addAndMakeVisible (pitchWheel);
        addAndMakeVisible (modWheel);
        addAndMakeVisible (keys);
        addAndMakeVisible (meter);
        keys.setWantsKeyboardFocus (true);

        browser = std::make_unique<PresetBrowser> (proc);
        browser->onLoad = [this] (const Preset& pr, int idx)
        {
            if (idx >= 0) loadFactory (idx);
            else { proc.applyPreset (pr); proc.currentFactoryIndex = -1; }
        };
        browser->onClose = [this] { openBrowser (false); };
        addChildComponent (*browser);

        refreshMacroNames();
        setTab (juce::jlimit (0, kNumTabs - 1, proc.lastTab));
        setCosmos (proc.cosmosView);
        t0 = juce::Time::getMillisecondCounterHiRes() * 0.001;
        setSize (W, H);
        tick();
    }

    ~MainView() override = default;

    int themeId() const noexcept { return shownTheme; }

    void paint (juce::Graphics& g) override
    {
        if (shownTheme >= 0) setCurrentTheme (shownTheme);
        const auto& t = theme();
        g.fillAll (t.bg);

        // header
        juce::ColourGradient hg (t.panel.brighter (0.05f), 0.0f, 0.0f, t.panel.darker (0.2f), 0.0f, (float) kHeaderH, false);
        g.setGradientFill (hg);
        g.fillRect (0, 0, W, kHeaderH);
        juce::ColourGradient line (t.accent.withAlpha (0.0f), 0.0f, 0.0f, t.accent.withAlpha (0.0f), (float) W, 0.0f, false);
        line.addColour (0.25, t.accent.withAlpha (0.8f));
        line.addColour (0.6, t.accent2.withAlpha (0.5f));
        g.setGradientFill (line);
        g.fillRect (0, kHeaderH - 1, W, 1);

        mini.draw (g, miniR.getCentre().toFloat(), miniTime, 0.3f);
        g.setColour (t.text);
        g.setFont (Fonts::title (19.0f));
        g.drawText ("PLANETS", 62, 9, 150, 24, juce::Justification::centredLeft, false);
        g.setColour (t.accent);
        g.setFont (Fonts::ui (11.5f, true));
        g.drawText ("ORBITAL SYNTHESIZER", 63, 32, 150, 14, juce::Justification::centredLeft, false);

        // performance area
        const int by = kContentY + kContentH;
        juce::ColourGradient bg (t.panel.darker (0.05f), 0.0f, (float) by, t.bg, 0.0f, (float) H, false);
        g.setGradientFill (bg);
        g.fillRect (0, by, W, H - by);
        g.setColour (t.outline);
        g.fillRect (0, by, W, 1);
        for (int i = 0; i < kNumMacros; ++i)
        {
            auto c = macroCells[(size_t) i].toFloat();
            g.setColour (t.bg.withAlpha (0.55f));
            g.fillRoundedRectangle (c, 7.0f);
            g.setColour (t.outline.withAlpha (0.7f));
            g.drawRoundedRectangle (c.reduced (0.5f), 7.0f, 1.0f);
        }
        g.setColour (t.dim);
        g.setFont (Fonts::ui (12.0f, true));
        g.drawFittedText ("DRAG ONTO\nANY KNOB", juce::Rectangle<int> (12, by + kMacroH, 100, kStripH), juce::Justification::centredLeft, 2, 0.8f);
    }

    void resized() override
    {
        miniR = { 12, 9, 38, 38 };
        synthBtn.setBounds (214, 13, 82, 30);
        cosmosBtn.setBounds (296, 13, 82, 30);
        for (int i = 0; i < kNumTabs; ++i) tabs[i]->setBounds (398 + i * 74, 13, 70, 30);
        prevBtn.setBounds (864, 13, 30, 30);
        presetBtn.setBounds (898, 6, 282, 44);
        nextBtn.setBounds (1184, 13, 30, 30);
        menuBtn.setBounds (1224, 13, 44, 30);

        const juce::Rectangle<int> content (0, kContentY, W, kContentH);
        for (auto& pg : pages) pg->setBounds (content);
        cosmos->setBounds (content);
        browser->setBounds (0, kContentY, W, kContentH + kMacroH + kStripH);

        int y = kContentY + kContentH;
        const int cellW = (W - 16) / kNumMacros;
        for (int i = 0; i < kNumMacros; ++i)
        {
            juce::Rectangle<int> cell (8 + i * cellW + 2, y + 6, cellW - 4, kMacroH - 10);
            macroCells[(size_t) i] = cell;
            auto c = cell.reduced (4, 1);
            macroKnobs[(size_t) i]->setBounds (c.removeFromLeft (56).withTrimmedBottom (-2));
            c.removeFromLeft (4);
            macroLabels[(size_t) i].setBounds (c.removeFromTop (c.getHeight() / 2 + 2).withTrimmedTop (4));
            macroChips[(size_t) i]->setBounds (c.removeFromLeft (46).reduced (0, 4).translated (2, -2));
        }
        y += kMacroH;
        modStrip.setBounds (100, y + 2, W - 108, kStripH - 4);
        y += kStripH;
        auto kr = juce::Rectangle<int> (0, y, W, kKeysH).reduced (8, 6);
        pitchWheel.setBounds (kr.removeFromLeft (30));
        kr.removeFromLeft (6);
        modWheel.setBounds (kr.removeFromLeft (30));
        kr.removeFromLeft (10);
        meter.setBounds (kr.removeFromRight (14));
        kr.removeFromRight (8);
        keys.setBounds (kr);
        keys.setKeyWidth ((float) (kr.getWidth() - 32) / 36.0f);
        keys.setLowestVisibleKey (36);
    }

    void tick()
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const int planet = proc.planetIndex.load();
        const int themeIdx = proc.themeIndex.load();
        const int resolved = resolveTheme (themeIdx, planet);
        if (resolved != shownTheme) applyTheme (resolved);
        setCurrentTheme (shownTheme);
        if (themeIdx != seenThemeIndex) { seenThemeIndex = themeIdx; cosmos->themeChanged(); }
        if (planet != seenPlanet)
        {
            seenPlanet = planet;
            mini.setup (planet, 30);
            cosmos->planetChanged();
            presetBtn.repaint();
        }
        const int pv = proc.presetVersion.load();
        if (pv != seenPresetVersion)
        {
            seenPresetVersion = pv;
            for (auto& pg : pages) pg->stateChanged();
            refreshMacroNames();
            presetBtn.repaint();
            cosmos->planetChanged();
            if (browser->isVisible()) browser->repaint();
        }

        if (! browser->isVisible())
        {
            if (cosmosMode) cosmos->refresh (now);
            else pages[(size_t) tab]->refresh();
        }
        else
            browser->refresh();
        modStrip.refresh();
        for (int i = 0; i < kNumMacros; ++i)
        {
            macroKnobs[(size_t) i]->refreshMod();
            macroChips[(size_t) i]->refresh();
        }
        pitchWheel.refresh();
        modWheel.refresh();
        meter.refresh();
        miniTime = (now - t0) * 2.5;
        repaint (miniR.expanded (12));
    }

    /** 0..5 synth tabs, 6 cosmos, 7 preset browser. */
    void showView (int v)
    {
        openBrowser (false);
        if (v < kNumTabs) { setCosmos (false); setTab (v); }
        else if (v == kNumTabs) setCosmos (true);
        else { setCosmos (true); openBrowser (true); }
    }

    std::function<void (float)> onScale;

private:
    void setTab (int i)
    {
        tab = i;
        proc.lastTab = i;
        for (int k = 0; k < kNumTabs; ++k)
        {
            tabs[k]->setToggleState (! cosmosMode && k == i, juce::dontSendNotification);
            pages[(size_t) k]->setVisible (! cosmosMode && k == i);
        }
    }

    void setCosmos (bool c)
    {
        cosmosMode = c;
        proc.cosmosView = c;
        synthBtn.setToggleState (! c, juce::dontSendNotification);
        cosmosBtn.setToggleState (c, juce::dontSendNotification);
        cosmos->setVisible (c);
        setTab (tab);
    }

    void openBrowser (bool open)
    {
        if (open)
        {
            browser->reload();
            browser->setVisible (true);
            browser->toFront (false);
        }
        else
            browser->setVisible (false);
    }

    void applyTheme (int resolved)
    {
        shownTheme = resolved;
        setCurrentTheme (resolved);
        lnf.applyTheme();
        keys.style (theme());
        for (auto& lb : macroLabels) lb.setColour (juce::Label::textColourId, theme().text);
        sendLookAndFeelChange();
        repaint();
    }

    void loadFactory (int i)
    {
        const auto& f = PresetLibrary::factory();
        if (f.empty()) return;
        const int n = (int) f.size();
        i = ((i % n) + n) % n;
        proc.applyPreset (f[(size_t) i]);
        proc.currentFactoryIndex = i;
        presetBtn.repaint();
    }

    void step (int d)
    {
        if (proc.currentFactoryIndex < 0) loadFactory (d > 0 ? 0 : -1);
        else loadFactory (proc.currentFactoryIndex + d);
    }

    void refreshMacroNames()
    {
        for (int i = 0; i < kNumMacros; ++i)
            macroLabels[(size_t) i].setText (proc.getMacroName (i), juce::dontSendNotification);
    }

    void showMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader ("PLANETS 1.0.0");
        m.addItem (1, "Init sound");
        m.addItem (2, "Browse presets");
        m.addItem (3, "Open user preset folder");
        m.addSeparator();
        juce::PopupMenu th;
        for (int i = 0; i < numThemes(); ++i)
            th.addItem (100 + i, themeAt (i).name, true, proc.themeIndex.load() == i);
        m.addSubMenu ("Theme", th);
        juce::PopupMenu sz;
        static const float scales[] = { 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.15f, 1.3f, 1.5f, 1.75f, 2.0f };
        for (int i = 0; i < (int) std::size (scales); ++i)
            sz.addItem (200 + i, juce::String (juce::roundToInt (scales[i] * 100.0f)) + "%", true,
                        std::abs (proc.uiScale - scales[i]) < 0.02f);
        m.addSubMenu ("Window size", sz);
        juce::Component::SafePointer<MainView> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuBtn), [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& v = *safe;
            if (r == 1) { v.proc.initSound(); v.presetBtn.repaint(); }
            else if (r == 2) v.openBrowser (true);
            else if (r == 3) { PresetLibrary::userFolder().createDirectory(); PresetLibrary::userFolder().startAsProcess(); }
            else if (r >= 100 && r < 200) v.proc.themeIndex.store (r - 100);
            else if (r >= 200 && r < 200 + (int) std::size (scales)) { if (v.onScale) v.onScale (scales[r - 200]); }
        });
    }

    PlanetsProcessor& proc;
    PlanetsLookAndFeel& lnf;
    juce::TooltipWindow tooltips { this, 700 };
    juce::TextButton synthBtn { "SYNTH" }, cosmosBtn { "COSMOS" };
    juce::OwnedArray<juce::TextButton> tabs;
    std::array<std::unique_ptr<Page>, kNumTabs> pages;
    std::unique_ptr<CosmosView> cosmos;
    std::unique_ptr<PresetBrowser> browser;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };
    MenuButton menuBtn;
    PresetButton presetBtn;
    std::array<std::unique_ptr<Knob>, kNumMacros> macroKnobs;
    std::array<std::unique_ptr<ModChip>, kNumMacros> macroChips;
    std::array<juce::Label, kNumMacros> macroLabels;
    std::array<juce::Rectangle<int>, kNumMacros> macroCells;
    ModStrip modStrip;
    Wheel pitchWheel, modWheel;
    Keys keys;
    OutMeter meter;
    PlanetRenderer mini;
    juce::Rectangle<int> miniR;
    int tab = 0, shownTheme = -1, seenPresetVersion = -1, seenPlanet = -1, seenThemeIndex = -1;
    bool cosmosMode = false;
    double t0 = 0.0, miniTime = 0.0;
};
} // namespace planets

// ============================================================================================
PlanetsEditor::PlanetsEditor (PlanetsProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    view = std::make_unique<planets::MainView> (p, lnf);
    view->onScale = [this] (float s) { setScale (s); };
    addAndMakeVisible (*view);

    float s = proc.uiScale;
    if (s <= 0.0f)
    {
        s = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto area = d->userArea;
            s = juce::jmin (1.0f, (float) (area.getHeight() - 140) / (float) kHeight, (float) (area.getWidth() - 60) / (float) kWidth);
            s = juce::jmax (0.6f, s);
        }
    }
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (kWidth * 0.5f), juce::roundToInt (kHeight * 0.5f), kWidth * 2, kHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kWidth / (double) kHeight);
    setScale (s);
    startTimerHz (30);
}

PlanetsEditor::~PlanetsEditor()
{
    stopTimer();
    view.reset();
    setLookAndFeel (nullptr);
}

void PlanetsEditor::setScale (float s)
{
    s = juce::jlimit (0.5f, 2.0f, s);
    setSize (juce::roundToInt ((float) kWidth * s), juce::roundToInt ((float) kHeight * s));
}

void PlanetsEditor::paint (juce::Graphics& g)
{
    if (view != nullptr && view->themeId() >= 0) planets::setCurrentTheme (view->themeId());
    g.fillAll (planets::theme().bg);
}

void PlanetsEditor::resized()
{
    if (view == nullptr) return;
    const float s = (float) getWidth() / (float) kWidth;
    view->setTransform (juce::AffineTransform::scale (s));
    view->setBounds (0, 0, kWidth, kHeight);
    proc.uiScale = s;
}

void PlanetsEditor::timerCallback()
{
    if (view != nullptr) view->tick();
}

int PlanetsEditor::getNumScreenshotViews() const { return 8; }

void PlanetsEditor::showScreenshotView (int v)
{
    if (view != nullptr) view->showView (v);
}

void PlanetsEditor::advanceForScreenshot()
{
    if (view == nullptr) return;
    for (int i = 0; i < 45; ++i)
    {
        view->tick();
        juce::Thread::sleep (2);
    }
}
