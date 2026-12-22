#include "Presets.h"
#include "../planets/PlanetCatalog.h"
#include <map>
#include <set>

namespace planets
{
using namespace juce;

File PresetLibrary::packFolder()
{
   #if defined (PLANETS_OFFLINE_TOOL)
    if (const auto test = SystemStats::getEnvironmentVariable ("PLANETS_PACKS", {}); test.isNotEmpty()) return File (test);
   #endif
    return userFolder().getSiblingFile ("Packs");
}

static constexpr int maxSounds = 2048;
static constexpr int maxPackBytes = 32 * 1024 * 1024;

String SoundPack::labelFor (const String& packName)
{
    const bool numbered = packName.length() > 3 && packName[0] == '0' && CharacterFunctions::isDigit (packName[1]) && packName[2] == ' ';
    return numbered ? packName.substring (3).trim() : packName;
}

static std::shared_ptr<const SoundPack> readPack (const File& file)
{
    auto pack = std::make_shared<SoundPack>();
    pack->name = file.getFileNameWithoutExtension();
    pack->file = file;
    pack->bytes = file.getSize();
    pack->stamp = file.getLastModificationTime().toMilliseconds();
    if (pack->bytes > maxPackBytes) return pack;
    const auto text = file.loadFileAsString();
    if (text.containsIgnoreCase ("<!DOCTYPE")) return pack;
    const auto xml = parseXML (text);
    if (! xml || ! xml->hasTagName ("PLANETSPACK") || xml->getStringAttribute ("version") != "1"
        || xml->getNumChildElements() > maxSounds) return pack;
    std::set<String> slots;
    for (auto* item : xml->getChildWithTagNameIterator ("PLANETSPRESET"))
    {
        if (! item->getChildByName ("PARAMS")) continue;
        auto p = Preset::fromTree (ValueTree::fromXml (*item));
        p.slot = item->getStringAttribute ("slot");
        p.pack = pack->name;
        p.planet = jlimit (0, kNumPlanets - 1, p.planet);
        p.file = file;
        if (p.name.trim().isEmpty() || p.slot.isEmpty() || ! slots.insert (p.slot).second) continue;
        pack->sounds.push_back (std::move (p));
    }
    return pack;
}

SoundPacks PresetLibrary::packs (const File& folder)
{
    static std::map<String, std::shared_ptr<const SoundPack>> known;
    auto files = folder.findChildFiles (File::findFiles, false, "*.planetspack");
    files.sort();
    SoundPacks found;
    for (auto& file : files)
    {
        auto& pack = known[file.getFullPathName()];
        if (pack == nullptr || pack->bytes != file.getSize() || pack->stamp != file.getLastModificationTime().toMilliseconds())
            pack = readPack (file);
        if (! pack->sounds.empty()) found.push_back (pack);
    }
    return found;
}

std::vector<Preset> PresetLibrary::loadPacks (const File& folder)
{
    std::vector<Preset> sounds;
    for (auto& pack : packs (folder))
        sounds.insert (sounds.end(), pack->sounds.begin(), pack->sounds.end());
    return sounds;
}

Result PresetLibrary::createPack (const File& folder, const String& name,
                                  const std::vector<const Preset*>& sounds)
{
    auto clean = name.trim();
    if (clean.isEmpty() || clean != File::createLegalFileName (clean) || clean.startsWithChar ('.'))
        return Result::fail ("Choose a valid pack name");
    if (sounds.empty() || sounds.size() > maxSounds)
        return Result::fail ("Select 1 to 2048 presets");
    if (! folder.createDirectory()) return Result::fail ("Cannot open Packs folder");
    auto target = folder.getChildFile (clean + ".planetspack");
    if (target.exists()) return Result::fail ("Pack already exists");
    XmlElement root ("PLANETSPACK");
    root.setAttribute ("version", 1);
    int i = 0;
    for (auto* p : sounds)
    {
        auto item = p->toTree().createXml();
        item->setAttribute ("slot", ++i);
        root.addChildElement (item.release());
    }
    TemporaryFile temp (target);
    if (! root.writeTo (temp.getFile()) || temp.getFile().getSize() > maxPackBytes
        || target.exists() || ! temp.overwriteTargetFileWithTemporary())
        return Result::fail ("Could not write pack (32 MB limit)");
    return Result::ok();
}
} // namespace planets
