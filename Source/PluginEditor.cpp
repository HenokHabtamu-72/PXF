#include "PluginEditor.h"
#include "ui/Pages.h"
#include "ui/LabPage.h"
#include "ui/Cosmos.h"
#include "ui/Browser.h"
#include "ui/KnobRenderer.h"
#include "planets/PlanetRenderer.h"

namespace planets
{
namespace
{
constexpr int W = PlanetsEditor::kWidth, H = PlanetsEditor::kHeight;
constexpr int kHeaderH = 56, kMacroH = 76, kStripH = 28, kKeysH = 92;
constexpr int kContentY = kHeaderH;
constexpr int kContentH = H - kHeaderH - kMacroH - kStripH - kKeysH;
constexpr int kNumTabs = 7;
const char* const kTabNames[kNumTabs] = { "Osc", "Filter", "Mod", "Matrix", "FX", "Global", "Lab" };

// --------------------------------------------------------------------------------------------
/** A keybed: ivory and ebony keys with a visible front lip; held keys take the accent. */
class Keys : public juce::MidiKeyboardComponent
{
public:
    explicit Keys (juce::MidiKeyboardState& s) : MidiKeyboardComponent (s, horizontalKeyboard)
    {
        setScrollButtonWidth (16);
        setBlackNoteLengthProportion (0.63f);
        setOctaveForMiddleC (5);
        setKeyPressBaseOctave (5);
        setAvailableRange (12, 120);
    }

    void style (const Theme& t)
    {
        setColour (whiteNoteColourId, juce::Colour (0xff0c0c0d));
        setColour (blackNoteColourId, juce::Colour (0xff1a1a1c));
        setColour (keySeparatorLineColourId, juce::Colour (0xff0c0c0d));
        setColour (mouseOverKeyOverlayColourId, juce::Colours::black.withAlpha (0.05f));
        setColour (keyDownOverlayColourId, t.accent);
        setColour (textLabelColourId, juce::Colour (0xff8f8b84));
        setColour (shadowColourId, juce::Colours::transparentBlack);
        setColour (upDownButtonBackgroundColourId, t.frame);
        setColour (upDownButtonArrowColourId, t.dim);
        repaint();
    }

    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour, juce::Colour) override
    {
        const auto r = a.withTrimmedLeft (0.5f).withTrimmedRight (0.5f);
        auto ivory = juce::Colour (0xfff2f0ea);
        if (down) ivory = ivory.darker (0.05f).interpolatedWith (findColour (keyDownOverlayColourId), 0.30f);
        else if (over) ivory = ivory.darker (0.03f);
        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight() - 1.0f, 3.0f, 3.0f, false, false, true, true);
        juce::ColourGradient cg (ivory.darker (0.35f), 0.0f, r.getY(), ivory, 0.0f, r.getY() + juce::jmin (14.0f, r.getHeight() * 0.2f), false);
        g.setGradientFill (cg);
        g.fillPath (p);
        // the front lip of the key (shrinks when the key goes down)
        const float lip = down ? 2.0f : 6.0f;
        auto front = r.withTrimmedBottom (1.0f).removeFromBottom (lip);
        g.setColour (ivory.darker (0.14f));
        g.fillRect (front.reduced (1.0f, 0.0f).withTrimmedBottom (1.5f));
        g.setColour (ivory.darker (0.30f));
        g.fillRect (front.getX() + 1.0f, front.getY(), front.getWidth() - 2.0f, 1.0f);
        if (note % 12 == 0)
        {
            g.setColour (findColour (textLabelColourId));
            g.setFont (Fonts::ui (11.5f));
            g.drawText (getWhiteNoteText (note), r.withTrimmedBottom (lip + 2.0f).removeFromBottom (14.0f), juce::Justification::centred, false);
        }
    }

    void drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> a, bool down, bool over, juce::Colour) override
    {
        const auto r = a.reduced (1.0f, 0.0f);
        auto ebony = findColour (blackNoteColourId);
        if (down) ebony = ebony.interpolatedWith (findColour (keyDownOverlayColourId), 0.55f);
        else if (over) ebony = ebony.brighter (0.12f);
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (r.translated (1.5f, 1.0f), 2.5f);
        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 2.5f, 2.5f, false, false, true, true);
        g.setColour (ebony.darker (0.3f));
        g.fillPath (p);
        const float lip = down ? 3.0f : 7.0f;
        auto top = r.reduced (1.5f, 0.0f).withTrimmedBottom (lip + 1.0f);
        juce::ColourGradient tg (ebony.brighter (0.12f), 0.0f, top.getY(), ebony, 0.0f, top.getBottom(), false);
        g.setGradientFill (tg);
        g.fillRect (top);
        auto front = r.reduced (1.5f, 0.0f).removeFromBottom (lip + 1.0f).withTrimmedBottom (1.0f);
        juce::ColourGradient fg (ebony.brighter (0.45f), 0.0f, front.getY(), ebony.brighter (0.1f), 0.0f, front.getBottom(), false);
        g.setGradientFill (fg);
        g.fillRoundedRectangle (front, 1.5f);
    }
};

// --------------------------------------------------------------------------------------------
/** The preset read-out in the header: a display window; click to open the browser. */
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
        auto r = getLocalBounds().toFloat();
        drawWell (g, r.withTrimmedBottom (1.0f), 7.0f);
        if (isMouseOver())
        {
            g.setColour (wellText().withAlpha (0.05f));
            g.fillRoundedRectangle (r.withTrimmedBottom (1.0f).reduced (1.0f), 7.0f);
        }
        auto a = getLocalBounds().reduced (13, 6);
        auto top = a.removeFromTop (a.getHeight() / 2 + 1);
        g.setColour (wellText());
        g.setFont (Fonts::ui (18.0f, true));
        g.drawFittedText (proc.currentPresetName, top, juce::Justification::centredLeft, 1, 0.8f);

        g.setFont (Fonts::ui (13.5f));
        g.setColour (wellDim());
        const auto cat = proc.currentPresetCategory;
        const auto world = juce::String (planetInfo (proc.planetIndex.load()).name);
        g.drawText (cat, a, juce::Justification::centredLeft, false);
        const float cw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), cat);
        g.drawText (world, a.withTrimmedLeft ((int) cw + 14), juce::Justification::centredLeft, false);
        if (proc.currentFactoryIndex >= 0)
        {
            g.setFont (Fonts::mono (12.5f));
            g.drawText (juce::String (proc.currentFactoryIndex + 1) + "/" + juce::String ((int) PresetLibrary::factory().size()),
                        a, juce::Justification::centredRight, false);
        }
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
            setButtonStyle (*b, ButtonStyle::segment);
            b->setConnectedEdges (b == &synthBtn ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
        }
        synthBtn.setTooltip ("Sound design");
        cosmosBtn.setTooltip ("The worlds, their moons and their sounds");
        synthBtn.onClick = [this] { setCosmos (false); };
        cosmosBtn.onClick = [this] { setCosmos (true); };
        for (int i = 0; i < kNumTabs; ++i)
        {
            auto* b = tabs.add (new juce::TextButton (kTabNames[i]));
            setButtonStyle (*b, ButtonStyle::tab);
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
        setButtonStyle (menuBtn, ButtonStyle::icon);
        menuBtn.setTooltip ("Menu: themes, window size, init");
        menuBtn.onClick = [this] { showMenu(); };

        // pages
        pages[0] = std::make_unique<OscPage> (proc);
        pages[1] = std::make_unique<FilterPage> (proc);
        pages[2] = std::make_unique<ModPage> (proc);
        pages[3] = std::make_unique<MatrixPage> (proc);
        pages[4] = std::make_unique<FxPage> (proc);
        pages[5] = std::make_unique<GlobalPage> (proc);
        pages[6] = std::make_unique<LabPage> (proc);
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
            macroKnobs[(size_t) i]->captionHeight = 0.0f;
            macroKnobs[(size_t) i]->numerals = true;
            addAndMakeVisible (*macroKnobs[(size_t) i]);
            macroChips[(size_t) i] = std::make_unique<ModChip> (proc, msMacro1 + i);
            addAndMakeVisible (*macroChips[(size_t) i]);
            auto& lb = macroLabels[(size_t) i];
            lb.setEditable (false, true, false);
            lb.setFont (Fonts::ui (16.0f));
            lb.setBorderSize ({ 1, 2, 1, 2 });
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
        const float w = (float) W;

        // the panel, lit from above
        fillPanel (g, { 0.0f, 0.0f, w, (float) H });
        juce::ColourGradient light (juce::Colours::white.withAlpha (t.light ? 0.10f : 0.025f), 0.0f, (float) kHeaderH,
                                    juce::Colours::black.withAlpha (t.light ? 0.05f : 0.10f), 0.0f, (float) H, false);
        g.setGradientFill (light);
        g.fillRect (0.0f, 0.0f, w, (float) H);

        // header and keybed in the frame material
        fillPanel (g, { 0.0f, 0.0f, w, (float) kHeaderH }, 0.0f, t.frame);
        const int keyY = H - kKeysH;
        fillPanel (g, { 0.0f, (float) keyY, w, (float) kKeysH }, 0.0f, t.frame);
        drawGroove (g, 0.0f, w, (float) kHeaderH - 1.0f);
        drawGroove (g, 0.0f, w, (float) (kContentY + kContentH));
        drawGroove (g, 0.0f, w, (float) keyY - 1.0f);

        mini.draw (g, miniR.getCentre().toFloat(), miniTime, 0.3f);
        g.setColour (t.text);
        g.setFont (Fonts::title (20.0f));
        g.drawText ("Planets", 62, 14, 120, 28, juce::Justification::centredLeft, false);

        // macro row: hairlines between the eight macros
        const int by = kContentY + kContentH;
        for (int i = 1; i < kNumMacros; ++i)
        {
            const float x = (float) macroCells[(size_t) i].getX() - 3.0f;
            g.setColour (t.outline);
            g.fillRect (x, (float) by + 14.0f, 1.0f, (float) kMacroH - 22.0f);
        }
        g.setColour (t.dim);
        g.setFont (Fonts::ui (13.0f));
        g.drawFittedText ("Drag a source\nonto a knob", juce::Rectangle<int> (14, by + kMacroH - 2, 96, kStripH + 2),
                          juce::Justification::centredLeft, 2, 0.85f);
    }

    void resized() override
    {
        miniR = { 14, 9, 38, 38 };
        synthBtn.setBounds (176, 12, 80, 32);
        cosmosBtn.setBounds (256, 12, 80, 32);
        const int tabX0 = 356, tabX1 = 836;
        const int tabW = juce::jmin (76, (tabX1 - tabX0) / juce::jmax (1, tabs.size()));
        for (int i = 0; i < tabs.size(); ++i) tabs[i]->setBounds (tabX0 + i * tabW, 10, tabW, 36);
        prevBtn.setBounds (852, 12, 30, 32);
        presetBtn.setBounds (886, 6, 300, 44);
        nextBtn.setBounds (1190, 12, 30, 32);
        menuBtn.setBounds (1230, 12, 38, 32);

        const juce::Rectangle<int> content (0, kContentY, W, kContentH);
        for (auto& pg : pages) pg->setBounds (content);
        cosmos->setBounds (content);
        browser->setBounds (0, kContentY, W, kContentH + kMacroH + kStripH);

        int y = kContentY + kContentH;
        const int cellW = (W - 16) / kNumMacros;
        for (int i = 0; i < kNumMacros; ++i)
        {
            juce::Rectangle<int> cell (8 + i * cellW + 3, y + 2, cellW - 6, kMacroH - 2);
            macroCells[(size_t) i] = cell;
            auto c = cell;
            macroKnobs[(size_t) i]->setBounds (c.removeFromLeft (72).withSizeKeepingCentre (72, 72));
            c.removeFromLeft (4);
            auto text = c.withSizeKeepingCentre (c.getWidth(), 50);
            macroLabels[(size_t) i].setBounds (text.removeFromTop (24));
            macroChips[(size_t) i]->setBounds (text.removeFromTop (26).withWidth (58));
        }
        y += kMacroH;
        modStrip.setBounds (112, y, W - 120, kStripH);
        y += kStripH;
        auto kr = juce::Rectangle<int> (0, y, W, kKeysH).reduced (10, 7);
        pitchWheel.setBounds (kr.removeFromLeft (30));
        kr.removeFromLeft (6);
        modWheel.setBounds (kr.removeFromLeft (30));
        kr.removeFromLeft (12);
        meter.setBounds (kr.removeFromRight (16).withTrimmedBottom (14));
        kr.removeFromRight (10);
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

    /** 0..6 synth tabs, 7 cosmos, 8 preset browser. */
    void showView (int v)
    {
        openBrowser (false);
        if (v < kNumTabs) { setCosmos (false); setTab (v); }
       #if defined (PLANETS_OFFLINE_TOOL)
        if (v == 6)
        {
            auto& labPage = static_cast<LabPage&> (*pages[6]);
            labPage.start();
            while (labPage.busy()) { juce::Thread::sleep (5); labPage.refresh(); }
        }
       #endif
        if (v == kNumTabs) setCosmos (true);
        else if (v > kNumTabs) { setCosmos (true); openBrowser (true); }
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
        for (auto* b : { &synthBtn, &cosmosBtn }) b->repaint();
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
        m.addSectionHeader ("Planets 1.0");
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
    juce::TextButton synthBtn { "Synth" }, cosmosBtn { "Cosmos" };
    juce::OwnedArray<juce::TextButton> tabs;
    std::array<std::unique_ptr<Page>, kNumTabs> pages;
    std::unique_ptr<CosmosView> cosmos;
    std::unique_ptr<PresetBrowser> browser;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };
    juce::TextButton menuBtn { "menu" };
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
namespace
{
    // editors open across every instance in this process; the shared UI caches live while it is non-zero
    int liveEditors = 0;
}

PlanetsEditor::PlanetsEditor (PlanetsProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    ++liveEditors;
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
            const auto area = d->userBounds;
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
    // free fonts and cached images while the graphics back end is certainly alive, never at unload
    if (--liveEditors == 0)
    {
        planets::releaseBrowserCaches();
        planets::releaseCosmosCaches();
        planets::KnobRenderer::releaseCache();
        planets::releaseGrain();
        planets::Fonts::releaseFaces();
    }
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

int PlanetsEditor::getNumScreenshotViews() const { return planets::kNumTabs + 2; }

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
