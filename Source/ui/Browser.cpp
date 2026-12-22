#include "Browser.h"
#include "../PluginProcessor.h"
#include "../planets/PlanetRenderer.h"

namespace planets
{
namespace
{
constexpr int kRowH = 28;
constexpr double kFetchAfter = 0.06;     // start rendering a hovered preset
constexpr double kDwell = 0.15;          // then play it
constexpr double kLeaveGrace = 0.10;     // keep playing this long after the mouse leaves the list
constexpr double kStatusSeconds = 4.0;

double nowSeconds() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

std::array<juce::Image, kNumPlanets>& thumbs()
{
    static std::array<juce::Image, kNumPlanets> t;
    return t;
}

} // namespace

void releaseBrowserCaches() { for (auto& im : thumbs()) im = {}; }

namespace
{
juce::String quoted (const juce::String& s)
{
    return juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9c")) + s + juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x9d"));
}

float textWidth (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

/** Five-pointed star, point up, centred in r. */
juce::Path starPath (juce::Rectangle<float> r)
{
    juce::Path p;
    const float ro = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f, ri = ro * 0.46f;
    const juce::Point<float> c (r.getCentreX(), r.getCentreY() + ro * 0.06f);
    for (int i = 0; i < 10; ++i)
    {
        const float a = juce::MathConstants<float>::pi * (float) i / 5.0f;
        const float rad = (i % 2 == 0) ? ro : ri;
        const juce::Point<float> pt (c.x + rad * std::sin (a), c.y - rad * std::cos (a));
        if (i == 0) p.startNewSubPath (pt);
        else p.lineTo (pt);
    }
    p.closeSubPath();
    return p;
}

/** Column layout of a row of the given width (shared by the rows and the rename box). */
struct RowLayout
{
    juce::Rectangle<int> star, name, category, world, playing, notes, rename, del, ask, confirm, keep;
};

RowLayout rowLayout (int w, int h)
{
    RowLayout l;
    l.star = { 8, 0, 24, h };
    int x = 38;
    const int nameW = juce::jmax (170, (int) ((float) w * 0.27f));
    l.name = { x, 0, nameW, h };
    x += nameW + 10;
    const int catW = juce::jmax (78, (int) ((float) w * 0.09f));
    l.category = { x, 0, catW, h };
    x += catW + 10;
    const int worldW = juce::jmax (120, (int) ((float) w * 0.13f));
    l.world = { x, 0, worldW, h };
    x += worldW + 8;
    l.playing = { x, 0, 16, h };
    x += 24;
    const int right = w - 12;
    l.del = { right - 54, 0, 54, h };
    l.rename = { l.del.getX() - 64, 0, 64, h };
    l.keep = { right - 46, 0, 46, h };
    l.confirm = { l.keep.getX() - 58, 0, 58, h };
    l.ask = { l.confirm.getX() - 150, 0, 146, h };
    l.notes = { x, 0, juce::jmax (0, right - x), h };
    return l;
}
} // namespace

// ============================================================================================
/** One preset in the list. Owns no state of its own beyond what the mouse is over. */
class PresetBrowser::Row : public juce::Component
{
public:
    explicit Row (PresetBrowser& b) : owner (b) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void setRow (int r)
    {
        if (r != row) zone = zNone;
        row = r;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto* e = owner.entry (row);
        if (e == nullptr) return;
        const auto& t = theme();
        const auto ink = wellText(), inkDim = wellDim();
        const auto l = rowLayout (getWidth(), getHeight());
        auto b = getLocalBounds().toFloat();
        const bool cur = owner.isCurrent (*e);
        const bool over = isMouseOver (true) && owner.renameRow != row;
        const bool fav = owner.favorites->isFavorite (e->key);
        const bool isUser = e->p->editable();
        const bool asking = owner.deleteRow == row;

        if (cur)
        {
            g.setColour (ink.withAlpha (0.075f));
            g.fillRect (b);
            g.setColour (t.accent);
            g.fillRect (b.withWidth (2.0f));
        }
        else if (over)
        {
            g.setColour (ink.withAlpha (0.045f));
            g.fillRect (b);
        }
        g.setColour (wellGrid());
        g.fillRect (b.removeFromBottom (1.0f).withTrimmedLeft (8.0f).withTrimmedRight (8.0f));

        // star
        const auto sp = starPath (l.star.toFloat().withSizeKeepingCentre (13.0f, 13.0f));
        if (fav)
        {
            g.setColour (t.accent);
            g.fillPath (sp);
        }
        else
        {
            const bool hot = zone == zStar;
            g.setColour (hot ? ink : inkDim.withAlpha (over ? 0.8f : 0.4f));
            g.strokePath (sp, juce::PathStrokeType (1.1f, juce::PathStrokeType::curved));
        }

        // name, category, world
        if (owner.renameRow != row)
        {
            g.setColour (ink);
            g.setFont (Fonts::ui (16.0f, cur));
            g.drawText (e->p->name, l.name, juce::Justification::centredLeft, true);
        }
        g.setFont (Fonts::ui (14.5f));
        g.setColour (inkDim);
        g.drawText (e->p->category, l.category, juce::Justification::centredLeft, true);

        auto w = l.world;
        const int planet = juce::jlimit (0, kNumPlanets - 1, e->p->planet);
        const auto thumb = w.removeFromLeft (16).withSizeKeepingCentre (16, 16).toFloat();
        const auto& img = thumbs()[(size_t) planet];
        if (img.isValid())
        {
            g.setOpacity (1.0f);
            g.drawImage (img, thumb, juce::RectanglePlacement::centred);
        }
        else
        {
            g.setColour (wellGrid());
            g.drawEllipse (thumb.reduced (2.0f), 1.0f);
        }
        w.removeFromLeft (7);
        g.setColour (inkDim);
        g.drawText (planetInfo (planet).name, w, juce::Justification::centredLeft, true);

        // the preset being previewed
        if (owner.playingRow == row && owner.wasSounding)
        {
            auto pr = l.playing.toFloat().withSizeKeepingCentre (11.0f, 10.0f);
            const float hs[] = { 0.5f, 1.0f, 0.7f };
            g.setColour (t.accent);
            for (int i = 0; i < 3; ++i)
            {
                const float bh = pr.getHeight() * hs[i];
                g.fillRect (juce::Rectangle<float> (pr.getX() + (float) i * 4.0f, pr.getBottom() - bh, 2.5f, bh));
            }
        }

        // notes, or the actions on your own presets
        g.setFont (Fonts::ui (14.5f));
        if (asking)
        {
            g.setColour (ink);
            g.drawText ("Delete this preset?", l.ask, juce::Justification::centredRight, false);
            g.setColour (zone == zConfirm ? t.accent.brighter (0.2f) : t.accent);
            g.drawText ("Delete", l.confirm, juce::Justification::centred, false);
            g.setColour (zone == zKeep ? ink : inkDim);
            g.drawText ("Keep", l.keep, juce::Justification::centred, false);
            return;
        }
        const bool actions = isUser && over;
        auto notesR = actions ? l.notes.withRight (l.rename.getX() - 8) : l.notes;
        juce::String notes = e->p->description;
        if (notes.isEmpty() && isUser) notes = "Your preset";
        if (e->p->pack.isNotEmpty() && owner.bank != Bank::pack)
            notes = SoundPack::labelFor (e->p->pack) + (notes.isEmpty() ? juce::String() : juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")) + notes);
        g.setColour (inkDim.withMultipliedAlpha (0.85f));
        g.drawText (notes, notesR, juce::Justification::centredLeft, true);
        if (actions)
        {
            g.setColour (zone == zRename ? ink : inkDim);
            g.drawText ("Rename", l.rename, juce::Justification::centred, false);
            g.setColour (zone == zDelete ? ink : inkDim);
            g.drawText ("Delete", l.del, juce::Justification::centred, false);
        }
    }

    void mouseEnter (const juce::MouseEvent& e) override
    {
        owner.hover (row);
        zone = zoneAt (e.getPosition());
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto z = zoneAt (e.getPosition());
        if (z != zone) { zone = z; repaint(); }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        owner.hover (-1);
        zone = zNone;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (owner.entry (row) == nullptr) return;
        if (e.mods.isPopupMenu())
        {
            owner.showRowMenu (row);
            return;
        }
        switch (zoneAt (e.getPosition()))
        {
            case zStar:    owner.toggleFavorite (row); break;
            case zRename:  owner.beginRename (row); break;
            case zDelete:  owner.askDelete (row); break;
            case zConfirm: owner.confirmDelete (row); break;
            case zKeep:    owner.deleteRow = -1; repaint(); break;
            case zBody:
            case zNone:
            default:
                if (owner.deleteRow == row) { owner.deleteRow = -1; repaint(); }
                else owner.load (row);
                break;
        }
    }

private:
    enum Zone { zNone, zBody, zStar, zRename, zDelete, zConfirm, zKeep };

    Zone zoneAt (juce::Point<int> p) const
    {
        const auto* e = owner.entry (row);
        if (e == nullptr || ! getLocalBounds().contains (p)) return zNone;
        const auto l = rowLayout (getWidth(), getHeight());
        if (l.star.contains (p)) return zStar;
        if (owner.deleteRow == row)
        {
            if (l.confirm.contains (p)) return zConfirm;
            if (l.keep.contains (p)) return zKeep;
        }
        else if (e->p->editable())
        {
            if (l.rename.contains (p)) return zRename;
            if (l.del.contains (p)) return zDelete;
        }
        return zBody;
    }

    PresetBrowser& owner;
    int row = -1;
    Zone zone = zNone;
};

// ============================================================================================
/** Category tabs with the number of matching presets next to each. */
class PresetBrowser::TabBar : public juce::Component
{
public:
    explicit TabBar (PresetBrowser& b) : owner (b) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = theme();
        layoutTabs();
        g.setColour (t.outline);
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
        for (int i = 0; i < kNumTabs; ++i)
        {
            const auto r = rects[(size_t) i];
            const bool sel = owner.tab == i, hot = hover == i;
            const auto label = owner.tabName (i);
            const float lw = textWidth (labelFont(), label);
            g.setFont (labelFont());
            g.setColour (sel || hot ? t.text : t.dim);
            g.drawText (label, r.withWidth ((int) std::ceil (lw) + 2), juce::Justification::centredLeft, false);
            g.setFont (countFont());
            g.setColour (t.dim.withAlpha (sel ? 0.95f : 0.6f));
            g.drawText (juce::String (owner.counts[(size_t) i]), r.withTrimmedLeft ((int) std::ceil (lw) + 6),
                        juce::Justification::centredLeft, false);
            if (sel)
            {
                g.setColour (t.accent);
                g.fillRect (r.getX(), getHeight() - 2, r.getWidth(), 2);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = tabAt (e.getPosition());
        if (h != hover) { hover = h; repaint(); }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hover >= 0) { hover = -1; repaint(); }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = tabAt (e.getPosition());
        if (i >= 0) owner.setTab (i);
    }

private:
    static constexpr int kGap = 19;
    static juce::Font labelFont() { return Fonts::ui (16.0f); }
    static juce::Font countFont() { return Fonts::ui (13.0f); }

    void layoutTabs()
    {
        int x = 2;
        for (int i = 0; i < kNumTabs; ++i)
        {
            // the label is drawn from a whole-pixel width, so leave a little slack for the count
            const int w = (int) std::ceil (textWidth (labelFont(), owner.tabName (i)) + 9.0f
                                           + textWidth (countFont(), juce::String (owner.counts[(size_t) i])));
            rects[(size_t) i] = { x, 0, w, getHeight() };
            x += w + kGap;
        }
    }

    int tabAt (juce::Point<int> p)
    {
        layoutTabs();
        for (int i = 0; i < kNumTabs; ++i)
            if (rects[(size_t) i].expanded (kGap / 2, 0).contains (p)) return i;
        return -1;
    }

    PresetBrowser& owner;
    std::array<juce::Rectangle<int>, kNumTabs> rects {};
    int hover = -1;
};

// ============================================================================================
PresetBrowser::PresetBrowser (PlanetsProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);

    tabBar = std::make_unique<TabBar> (*this);
    addAndMakeVisible (*tabBar);

    list.setRowHeight (kRowH);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    list.setOutlineThickness (0);
    list.setMultipleSelectionEnabled (false);
    list.getViewport()->setScrollBarThickness (8);
    addAndMakeVisible (list);

    search.setTextToShowWhenEmpty ("Search names, worlds, notes", theme().dim);
    search.setFont (Fonts::ui (16.0f));
    search.setTooltip ("Every word must match. Enter loads the first result.");
    search.onTextChange = [this] { filter(); selectCurrent(); };
    search.onReturnKey = [this] { if (! shown.empty()) load (0); };
    search.onEscapeKey = [this]
    {
        if (search.isEmpty()) { if (onClose) onClose(); }
        else { search.clear(); filter(); selectCurrent(); }
    };
    addAndMakeVisible (search);

    worldBox.addItem ("All worlds", 1);
    for (int i = 0; i < kNumPlanets; ++i) worldBox.addItem (planetInfo (i).name, i + 2);
    worldBox.setSelectedId (1, juce::dontSendNotification);
    worldBox.setTooltip ("Only presets made for one world");
    worldBox.onChange = [this] { filter(); selectCurrent(); };
    addAndMakeVisible (worldBox);

    sortBox.addItemList ({ "Bank order", "Sort by name", "Sort by type", "Sort by planet" }, 1);
    sortBox.setTooltip ("Order of the list");
    sortBox.setSelectedId (1, juce::dontSendNotification);
    sortBox.onChange = [this] { filter(); selectCurrent(); };
    packName.setTextToShowWhenEmpty ("Name this pack", theme().dim);
    packName.setFont (Fonts::ui (16.0f));
    packName.onReturnKey = [this] { createPack(); };
    createBtn.setTooltip ("Save the sounds in this list as a new extension pack");
    createBtn.onClick = [this] { createPack(); };
    addAndMakeVisible (sortBox);
    addChildComponent (packName);
    addChildComponent (createBtn);

    addChildComponent (morePacks);
    setButtonStyle (morePacks, ButtonStyle::segment);
    morePacks.setTooltip ("Your other packs");
    morePacks.onClick = [this] { showMorePacks(); };

    const bool previewOn = favorites->previewEnabled();
    previewBtn.setToggleState (previewOn, juce::dontSendNotification);
    previewBtn.setTooltip ("Play a short phrase when the mouse rests on a preset");
    previewBtn.onClick = [this]
    {
        const bool on = previewBtn.getToggleState();
        favorites->setPreviewEnabled (on);
        proc.preview.setEnabled (on);
        previewGain.setEnabled (on);
        if (! on) stopPreview();
    };
    addAndMakeVisible (previewBtn);

    previewGain.setSliderStyle (juce::Slider::LinearHorizontal);
    previewGain.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    previewGain.setRange (-36.0, 0.0, 0.5);
    previewGain.setValue (favorites->previewGainDb(), juce::dontSendNotification);
    previewGain.setDoubleClickReturnValue (true, -6.0);
    previewGain.setTooltip ("Preview volume");
    previewGain.setEnabled (previewOn);
    previewGain.onValueChange = [this]
    {
        proc.preview.setGainDb ((float) previewGain.getValue());
        gainDirty = true;
    };
    addAndMakeVisible (previewGain);
    proc.preview.setEnabled (previewOn);
    proc.preview.setGainDb (favorites->previewGainDb());

    saveBtn.setTooltip ("Save the current sound as your own preset");
    saveBtn.onClick = [this] { showSaveRow (! saving); };
    folderBtn.setTooltip ("Open the folder that holds your presets");
    folderBtn.onClick = [this]
    {
        const auto dir = bank == Bank::pack || bank == Bank::favorites ? PresetLibrary::packFolder() : PresetLibrary::userFolder();
        dir.createDirectory();
        dir.startAsProcess();
    };
    closeBtn.setTooltip ("Back to the instrument (Esc)");
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    for (auto* b : { &saveBtn, &folderBtn, &closeBtn }) addAndMakeVisible (b);

    saveName.setFont (Fonts::ui (16.0f));
    saveName.setTextToShowWhenEmpty ("Preset name", theme().dim);
    saveName.onReturnKey = [this] { confirmSave(); };
    saveName.onEscapeKey = [this] { showSaveRow (false); };
    saveName.onTextChange = [this]
    {
        replacePending = false;
        if (status.isNotEmpty()) setStatus ({});
    };
    saveCategory.addItemList (PresetLibrary::categories(), 1);
    saveCategory.setTooltip ("Category");
    saveOk.onClick = [this] { confirmSave(); };
    saveCancel.onClick = [this] { showSaveRow (false); };
    for (auto* c : std::initializer_list<juce::Component*> { &saveName, &saveCategory, &saveOk, &saveCancel })
        addChildComponent (c);

    renameBox.setFont (Fonts::ui (16.0f));
    renameBox.onReturnKey = [this] { commitRename(); };
    renameBox.onEscapeKey = [this] { cancelRename(); };
    renameBox.onFocusLost = [this] { commitRename(); };
    addChildComponent (renameBox);

    reload();
    showBankOfCurrent();
}

PresetBrowser::~PresetBrowser()
{
    stopTimer();
    proc.preview.stop();
    list.setModel (nullptr);
}

// --------------------------------------------------------------------------------------------
const PresetBrowser::Entry* PresetBrowser::entry (int row) const
{
    return row >= 0 && row < (int) shown.size() ? &shown[(size_t) row] : nullptr;
}

juce::String PresetBrowser::tabName (int t) const
{
    if (t == tabAll) return "All";
    return PresetLibrary::categories()[t - 1];
}

bool PresetBrowser::isCurrent (const Entry& e) const
{
    if (e.factoryIndex >= 0) return e.factoryIndex == proc.currentFactoryIndex;
    if (e.p->pack.isNotEmpty() || proc.currentPackKey.isNotEmpty()) return e.key == proc.currentPackKey;
    return proc.currentFactoryIndex < 0 && e.p->name == proc.currentPresetName;
}

bool PresetBrowser::isFavorite (int row) const
{
    const auto* e = entry (row);
    return e != nullptr && favorites->isFavorite (e->key);
}

bool PresetBrowser::matches (const Preset& p, const juce::StringArray& words, int world) const
{
    if (world >= 0 && p.planet != world) return false;
    for (auto& w : words)
    {
        if (w.isEmpty()) continue;
        if (SoundPack::labelFor (p.pack).containsIgnoreCase (w) || p.name.containsIgnoreCase (w) || p.category.containsIgnoreCase (w) || p.description.containsIgnoreCase (w)
            || juce::String (planetInfo (juce::jlimit (0, kNumPlanets - 1, p.planet)).name).containsIgnoreCase (w))
            continue;
        return false;
    }
    return true;
}

void PresetBrowser::reload()
{
    cancelRename();
    deleteRow = -1;
    favorites->syncFromDisk();
    user = PresetLibrary::loadUserPresets();
    packs = PresetLibrary::packs (PresetLibrary::packFolder());
    rebuildBanks();
    updateCollectionBar();
    filter();
    selectCurrent();
}

void PresetBrowser::filter()
{
    stopPreview();
    hoverRow = -1;
    deleteRow = -1;
    if (renameRow >= 0) cancelRename();

    auto words = juce::StringArray::fromTokens (search.getText().trim(), " ", "\"");
    words.removeEmptyStrings();
    const int world = worldBox.getSelectedId() - 2;
    const auto& cats = PresetLibrary::categories();
    const auto& f = PresetLibrary::factory();

    counts.fill (0);
    shown.clear();
    for (auto& b : banks) b.count = 0;
    const auto count = [this] (Bank which, const juce::String& pack = {})
    {
        for (auto& b : banks)
            if (b.bank == which && b.pack == pack) ++b.count;
    };
    const auto consider = [&] (const Preset& p, int factoryIndex)
    {
        if (! matches (p, words, world)) return;
        Entry e;
        e.p = &p;
        e.factoryIndex = factoryIndex;
        e.key = PresetLibrary::keyFor (p);
        const bool fav = favorites->isFavorite (e.key);
        const Bank home = factoryIndex >= 0 ? Bank::planets : p.pack.isNotEmpty() ? Bank::pack : Bank::user;
        count (Bank::all);
        count (home, p.pack);
        if (fav) count (Bank::favorites);
        if (! (bank == Bank::all || (bank == Bank::favorites && fav) || (bank == home && (bank != Bank::pack || p.pack == bankPack))))
            return;

        const int ci = cats.indexOf (p.category);
        ++counts[tabAll];
        if (ci >= 0) ++counts[(size_t) (1 + ci)];
        if (tab == tabAll || ci == tab - 1) shown.push_back (std::move (e));
    };
    for (size_t i = 0; i < f.size(); ++i) consider (f[i], (int) i);
    for (auto& u : user) consider (u, -1);
    for (auto& pack : packs)
        for (auto& p : pack->sounds) consider (p, -1);
    if (const int sort = sortBox.getSelectedId(); sort > 1)
    {
        std::stable_sort (shown.begin(), shown.end(), [sort] (const Entry& a, const Entry& b)
        {
            if (sort == 3 && a.p->category != b.p->category) return a.p->category < b.p->category;
            if (sort == 4 && a.p->planet != b.p->planet)
            {
                auto worldName = [] (int i) { return juce::String (planetInfo (juce::jlimit (0, kNumPlanets - 1, i)).name); };
                return worldName (a.p->planet).compareIgnoreCase (worldName (b.p->planet)) < 0;
            }
            return a.p->name.compareNatural (b.p->name) < 0;
        });
    }
    createBtn.setEnabled (! shown.empty());
    layoutBanks();
    seenFavVersion = favorites->version();

    ignoreSelection = true;
    list.deselectAllRows();
    list.updateContent();
    ignoreSelection = false;
    list.repaint();
    tabBar->repaint();
    repaint();
}

int PresetBrowser::currentRow() const
{
    for (size_t i = 0; i < shown.size(); ++i)
        if (isCurrent (shown[i])) return (int) i;
    return -1;
}

void PresetBrowser::selectCurrent()
{
    const int row = currentRow();
    if (row < 0) return;
    ignoreSelection = true;
    list.selectRow (row, false, true);
    ignoreSelection = false;
}

// --------------------------------------------------------------------------------------------
void PresetBrowser::rebuildBanks()
{
    std::vector<BankButton> next;
    const auto add = [&] (Bank which, const juce::String& label, const juce::String& pack = {})
    {
        BankButton b;
        b.bank = which;
        b.pack = pack;
        b.label = label;
        b.button = std::make_unique<juce::TextButton>();
        setButtonStyle (*b.button, ButtonStyle::segment);
        b.button->getProperties().set ("asWritten", true);
        b.button->onClick = [this, which, pack] { setBank (which, pack); };
        addChildComponent (*b.button);
        next.push_back (std::move (b));
    };
    add (Bank::all, "All");
    add (Bank::planets, "Planets");
    for (auto& p : packs) add (Bank::pack, p->label(), p->name);
    add (Bank::favorites, "Favorites");
    add (Bank::user, "User");
    banks = std::move (next);
    if (bank == Bank::pack && std::none_of (packs.begin(), packs.end(), [this] (auto& p) { return p->name == bankPack; }))
    {
        bank = Bank::planets;
        bankPack.clear();
    }
}

/** Banks from the left, favorites and your own sounds on the right. Packs that do not fit go under More. */
void PresetBrowser::layoutBanks()
{
    if (banks.empty() || bankArea.isEmpty()) return;
    auto r = bankArea;
    const auto place = [&] (BankButton& b, bool fromRight, int reserve)
    {
        const auto text = b.label + "   " + juce::String (b.count);
        const int w = (int) std::ceil (textWidth (Fonts::ui (16.0f, true), text)) + 30;
        const bool fits = r.getWidth() - reserve >= w;
        if (b.button->getButtonText() != text) b.button->setButtonText (text);
        b.button->setToggleState (b.bank == bank && b.pack == bankPack, juce::dontSendNotification);
        b.button->setVisible (fits);
        if (! fits) return false;
        b.button->setBounds (fromRight ? r.removeFromRight (w) : r.removeFromLeft (w));
        if (fromRight) r.removeFromRight (4);
        else r.removeFromLeft (4);
        return true;
    };
    for (auto it = banks.rbegin(); it != banks.rend(); ++it)
        if (it->bank == Bank::favorites || it->bank == Bank::user) place (*it, true, 0);
    r.removeFromRight (18);
    bool all = true, hiddenIsShown = false;
    for (auto& b : banks)
    {
        if (b.bank == Bank::favorites || b.bank == Bank::user) continue;
        if (! all) b.button->setVisible (false);
        else all = place (b, false, &b == &banks[banks.size() - 3] ? 0 : 84);
        if (! all && b.bank == bank && b.pack == bankPack) hiddenIsShown = true;
    }
    morePacks.setVisible (! all);
    morePacks.setToggleState (hiddenIsShown, juce::dontSendNotification);
    if (! all) morePacks.setBounds (r.removeFromLeft (80));
}

void PresetBrowser::showMorePacks()
{
    juce::PopupMenu m;
    for (size_t i = 0; i < banks.size(); ++i)
        if (banks[i].bank == Bank::pack && ! banks[i].button->isVisible())
            m.addItem ((int) i + 1, banks[i].label + "   " + juce::String (banks[i].count), true, banks[i].pack == bankPack && bank == Bank::pack);
    juce::Component::SafePointer<PresetBrowser> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&morePacks), [safe] (int r)
    {
        if (safe != nullptr && r > 0 && r <= (int) safe->banks.size())
            safe->setBank (Bank::pack, safe->banks[(size_t) r - 1].pack);
    });
}

void PresetBrowser::setBank (Bank which, const juce::String& packName)
{
    const auto name = which == Bank::pack ? packName : juce::String();
    if (which == bank && name == bankPack) { layoutBanks(); return; }
    bank = which;
    bankPack = name;
    updateCollectionBar();
    filter();
    if (tab != tabAll && shown.empty()) { tab = tabAll; filter(); }
    list.scrollToEnsureRowIsOnscreen (0);
    selectCurrent();
}

void PresetBrowser::showBankOfCurrent()
{
    bank = Bank::planets;
    bankPack.clear();
    if (proc.currentPackKey.isNotEmpty())
    {
        for (auto& p : packs)
            if (proc.currentPackKey.startsWith ("pack:" + p->name + ":")) { bank = Bank::pack; bankPack = p->name; }
    }
    else if (proc.currentFactoryIndex < 0
             && std::any_of (user.begin(), user.end(), [this] (auto& p) { return p.name == proc.currentPresetName; }))
        bank = Bank::user;
    tab = tabAll;
    search.setText ({}, false);
    worldBox.setSelectedId (1, juce::dontSendNotification);
    updateCollectionBar();
    filter();
    selectCurrent();
}

void PresetBrowser::step (int delta)
{
    if (currentRow() < 0) showBankOfCurrent();
    if (shown.empty()) return;
    const int n = (int) shown.size(), at = currentRow();
    load (at < 0 ? (delta > 0 ? 0 : n - 1) : ((at + delta) % n + n) % n);
}

void PresetBrowser::setTab (int t)
{
    t = juce::jlimit (0, kNumTabs - 1, t);
    if (t == tab) return;
    tab = t;
    updateCollectionBar();
    filter();
    list.scrollToEnsureRowIsOnscreen (0);
    selectCurrent();
}

// --------------------------------------------------------------------------------------------
juce::Component* PresetBrowser::refreshComponentForRow (int row, bool, juce::Component* existing)
{
    auto* r = dynamic_cast<Row*> (existing);
    if (row < 0 || row >= (int) shown.size())
    {
        delete existing;
        return nullptr;
    }
    if (r == nullptr)
    {
        delete existing;
        r = new Row (*this);
    }
    r->setRow (row);
    return r;
}

void PresetBrowser::selectedRowsChanged (int lastRowSelected)
{
    if (! ignoreSelection && lastRowSelected >= 0) load (lastRowSelected);
}

void PresetBrowser::returnKeyPressed (int lastRowSelected)
{
    if (lastRowSelected >= 0) load (lastRowSelected);
}

void PresetBrowser::listWasScrolled()
{
    if (renameRow >= 0) cancelRename();
}

void PresetBrowser::repaintRow (int row)
{
    if (row < 0) return;
    if (auto* c = list.getComponentForRowNumber (row)) c->repaint();
}

// --------------------------------------------------------------------------------------------
void PresetBrowser::load (int row)
{
    const auto* e = entry (row);
    if (e == nullptr) return;
    stopPreview();
    deleteRow = -1;
    if (row == hoverRow) auditioned = true;    // the click ends this row's preview; hover another row for the next
    ignoreSelection = true;
    list.selectRow (row, true, true);
    ignoreSelection = false;
    const Preset chosen = *e->p;               // the callback may reload the lists
    const int factoryIndex = e->factoryIndex;
    if (onLoad) onLoad (chosen, factoryIndex);
    list.repaint();
}

void PresetBrowser::hover (int row)
{
    const double now = nowSeconds();
    if (row < 0)
    {
        if (hoverRow >= 0) leftAt = now;
        hoverRow = -1;
        return;
    }
    if (row != hoverRow)
    {
        hoverRow = row;
        hoverSince = now;
        auditioned = fetched = false;
    }
}

void PresetBrowser::stopPreview()
{
    proc.preview.stop();
    const int prev = playingRow;
    playingRow = -1;
    repaintRow (prev);
}

void PresetBrowser::refresh()
{
    const double now = nowSeconds();
    if (lensEpoch <= 0.0) lensEpoch = now;
    if (isVisible()) repaint (lensCircle().getSmallestIntegerContainer().expanded (2));
    if (const auto* le = lensEntry(); le != lensShown)
    {
        lensShown = le;
        repaint (lensArea);
    }

    // planet thumbnails, one per call until all are drawn
    auto& th = thumbs();
    for (int i = 0; i < kNumPlanets; ++i)
        if (! th[(size_t) i].isValid())
        {
            th[(size_t) i] = juce::NativeImageType().convert (PlanetRenderer::snapshot (i, 32, 2.0));
            list.repaint();
            break;
        }

    // stars set by another instance (or another process)
    if (now - lastDiskCheck > 2.0)
    {
        lastDiskCheck = now;
        favorites->syncFromDisk();
    }
    if (favorites->version() != seenFavVersion)
    {
        filter();
        selectCurrent();
    }

    // hover audition: render shortly after the mouse arrives, play once it has rested
    auto& pv = proc.preview;
    const bool canPreview = previewBtn.getToggleState() && renameRow < 0 && ! saving;
    if (hoverRow >= 0 && canPreview && hoverRow != deleteRow)
    {
        if (const auto* e = entry (hoverRow))
        {
            if (! fetched && now - hoverSince >= kFetchAfter)
            {
                fetched = true;
                pv.prefetch (*e->p);
            }
            if (! auditioned && now - hoverSince >= kDwell)
            {
                auditioned = true;
                neighboursFetched = false;
                const int prev = playingRow;
                playingRow = hoverRow;
                pv.play (*e->p);
                repaintRow (prev);
            }
        }
    }
    else if (hoverRow < 0 && playingRow >= 0 && now - leftAt >= kLeaveGrace)
        stopPreview();

    // warm the rows around the one playing once it is ready (the worker renders the newest request first)
    if (playingRow >= 0 && ! neighboursFetched)
        if (const auto* e = entry (playingRow); e != nullptr && pv.isCached (*e->p))
        {
            neighboursFetched = true;
            if (const auto* n = entry (playingRow - 1)) pv.prefetch (*n->p);
            if (const auto* n = entry (playingRow + 1)) pv.prefetch (*n->p);
        }

    const bool sounding = pv.isSounding() && playingRow >= 0;
    if (sounding != wasSounding)
    {
        wasSounding = sounding;
        repaintRow (playingRow);
    }

    // keep the preview volume once the user lets go of the slider
    if (gainDirty && ! previewGain.isMouseButtonDown())
    {
        gainDirty = false;
        favorites->setPreviewGainDb ((float) previewGain.getValue());
        seenFavVersion = favorites->version();
    }

    if (status.isNotEmpty() && now - statusAt > kStatusSeconds)
        setStatus ({});
}

// --------------------------------------------------------------------------------------------
void PresetBrowser::toggleFavorite (int row)
{
    const auto* e = entry (row);
    if (e == nullptr) return;
    const bool on = ! favorites->isFavorite (e->key);
    favorites->setFavorite (e->key, on);
    if (bank == Bank::favorites)
    {
        filter();
        selectCurrent();
        return;
    }
    for (auto& b : banks)
        if (b.bank == Bank::favorites) b.count = juce::jmax (0, b.count + (on ? 1 : -1));
    layoutBanks();
    seenFavVersion = favorites->version();
    repaintRow (row);
}

void PresetBrowser::showRowMenu (int row)
{
    const auto* e = entry (row);
    if (e == nullptr) return;
    stopPreview();
    juce::PopupMenu m;
    m.addItem (1, "Load");
    m.addItem (2, isFavorite (row) ? "Remove from favorites" : "Add to favorites");
    if (e->p->editable())
    {
        m.addSeparator();
        m.addItem (3, "Rename");
        m.addItem (4, "Delete");
        m.addItem (5, "Show in folder");
    }
    juce::Component::SafePointer<PresetBrowser> safe (this);
    const auto key = e->key;
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, key] (int result)
    {
        if (safe == nullptr || result == 0) return;
        auto& b = *safe;
        int r = -1;
        for (size_t i = 0; i < b.shown.size(); ++i)
            if (b.shown[i].key == key) r = (int) i;
        if (r < 0) return;
        switch (result)
        {
            case 1: b.load (r); break;
            case 2: b.toggleFavorite (r); break;
            case 3: b.beginRename (r); break;
            case 4: b.askDelete (r); break;
            case 5: b.shown[(size_t) r].p->file.revealToUser(); break;
            default: break;
        }
    });
}

void PresetBrowser::beginRename (int row)
{
    const auto* e = entry (row);
    if (e == nullptr || ! e->p->editable()) return;
    stopPreview();
    deleteRow = -1;
    list.scrollToEnsureRowIsOnscreen (row);
    renameRow = row;
    renameKey = e->key;
    const auto rowR = list.getRowPosition (row, true) + list.getPosition();
    const auto l = rowLayout (list.getVisibleRowWidth(), kRowH);
    renameBox.setBounds (rowR.getX() + l.name.getX() - 6, rowR.getY() + 2, l.name.getWidth() + 12, kRowH - 4);
    renameBox.setText (e->p->name, false);
    renameBox.setVisible (true);
    renameBox.toFront (true);
    renameBox.grabKeyboardFocus();
    renameBox.selectAll();
    repaintRow (row);
}

void PresetBrowser::cancelRename()
{
    if (renameRow < 0) return;
    const int row = renameRow;
    renameRow = -1;
    renameBox.setVisible (false);
    repaintRow (row);
}

void PresetBrowser::commitRename()
{
    if (renameRow < 0) return;
    const auto key = renameKey;
    const auto newName = renameBox.getText().trim();
    const int row = renameRow;
    renameRow = -1;
    renameBox.setVisible (false);
    repaintRow (row);

    for (auto& u : user)
    {
        if (PresetLibrary::keyFor (u) != key) continue;
        if (newName.isEmpty() || newName == u.name) return;
        const auto oldName = u.name;
        juce::String err;
        if (PresetLibrary::renameUserPreset (u, newName, err))
        {
            favorites->rename (key, PresetLibrary::keyFor (u));
            const bool wasCurrent = proc.currentFactoryIndex < 0 && proc.currentPresetName == oldName;
            if (wasCurrent) proc.currentPresetName = u.name;
            setStatus ("Renamed to " + quoted (u.name));
            reload();
            if (wasCurrent)
                if (auto* top = getTopLevelComponent()) top->repaint();
        }
        else
            setStatus (err);
        return;
    }
}

void PresetBrowser::askDelete (int row)
{
    const auto* e = entry (row);
    if (e == nullptr || ! e->p->editable()) return;
    stopPreview();
    const int prev = deleteRow;
    deleteRow = row;
    repaintRow (prev);
    repaintRow (row);
}

void PresetBrowser::confirmDelete (int row)
{
    const auto* e = entry (row);
    deleteRow = -1;
    if (e == nullptr || ! e->p->editable()) return;
    const Preset doomed = *e->p;
    const auto key = e->key;
    if (PresetLibrary::deleteUserPreset (doomed))
    {
        favorites->setFavorite (key, false);
        setStatus ("Deleted " + quoted (doomed.name));
        reload();
    }
    else
    {
        setStatus ("Could not delete " + quoted (doomed.name));
        repaintRow (row);
    }
}

// --------------------------------------------------------------------------------------------
void PresetBrowser::showSaveRow (bool show)
{
    saving = show;
    replacePending = false;
    for (auto* c : std::initializer_list<juce::Component*> { &saveName, &saveCategory, &saveOk, &saveCancel })
        c->setVisible (show);
    saveBtn.setToggleState (show, juce::dontSendNotification);
    updateCollectionBar();
    if (show)
    {
        stopPreview();
        cancelRename();
        saveName.setText (proc.currentPresetName, false);
        const int ci = PresetLibrary::categories().indexOf (PresetLibrary::normaliseCategory (proc.currentPresetCategory));
        saveCategory.setSelectedItemIndex (juce::jmax (0, ci), juce::dontSendNotification);
    }
    resized();
    repaint();
    if (show)
    {
        saveName.grabKeyboardFocus();
        saveName.selectAll();
    }
}

void PresetBrowser::confirmSave()
{
    const auto name = saveName.getText().trim();
    if (name.isEmpty())
    {
        setStatus ("Type a name for the preset");
        saveName.grabKeyboardFocus();
        return;
    }
    const auto cat = saveCategory.getText().isNotEmpty() ? saveCategory.getText() : juce::String ("Synths");
    if (PresetLibrary::userPresetFile (name).existsAsFile() && ! replacePending)
    {
        replacePending = true;
        setStatus (quoted (name) + " exists. Save again to replace it.");
        return;
    }
    auto p = proc.captureState (name, cat);
    juce::String err;
    if (! PresetLibrary::saveUserPreset (p, err))
    {
        setStatus (err);
        return;
    }
    proc.currentPackKey.clear();
    proc.currentPresetName = name;
    proc.currentPresetCategory = cat;
    proc.currentFactoryIndex = -1;
    showSaveRow (false);
    setStatus ("Saved " + quoted (name));
    tab = tabAll;
    bank = Bank::user;
    bankPack.clear();
    reload();
    if (auto* top = getTopLevelComponent()) top->repaint();
}

void PresetBrowser::updateCollectionBar()
{
    packName.setVisible (! saving && canMakePack());
    createBtn.setVisible (! saving && canMakePack());
    folderBtn.setTooltip (bank == Bank::pack || bank == Bank::favorites ? "Open the folder that holds your packs" : "Open the folder that holds your presets");
    resized();
}

void PresetBrowser::createPack()
{
    if (! canMakePack() || saving) return;
    std::vector<const Preset*> sounds;
    for (auto& e : shown) sounds.push_back (e.p);
    const auto name = packName.getText().trim();
    auto result = PresetLibrary::createPack (PresetLibrary::packFolder(), name, sounds);
    if (result.failed()) { setStatus (result.getErrorMessage()); return; }
    packName.clear();
    search.setText ({}, false);
    worldBox.setSelectedId (1, juce::dontSendNotification);
    tab = tabAll;
    reload();
    setBank (Bank::pack, name);
    setStatus ("Pack created");
}

void PresetBrowser::setStatus (const juce::String& s)
{
    status = s;
    statusAt = nowSeconds();
    repaint (0, 0, getWidth(), 60);
}

// --------------------------------------------------------------------------------------------
void PresetBrowser::visibilityChanged()
{
    if (isVisible())
    {
        startTimerHz (30);
        if (! saving) list.grabKeyboardFocus();
    }
    else
    {
        stopTimer();
        stopPreview();
        hoverRow = -1;
        deleteRow = -1;
        cancelRename();
        if (saving) showSaveRow (false);
    }
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        if (renameRow >= 0) cancelRename();
        else if (saving) showSaveRow (false);
        else if (deleteRow >= 0) { const int r = deleteRow; deleteRow = -1; repaintRow (r); }
        else if (onClose) onClose();
        return true;
    }
    if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'F')
    {
        search.grabKeyboardFocus();
        return true;
    }
    return false;
}

const PresetBrowser::Entry* PresetBrowser::lensEntry() const
{
    if (const auto* e = entry (hoverRow)) return e;
    if (const auto* e = entry (list.getSelectedRow())) return e;
    for (auto& e : shown)
        if (isCurrent (e)) return &e;
    return shown.empty() ? nullptr : &shown.front();
}

juce::Rectangle<float> PresetBrowser::lensCircle() const
{
    auto r = lensArea.toFloat().reduced (18.0f, 16.0f);
    const float d = juce::jmin (r.getWidth(), r.getHeight() * 0.56f);
    return juce::Rectangle<float> (d, d).withCentre ({ r.getCentreX(), r.getY() + d * 0.5f });
}

void PresetBrowser::paintLens (juce::Graphics& g)
{
    const auto& t = theme();
    drawPanel (g, lensArea.toFloat(), {});
    const auto* e = lensEntry();
    const auto lens = lensCircle();
    const auto c = lens.getCentre();
    const float R = lens.getWidth() * 0.5f;

    // a turned metal bezel around a dark glass window
    g.setColour (juce::Colours::black.withAlpha (t.light ? 0.20f : 0.45f));
    g.fillEllipse (lens.translated (0.0f, 2.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4e4e0), c.x - R * 0.6f, c.y - R,
                                             juce::Colour (0xff5d5e62), c.x + R * 0.6f, c.y + R, false));
    g.fillEllipse (lens);
    const auto glass = lens.reduced (R * 0.075f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (glass.expanded (0.5f), 1.2f);
    g.setColour (t.bg);
    g.fillEllipse (glass);

    if (e != nullptr)
    {
        const int planet = juce::jlimit (0, kNumPlanets - 1, e->p->planet);
        const int diam = juce::roundToInt (glass.getWidth() * 0.62f);
        if (lensPlanet.planet() != planet || lensPlanet.diameter() != diam)
            lensPlanet.setup (planet, diam);
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addEllipse (glass);
        g.reduceClipRegion (clip);
        lensPlanet.draw (g, c, nowSeconds() - lensEpoch, 0.0f);
    }

    // glass: an inner shadow and one soft reflection
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), c.x, c.y,
                                             juce::Colours::black.withAlpha (0.55f), c.x + glass.getWidth() * 0.5f, c.y, true));
    g.fillEllipse (glass);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addEllipse (glass);
        g.reduceClipRegion (clip);
        const juce::Point<float> hc (c.x - R * 0.38f, c.y - R * 0.46f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.075f), hc.x, hc.y,
                                                 juce::Colours::white.withAlpha (0.0f), hc.x + R * 0.62f, hc.y, true));
        g.fillEllipse (juce::Rectangle<float> (R * 1.24f, R * 1.24f).withCentre (hc));
    }

    for (int i = 0; i < 96; ++i)
    {
        const float angle = juce::MathConstants<float>::twoPi * (float) i / 96;
        const juce::Point<float> dir (std::sin (angle), -std::cos (angle));
        g.setColour (juce::Colours::black.withAlpha (i % 8 == 0 ? 0.68f : 0.38f));
        g.drawLine ({ c + dir * (R - 1.5f), c + dir * (R - (i % 8 == 0 ? 7.5f : 4.5f)) }, 1.0f);
    }
    g.setColour (t.accent);
    g.fillEllipse (c.x - 2.5f, c.y - R + 2.5f, 5.0f, 5.0f);

    if (e == nullptr) return;
    auto r = lensArea.reduced (22, 0);
    r.setTop ((int) lens.getBottom() + 18);
    g.setColour (t.text);
    g.setFont (Fonts::title (23.0f));
    g.drawText (e->p->name, r.removeFromTop (26), juce::Justification::centredLeft, true);
    g.setColour (t.dim);
    g.setFont (Fonts::ui (14.0f));
    const int planet = juce::jlimit (0, kNumPlanets - 1, e->p->planet);
    g.drawText (e->p->category + juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")) + planetInfo (planet).name,
                r.removeFromTop (20), juce::Justification::centredLeft, true);
    r.removeFromTop (8);
    if (e->p->pack.isNotEmpty())
    {
        g.setColour (t.accent);
        g.drawText (SoundPack::labelFor (e->p->pack), r.removeFromTop (22), juce::Justification::centredLeft, true);
    }
    if (e->p->description.isNotEmpty())
    {
        g.setFont (Fonts::regular (16.0f));
        g.setColour (t.text.withAlpha (0.82f));
        g.drawFittedText (e->p->description, r.removeFromTop (58), juce::Justification::topLeft, 3, 1.0f);
    }
    // the four macros, printed like a legend under the window
    juce::StringArray names;
    for (int i = 0; i < 4; ++i)
        if (e->p->macroNames[(size_t) i].isNotEmpty()) names.add (juce::String (i + 1) + "  " + e->p->macroNames[(size_t) i]);
    if (! names.isEmpty())
    {
        auto m = r.removeFromBottom (juce::jmin (r.getHeight(), 22 * ((names.size() + 1) / 2) + 8));
        g.setColour (t.outline);
        g.fillRect (m.removeFromTop (1));
        m.removeFromTop (7);
        g.setFont (Fonts::ui (13.5f));
        g.setColour (t.dim);
        const int cw = m.getWidth() / 2;
        for (int i = 0; i < names.size(); ++i)
            g.drawText (names[i], m.getX() + (i % 2) * cw, m.getY() + (i / 2) * 22, cw - 6, 20, juce::Justification::centredLeft, true);
    }
}

juce::Rectangle<int> PresetBrowser::listArea() const
{
    return list.getBounds();
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (20, 12);
    auto head = r.removeFromTop (34);
    closeBtn.setBounds (head.removeFromRight (72).reduced (0, 3));
    head.removeFromRight (8);
    folderBtn.setBounds (head.removeFromRight (108).reduced (0, 3));
    head.removeFromRight (8);
    saveBtn.setBounds (head.removeFromRight (72).reduced (0, 3));
    head.removeFromRight (22);
    previewGain.setBounds (head.removeFromRight (92).reduced (0, 7));
    head.removeFromRight (6);
    previewBtn.setBounds (head.removeFromRight (98).reduced (0, 5));
    head.removeFromRight (22);
    worldBox.setBounds (head.removeFromRight (168).reduced (0, 3));
    head.removeFromRight (8);
    search.setBounds (head.removeFromRight (250).reduced (0, 3));

    r.removeFromTop (12);
    bankArea = r.removeFromTop (34);
    layoutBanks();
    r.removeFromTop (6);
    auto tabs = r.removeFromTop (36);
    sortBox.setBounds (tabs.removeFromRight (170).withTrimmedBottom (6));
    tabs.removeFromRight (14);
    tabBar->setBounds (tabs);
    if (packName.isVisible())
    {
        r.removeFromTop (10);
        auto bar = r.removeFromTop (30);
        packName.setBounds (bar.removeFromLeft (300));
        bar.removeFromLeft (8);
        createBtn.setBounds (bar.removeFromLeft (132));
    }
    if (saving)
    {
        r.removeFromTop (10);
        auto row = r.removeFromTop (30);
        saveName.setBounds (row.removeFromLeft (300));
        row.removeFromLeft (8);
        saveCategory.setBounds (row.removeFromLeft (150).reduced (0, 1));
        row.removeFromLeft (8);
        saveOk.setBounds (row.removeFromLeft (72));
        row.removeFromLeft (6);
        saveCancel.setBounds (row.removeFromLeft (80));
    }
    r.removeFromTop (12);
    lensArea = r.removeFromRight (juce::jlimit (240, 340, r.getWidth() / 3));
    r.removeFromRight (14);
    wellArea = r;
    list.setBounds (r.reduced (6, 6));
    if (renameRow >= 0) cancelRename();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const auto all = getLocalBounds().toFloat();
    fillPanel (g, all);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (t.light ? 0.10f : 0.025f), 0.0f, 0.0f,
                                             juce::Colours::black.withAlpha (t.light ? 0.05f : 0.10f), 0.0f, all.getBottom(), false));
    g.fillRect (all);
    drawWell (g, wellArea.toFloat(), 8.0f);
    paintLens (g);

    auto head = getLocalBounds().reduced (20, 12).removeFromTop (34);
    head.setRight (search.getX() - 16);
    g.setColour (t.text);
    g.setFont (Fonts::title (24.0f));
    const juce::String title ("Presets");
    const int tw = (int) std::ceil (textWidth (Fonts::title (24.0f), title));
    g.drawText (title, head.removeFromLeft (tw + 2), juce::Justification::centredLeft, false);
    head.removeFromLeft (12);
    g.setColour (t.dim);
    g.setFont (Fonts::ui (15.0f));
    const int n = (int) shown.size();
    const juce::String count = juce::String (n) + (n == 1 ? " preset" : " presets");
    const int cw = (int) std::ceil (textWidth (Fonts::ui (15.0f), count));
    g.drawText (count, head.removeFromLeft (cw + 2), juce::Justification::centredLeft, false);

    if (status.isNotEmpty())
    {
        // with the save row open the message sits beside it, where the eye already is
        juce::Rectangle<int> sr;
        if (saving) sr = { saveCancel.getRight() + 16, saveCancel.getY(), getWidth() - saveCancel.getRight() - 36, saveCancel.getHeight() };
        else sr = head.withTrimmedLeft (18);
        g.setColour (t.text);
        g.setFont (Fonts::ui (15.0f));
        g.drawText (status, sr, juce::Justification::centredLeft, true);
    }

    if (shown.empty())
    {
        juce::String msg;
        if (search.getText().trim().isNotEmpty() || worldBox.getSelectedId() > 1)
            msg = "Nothing matches. Try fewer words or all worlds.";
        else if (tab != tabAll) msg = "No presets in this category yet.";
        else if (bank == Bank::favorites) msg = "Star a preset and it waits for you here.";
        else if (bank == Bank::user) msg = "Sounds you save with Save appear here.";
        else msg = "No presets in this category yet.";
        g.setColour (wellDim());
        g.setFont (Fonts::ui (16.0f));
        g.drawText (msg, listArea().withHeight (juce::jmin (listArea().getHeight(), 120)), juce::Justification::centred, true);
    }
}
} // namespace planets
