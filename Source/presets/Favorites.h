#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <set>

namespace planets
{
/**
    The user's starred presets and preset-browser settings, shared by every plugin instance in the
    process and saved to Favorites.xml next to the user preset folder. Changes made by another
    process (a second DAW) are picked up when the file's time stamp changes.

    Message thread only. Use through juce::SharedResourcePointer<FavoritesStore>.
*/
class FavoritesStore
{
public:
    FavoritesStore();

    /** Default location: <Documents>/Planets/Favorites.xml */
    static juce::File defaultFile();

    /** Points the store at another file (tests) and loads it. */
    void setFile (const juce::File& f);
    juce::File getFile() const { return file; }

    bool isFavorite (const juce::String& key) const;
    void setFavorite (const juce::String& key, bool on);
    void toggle (const juce::String& key) { setFavorite (key, ! isFavorite (key)); }
    /** A preset was renamed: move its star. */
    void rename (const juce::String& oldKey, const juce::String& newKey);
    int numFavorites() const noexcept { return (int) keys.size(); }

    bool previewEnabled() const noexcept { return preview; }
    void setPreviewEnabled (bool on);
    float previewGainDb() const noexcept { return previewDb; }
    void setPreviewGainDb (float db);

    /** Reloads if the file changed on disk since it was last read or written. */
    void syncFromDisk();
    /** Bumped on every change, so open browsers know when to repaint. */
    int version() const noexcept { return changeCount; }

private:
    void load();
    void save();

    juce::File file;
    juce::Time stamp;
    std::set<juce::String> keys;
    bool preview = true;
    float previewDb = -6.0f;
    int changeCount = 0;
};

} // namespace planets
