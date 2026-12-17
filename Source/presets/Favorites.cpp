#include "Favorites.h"
#include "Presets.h"

namespace planets
{
FavoritesStore::FavoritesStore()
{
    file = defaultFile();
    load();
}

juce::File FavoritesStore::defaultFile()
{
    return PresetLibrary::userFolder().getParentDirectory().getChildFile ("Favorites.xml");
}

void FavoritesStore::setFile (const juce::File& f)
{
    file = f;
    load();
}

bool FavoritesStore::isFavorite (const juce::String& key) const
{
    return keys.count (key) > 0;
}

void FavoritesStore::setFavorite (const juce::String& key, bool on)
{
    syncFromDisk();
    const bool has = isFavorite (key);
    if (has == on || key.isEmpty()) return;
    if (on) keys.insert (key);
    else keys.erase (key);
    save();
}

void FavoritesStore::rename (const juce::String& oldKey, const juce::String& newKey)
{
    syncFromDisk();
    if (oldKey == newKey || ! isFavorite (oldKey)) return;
    keys.erase (oldKey);
    keys.insert (newKey);
    save();
}

void FavoritesStore::setPreviewEnabled (bool on)
{
    if (preview == on) return;
    syncFromDisk();
    preview = on;
    save();
}

void FavoritesStore::setPreviewGainDb (float db)
{
    db = juce::jlimit (-36.0f, 0.0f, db);
    if (std::abs (previewDb - db) < 0.01f) return;
    syncFromDisk();
    previewDb = db;
    save();
}

void FavoritesStore::syncFromDisk()
{
    if (file.existsAsFile() && file.getLastModificationTime() != stamp)
        load();
}

void FavoritesStore::load()
{
    keys.clear();
    if (auto xml = juce::XmlDocument::parse (file))
    {
        if (xml->hasTagName ("PLANETSFAVORITES"))
        {
            preview = xml->getBoolAttribute ("preview", true);
            previewDb = juce::jlimit (-36.0f, 0.0f, (float) xml->getDoubleAttribute ("previewGain", -6.0));
            for (auto* e : xml->getChildWithTagNameIterator ("FAV"))
            {
                const auto k = e->getStringAttribute ("key");
                if (k.isNotEmpty()) keys.insert (k);
            }
        }
    }
    stamp = file.existsAsFile() ? file.getLastModificationTime() : juce::Time();
    ++changeCount;
}

void FavoritesStore::save()
{
    juce::XmlElement xml ("PLANETSFAVORITES");
    xml.setAttribute ("preview", preview);
    xml.setAttribute ("previewGain", (double) previewDb);
    for (auto& k : keys)
        xml.createNewChildElement ("FAV")->setAttribute ("key", k);
    file.getParentDirectory().createDirectory();
    if (xml.writeTo (file))
        stamp = file.getLastModificationTime();
    ++changeCount;
}

} // namespace planets
