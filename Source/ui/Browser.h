#pragma once

#include "Widgets.h"
#include "../presets/Presets.h"
#include "../presets/Favorites.h"
#include "../planets/PlanetRenderer.h"

class PlanetsProcessor;

namespace planets
{
/**
    Factory and user preset browser, shown over the synth.

    The top row picks a bank: every sound, the Planets factory sounds, one of the installed packs, the
    favorites or the user's own presets. Tabs filter the bank by category, the search box and the world
    menu narrow the list further. One click loads a preset; resting the mouse on a row for a moment plays
    a short preview of it through the plugin's output. Stars mark favorites, which are shared by every
    instance and kept next to the user preset folder.
*/
/** Frees the browser's planet thumbnails (the last editor closing). */
void releaseBrowserCaches();

class PresetBrowser : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    explicit PresetBrowser (PlanetsProcessor& p);
    ~PresetBrowser() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Re-reads the user folder and the favorites file and rebuilds the list. */
    void reload();
    /** Hover audition, thumbnails and status; runs from an internal timer while visible and from the
        editor's tick (so offline screenshots see a finished browser). */
    void refresh();

    std::function<void (const Preset&, int factoryIndex)> onLoad;
    std::function<void()> onClose;

    enum class Bank { all, planets, pack, favorites, user };
    /** Shows one bank; a pack is chosen by its file name. */
    void setBank (Bank, const juce::String& packName = {});
    Bank getBank() const noexcept { return bank; }
    /** Loads the sound before (-1) or after (+1) the current one, in the list that contains it. */
    void step (int delta);

    /** All and the eight categories. */
    enum { tabAll = 0, kNumTabs = 9 };
    void setTab (int t);
    int getTab() const noexcept { return tab; }
    int numShown() const noexcept { return (int) shown.size(); }

private:
    class Row;
    class TabBar;
    friend class Row;
    friend class TabBar;

    struct Entry { const Preset* p = nullptr; int factoryIndex = -1; juce::String key; };

    // ListBoxModel
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int row, bool selected, juce::Component* existing) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void returnKeyPressed (int lastRowSelected) override;
    void listWasScrolled() override;
    void timerCallback() override { refresh(); }

    const Entry* entry (int row) const;
    void filter();
    void rebuildBanks();
    void layoutBanks();
    void showMorePacks();
    int currentRow() const;
    void showBankOfCurrent();
    bool canMakePack() const noexcept { return bank == Bank::favorites || bank == Bank::user; }
    bool matches (const Preset& p, const juce::StringArray& words, int world) const;
    juce::String tabName (int t) const;
    bool isCurrent (const Entry& e) const;
    bool isFavorite (int row) const;
    void selectCurrent();
    void load (int row);
    void hover (int row);
    void toggleFavorite (int row);
    void showRowMenu (int row);
    void beginRename (int row);
    void commitRename();
    void cancelRename();
    void askDelete (int row);
    void confirmDelete (int row);
    void showSaveRow (bool show);
    void confirmSave();
    void updateCollectionBar();
    void createPack();
    void setStatus (const juce::String& s);
    void stopPreview();
    void repaintRow (int row);
    juce::Rectangle<int> listArea() const;
    const Entry* lensEntry() const;
    juce::Rectangle<float> lensCircle() const;
    void paintLens (juce::Graphics&);

    PlanetsProcessor& proc;
    juce::SharedResourcePointer<FavoritesStore> favorites;
    std::unique_ptr<TabBar> tabBar;
    juce::ListBox list { "presets", this };
    juce::TextEditor search, renameBox, saveName;
    juce::ComboBox worldBox, saveCategory, sortBox;
    juce::TextButton createBtn { "Create pack" };
    juce::TextEditor packName;
    juce::ToggleButton previewBtn { "Preview" };
    juce::Slider previewGain;
    juce::TextButton saveBtn { "Save" }, folderBtn { "Open folder" }, closeBtn { "Close" },
                     saveOk { "Save" }, saveCancel { "Cancel" };

    /** One entry of the bank row. */
    struct BankButton
    {
        Bank bank = Bank::all;
        juce::String pack, label;
        int count = 0;
        std::unique_ptr<juce::TextButton> button;
    };
    std::vector<BankButton> banks;
    juce::TextButton morePacks { "More" };
    juce::Rectangle<int> bankArea;
    Bank bank = Bank::planets;
    juce::String bankPack;

    std::vector<Preset> user;
    SoundPacks packs;
    std::vector<Entry> shown;
    std::array<int, kNumTabs> counts {};
    int tab = tabAll;
    int hoverRow = -1, playingRow = -1, renameRow = -1, deleteRow = -1;
    double hoverSince = 0.0, leftAt = 0.0, statusAt = 0.0;
    bool auditioned = false, fetched = false, neighboursFetched = false, wasSounding = false;
    bool saving = false, replacePending = false, ignoreSelection = false, gainDirty = false;
    double lastDiskCheck = 0.0;
    juce::String status, renameKey;
    int seenFavVersion = -1;
    juce::Rectangle<int> wellArea, lensArea;
    PlanetRenderer lensPlanet;
    const Entry* lensShown = nullptr;
    double lensEpoch = 0.0;
};
} // namespace planets
