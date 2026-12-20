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

// Two continuous tracks form the stem and counter of the Planets monogram.
void drawMonogram (juce::Graphics& g, float progress)
{
    const auto& t = theme();
    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform (1.0f, -0.19f, 24.0f, 0.0f, 1.0f, 13.0f));
    juce::Path track;
    track.startNewSubPath (1, 31);
    track.lineTo (1, 12);
    track.cubicTo (1, -3, 26, -3, 26, 12);
    track.cubicTo (26, 19, 21, 23, 14, 23);
    track.lineTo (11, 23);
    track.startNewSubPath (7, 31);
    track.lineTo (7, 12);
    track.cubicTo (7, 4.3f, 20, 4.3f, 20, 12);
    track.cubicTo (20, 15.5f, 17.5f, 17, 14, 17);
    track.lineTo (11, 17);
    g.setColour (t.text);
    g.strokePath (track, juce::PathStrokeType (3.35f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    const float phase = juce::MathConstants<float>::twoPi * progress;
    const float radius = 11.0f * (1.0f - progress);
    g.setColour (t.accent);
    g.fillEllipse (11.1f + radius * std::cos (phase), 9.5f + radius * std::sin (phase), 4.8f, 4.8f);
}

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
        auto a = getLocalBounds().reduced (17, 0);
        g.setColour (wellDim());
        g.setFont (Fonts::ui (15));
        g.drawText ("Browse", a.removeFromRight (56), juce::Justification::centredRight);
        g.setColour (wellText());
        g.setFont (Fonts::ui (18, true));
        g.drawFittedText (proc.currentPresetName, a, juce::Justification::centredLeft, 1, 0.8f);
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
            setButtonStyle (*b, ButtonStyle::tab);
        }
        synthBtn.setTooltip ("Sound design");
        cosmosBtn.setTooltip ("The worlds, their moons and their sounds");
        synthBtn.onClick = [this] { if (! cosmosMode) setTab (0); setCosmos (false); };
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
        prevBtn.setTitle ("Previous preset");
        nextBtn.setTitle ("Next preset");
        prevBtn.setTooltip ("Previous preset");
        nextBtn.setTooltip ("Next preset");
        prevBtn.onClick = [this] { step (-1); };
        nextBtn.onClick = [this] { step (1); };
        addAndMakeVisible (presetBtn);
        presetBtn.onClick = [this] { openBrowser (! browser->isVisible()); };
        addAndMakeVisible (menuBtn);
        setButtonStyle (menuBtn, ButtonStyle::tab);
        for (auto* b : { &bankOne, &bankTwo, &sources, &labShortcut })
            setButtonStyle (*b, ButtonStyle::tab);
        bankOne.onClick = [this] { secondBank = false; layoutMacros(); };
        bankTwo.onClick = [this] { secondBank = true; layoutMacros(); };
        sources.onClick = [this] { patching = ! patching; layoutMacros(); };
        sources.setTooltip ("Show modulation sources to drag onto knobs");
        labShortcut.onClick = [this] { setCosmos (false); setTab (6); };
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
            macroKnobs[(size_t) i]->numerals = false;
            addAndMakeVisible (*macroKnobs[(size_t) i]);
            macroChips[(size_t) i] = std::make_unique<ModChip> (proc, msMacro1 + i);
            addAndMakeVisible (*macroChips[(size_t) i]);
            auto& lb = macroLabels[(size_t) i];
            lb.setEditable (false, true, false);
            lb.setFont (Fonts::ui (15.5f, true));
            lb.setBorderSize ({ 1, 2, 1, 2 });
            lb.setJustificationType (juce::Justification::centredLeft);
            lb.setTooltip ("Double-click to rename");
            lb.onTextChange = [this, i] { proc.setMacroName (i, macroLabels[(size_t) i].getText()); };
            addAndMakeVisible (lb);
        }
        for (auto* b : { &bankOne, &bankTwo, &sources, &labShortcut }) addChildComponent (b);
        addChildComponent (modStrip);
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
        if (! cosmosMode) drawGroove (g, 0.0f, w, (float) (kContentY + kContentH));
        drawGroove (g, 0.0f, w, (float) keyY - 1.0f);

        drawMonogram (g, 1.0f - (1.0f - arrival) * (1.0f - arrival));
        g.setColour (t.text);
        g.setFont (Fonts::title (28.0f).withExtraKerningFactor (-0.03f));
        g.drawText ("Planets", 57, 5, 95, 46, juce::Justification::centredLeft);
        if (cosmosMode) return;
        g.setColour (t.outline);
        g.fillRect (306, 16, 1, 24);
        const int by = kContentY + kContentH;
        if (patching)
        {
            fillPanel (g, { 0.0f, (float) (by + kMacroH), w, (float) kStripH }, 0.0f, t.frame);
            g.setColour (t.dim);
            g.setFont (Fonts::ui (13.0f));
            g.drawText ("Drag onto a knob", 17, by + kMacroH, 104, kStripH, juce::Justification::centredLeft);
        }
    }

    void layoutMacros()
    {
        const int by = kContentY + kContentH;
        bankOne.setVisible (cosmosMode);
        bankTwo.setVisible (cosmosMode);
        bankOne.setToggleState (! secondBank, juce::dontSendNotification);
        bankTwo.setToggleState (secondBank, juce::dontSendNotification);
        bankOne.setBounds (1134, 517, 56, 36);
        bankTwo.setBounds (1190, 517, 56, 36);
        sources.setVisible (! cosmosMode);
        sources.setBounds (10, by + (patching ? 18 : 32), 117, 40);
        sources.setToggleState (patching, juce::dontSendNotification);
        modStrip.setVisible (! cosmosMode && patching);
        modStrip.setBounds (121, by + kMacroH, W - 132, kStripH);
        for (int i = 0; i < kNumMacros; ++i)
        {
            const auto n = (size_t) i;
            const bool show = ! cosmosMode || (i >= 4) == secondBank;
            macroKnobs[n]->setVisible (show);
            macroLabels[n].setVisible (show);
            macroChips[n]->setVisible (! cosmosMode && patching);
            if (cosmosMode)
            {
                const int x = 888 + (i % 4) * 92;
                macroKnobs[n]->setBounds (x + 8, 558, 74, 74);
                macroLabels[n].setJustificationType (juce::Justification::centred);
                macroLabels[n].setBounds (x, 633, 90, 22);
            }
            else
            {
                const int x = 132 + i * 143, y = by + (patching ? 2 : 16);
                macroKnobs[n]->setBounds (x, y, 68, 68);
                macroLabels[n].setJustificationType (juce::Justification::centredLeft);
                macroLabels[n].setBounds (x + 69, y + (patching ? 11 : 21), 75, 27);
                macroChips[n]->setBounds (x + 67, y + 35, 58, 26);
            }
        }
        repaint();
    }

    void layoutHeader()
    {
        cosmosBtn.setBounds (149, 4, 87, 48);
        synthBtn.setBounds (236, 4, 65, 48);
        labShortcut.setVisible (cosmosMode);
        labShortcut.setBounds (304, 4, 60, 48);
        for (int i = 0; i < tabs.size(); ++i)
        {
            tabs[i]->setVisible (! cosmosMode);
            tabs[i]->setBounds (317 + i * 70, 4, 70, 48);
        }
        const int centreX = cosmosMode ? W / 2 : 1007;
        const int width = cosmosMode ? 342 : 282;
        prevBtn.setBounds (centreX - width / 2 - 39, 11, 33, 34);
        presetBtn.setBounds (centreX - width / 2, 9, width, 38);
        nextBtn.setBounds (centreX + width / 2 + 6, 11, 33, 34);
        menuBtn.setBounds (1200, 4, 70, 48);
    }

    void resized() override
    {
        layoutHeader();
        const juce::Rectangle<int> content (0, kContentY, W, kContentH);
        for (auto& pg : pages) pg->setBounds (content);
        cosmos->setBounds (content.withHeight (H - kKeysH - kHeaderH));
        browser->setBounds (0, kContentY, W, kContentH + kMacroH + kStripH);

        layoutMacros();
        const int y = H - kKeysH;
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
        if (arrival < 1.0f)
        {
            if (opened == 0) opened = now;
            arrival = reducedMotion ? 1.0f : juce::jmin (1.0f, (float) ((now - opened) / 0.58));
            repaint (5, 0, 62, 56);
        }
        const int planet = proc.planetIndex.load();
        const int themeIdx = proc.themeIndex.load();
        const int resolved = resolveTheme (themeIdx, planet);
        if (resolved != shownTheme) applyTheme (resolved);
        setCurrentTheme (shownTheme);
        if (themeIdx != seenThemeIndex) { seenThemeIndex = themeIdx; cosmos->themeChanged(); }
        if (planet != seenPlanet)
        {
            seenPlanet = planet;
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
        if (modStrip.isVisible()) modStrip.refresh();
        for (int i = 0; i < kNumMacros; ++i)
        {
            if (macroKnobs[(size_t) i]->isVisible()) macroKnobs[(size_t) i]->refreshMod();
            if (macroChips[(size_t) i]->isVisible()) macroChips[(size_t) i]->refresh();
        }
        pitchWheel.refresh();
        modWheel.refresh();
        meter.refresh();
    }

   #if defined (PLANETS_OFFLINE_TOOL)
    juce::Image fullScreenSnapshot() { return cosmos->fullScreenSnapshot(); }
   #endif

    /** 0..6 synth tabs, 7 cosmos, 8 preset browser. */
    void showView (int v)
    {
        arrival = 1.0f;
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
        if (browser->isVisible()) openBrowser (false);
        cosmosMode = c;
        proc.cosmosView = c;
        synthBtn.setToggleState (false, juce::dontSendNotification);
        cosmosBtn.setToggleState (c, juce::dontSendNotification);
        cosmos->setVisible (c);
        setTab (tab);
        layoutHeader();
        layoutMacros();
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
        m.addItem (4, "Reduce motion", true, reducedMotion);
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
            else if (r == 4)
            {
                v.reducedMotion = ! v.reducedMotion;
                v.cosmos->setReducedMotion (v.reducedMotion);
            }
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
    juce::TextButton menuBtn { "Menu" }, sources { "Mod sources" }, labShortcut { "Lab" };
    juce::TextButton bankOne { "1-4" }, bankTwo { "5-8" };
    bool secondBank = false, patching = false;
    PresetButton presetBtn;
    std::array<std::unique_ptr<Knob>, kNumMacros> macroKnobs;
    std::array<std::unique_ptr<ModChip>, kNumMacros> macroChips;
    std::array<juce::Label, kNumMacros> macroLabels;
    ModStrip modStrip;
    Wheel pitchWheel, modWheel;
    Keys keys;
    OutMeter meter;
    int tab = 0, shownTheme = -1, seenPresetVersion = -1, seenPlanet = -1, seenThemeIndex = -1;
    bool cosmosMode = false, reducedMotion = false;
    double opened = 0;
    float arrival = 0.0f;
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

#if defined (PLANETS_OFFLINE_TOOL)
juce::Image PlanetsEditor::fullScreenSnapshot() { return view->fullScreenSnapshot(); }
#endif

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
