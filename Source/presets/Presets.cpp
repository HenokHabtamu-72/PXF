#include "Presets.h"
#include "../engine/SynthEngine.h"

namespace planets
{
const juce::StringArray& PresetLibrary::categories()
{
    static const juce::StringArray c { "Arps", "Basses", "Synths", "Keys", "Plucks", "Leads", "FX", "Textures" };
    return c;
}

juce::ValueTree Preset::toTree() const
{
    juce::ValueTree t ("PLANETSPRESET");
    for (int i = 0; i < 8; ++i)
        if (tablePaths[(size_t) i].isNotEmpty())
            t.setProperty ("table" + juce::String (i), tablePaths[(size_t) i], nullptr);
    for (int i = 0; i < kNumOsc; ++i)
        if (samplePaths[(size_t) i].isNotEmpty())
            t.setProperty ("sample" + juce::String (i), samplePaths[(size_t) i], nullptr);
    t.setProperty ("name", name, nullptr);
    t.setProperty ("category", category, nullptr);
    t.setProperty ("description", description, nullptr);
    t.setProperty ("planet", planet, nullptr);
    t.setProperty ("fxorder", fxOrder, nullptr);
    if (motion.containsNonWhitespaceChars()) t.setProperty ("motion", motion, nullptr);

    juce::ValueTree params ("PARAMS");
    for (auto& v : values)
    {
        juce::ValueTree p ("P");
        p.setProperty ("id", v.first, nullptr);
        p.setProperty ("v", v.second, nullptr);
        params.appendChild (p, nullptr);
    }
    t.appendChild (params, nullptr);

    juce::ValueTree mods ("MODS");
    for (auto& m : this->mods)
    {
        juce::ValueTree s ("M");
        s.setProperty ("src", m.src, nullptr);
        s.setProperty ("dest", m.dest, nullptr);
        s.setProperty ("amt", m.amount, nullptr);
        s.setProperty ("bi", m.bipolar, nullptr);
        s.setProperty ("aux", m.aux, nullptr);
        s.setProperty ("curve", m.curve, nullptr);
        mods.appendChild (s, nullptr);
    }
    t.appendChild (mods, nullptr);

    juce::ValueTree lfos ("LFOS");
    for (int i = 0; i < kNumLfos; ++i)
    {
        juce::ValueTree l ("LFO");
        juce::String s;
        for (auto& p : lfo[(size_t) i])
            s << juce::String (p.x, 4) << "," << juce::String (p.y, 4) << "," << juce::String (p.curve, 3) << ";";
        l.setProperty ("pts", s, nullptr);
        lfos.appendChild (l, nullptr);
    }
    t.appendChild (lfos, nullptr);

    juce::ValueTree macros ("MACROS");
    for (int i = 0; i < kNumMacros; ++i)
        macros.setProperty ("m" + juce::String (i + 1), macroNames[(size_t) i], nullptr);
    t.appendChild (macros, nullptr);
    return t;
}

// Packs keep their own tables and samples next to them, so their paths are written relative to the pack folder.
static juce::String contentPath (const juce::var& v)
{
    const auto path = v.toString();
    if (path.isEmpty() || juce::File::isAbsolutePath (path)) return path;
    const auto folder = PresetLibrary::packFolder();
    const auto file = folder.getChildFile (path);
    return file.isAChildOf (folder) ? file.getFullPathName() : juce::String();
}

Preset Preset::fromTree (const juce::ValueTree& t)
{
    Preset p;
    p.factory = false;
    p.name = t.getProperty ("name", "Untitled").toString();
    p.category = PresetLibrary::normaliseCategory (t.getProperty ("category", "Synths").toString());
    p.description = t.getProperty ("description").toString();
    p.planet = juce::jlimit (0, 64, (int) t.getProperty ("planet", 0));
    p.fxOrder = t.getProperty ("fxorder").toString();
    for (int i = 0; i < 8; ++i) p.tablePaths[(size_t) i] = contentPath (t.getProperty ("table" + juce::String (i)));
    for (int i = 0; i < kNumOsc; ++i) p.samplePaths[(size_t) i] = contentPath (t.getProperty ("sample" + juce::String (i)));
    p.motion = t.getProperty ("motion").toString();

    for (auto v : t.getChildWithName ("PARAMS"))
        p.values.emplace_back (v.getProperty ("id").toString(), (float) v.getProperty ("v", 0.0f));

    for (auto m : t.getChildWithName ("MODS"))
    {
        PresetMod pm;
        pm.src = (int) m.getProperty ("src", 0);
        pm.dest = m.getProperty ("dest").toString();
        pm.amount = (float) m.getProperty ("amt", 0.0f);
        pm.bipolar = (bool) m.getProperty ("bi", false);
        pm.aux = (int) m.getProperty ("aux", 0);
        pm.curve = (float) m.getProperty ("curve", 0.0f);
        p.mods.push_back (pm);
    }

    auto lfos = t.getChildWithName ("LFOS");
    for (int i = 0; i < kNumLfos && i < lfos.getNumChildren(); ++i)
    {
        for (auto& tok : juce::StringArray::fromTokens (lfos.getChild (i).getProperty ("pts").toString(), ";", ""))
        {
            auto v = juce::StringArray::fromTokens (tok, ",", "");
            if (v.size() >= 2)
                p.lfo[(size_t) i].push_back ({ clamp01 (v[0].getFloatValue()), clamp01 (v[1].getFloatValue()),
                                              v.size() > 2 ? clampf (v[2].getFloatValue(), -1.0f, 1.0f) : 0.0f });
        }
    }

    auto macros = t.getChildWithName ("MACROS");
    for (int i = 0; i < kNumMacros; ++i)
        p.macroNames[(size_t) i] = macros.getProperty ("m" + juce::String (i + 1)).toString();
    return p;
}

juce::File PresetLibrary::userFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Planets").getChildFile ("Presets");
}

std::vector<Preset> PresetLibrary::loadUserPresets()
{
    std::vector<Preset> out;
    const auto dir = userFolder();
    if (! dir.isDirectory()) return out;
    for (const auto& entry : juce::RangedDirectoryIterator (dir, true, "*.planet", juce::File::findFiles))
    {
        if (auto xml = juce::XmlDocument::parse (entry.getFile()))
        {
            auto t = juce::ValueTree::fromXml (*xml);
            if (t.hasType ("PLANETSPRESET"))
            {
                auto p = Preset::fromTree (t);
                p.file = entry.getFile();
                out.push_back (std::move (p));
            }
        }
    }
    std::sort (out.begin(), out.end(), [] (const Preset& a, const Preset& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return out;
}

juce::File PresetLibrary::userPresetFile (const juce::String& name)
{
    auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty()) safe = "Untitled";
    return userFolder().getChildFile (safe + ".planet");
}

bool PresetLibrary::saveUserPreset (const Preset& p, juce::String& error)
{
    const auto dir = userFolder();
    if (! dir.isDirectory() && ! dir.createDirectory())
    {
        error = "Could not create " + dir.getFullPathName();
        return false;
    }
    const auto file = userPresetFile (p.name);
    if (auto xml = p.toTree().createXml())
    {
        if (xml->writeTo (file))
            return true;
    }
    error = "Could not write " + file.getFullPathName();
    return false;
}

bool PresetLibrary::renameUserPreset (Preset& p, const juce::String& newName, juce::String& error)
{
    const auto name = newName.trim();
    if (name.isEmpty()) { error = "Type a name"; return false; }
    if (! p.editable() || ! p.file.existsAsFile()) { error = "Only your own presets can be renamed"; return false; }

    const auto target = p.file.getParentDirectory().getChildFile (userPresetFile (name).getFileName());
    if (target != p.file && target.exists()) { error = "A preset called \"" + name + "\" already exists"; return false; }

    Preset renamed = p;
    renamed.name = name;
    auto xml = renamed.toTree().createXml();
    if (xml == nullptr || ! xml->writeTo (target)) { error = "Could not write " + target.getFullPathName(); return false; }
    if (target != p.file) p.file.deleteFile();
    p.name = name;
    p.file = target;
    return true;
}

bool PresetLibrary::deleteUserPreset (const Preset& p)
{
    if (! p.editable() || ! p.file.existsAsFile()) return false;
    return p.file.moveToTrash() || p.file.deleteFile();
}

juce::String PresetLibrary::normaliseCategory (const juce::String& category)
{
    const auto c = category.trim();
    for (auto& k : categories())
        if (c.equalsIgnoreCase (k)) return k;

    struct Alias { const char* from; const char* to; };
    static const Alias aliases[] = {
        { "arp", "Arps" }, { "sequence", "Arps" }, { "seq", "Arps" },
        { "bass", "Basses" }, { "sub", "Basses" },
        { "synth", "Synths" }, { "pad", "Synths" }, { "pads", "Synths" }, { "chord", "Synths" }, { "chords", "Synths" },
        { "brass", "Synths" }, { "strings", "Synths" }, { "vocal", "Synths" }, { "vox", "Synths" },
        { "key", "Keys" }, { "bell", "Keys" }, { "bells", "Keys" }, { "organ", "Keys" }, { "piano", "Keys" }, { "mallet", "Keys" },
        { "pluck", "Plucks" },
        { "lead", "Leads" },
        { "fxs", "FX" }, { "sfx", "FX" }, { "drum", "FX" }, { "drums", "FX" }, { "perc", "FX" }, { "hit", "FX" },
        { "texture", "Textures" }, { "drone", "Textures" }, { "drones", "Textures" }, { "atmos", "Textures" },
        { "atmosphere", "Textures" }, { "ambient", "Textures" },
    };
    for (auto& a : aliases)
        if (c.equalsIgnoreCase (a.from)) return a.to;
    return "Synths";
}

juce::String PresetLibrary::keyFor (const Preset& p)
{
    if (p.pack.isNotEmpty()) return "pack:" + p.pack + ":" + p.slot;
    if (p.factory) return "factory:" + p.name;
    if (p.file != juce::File())
    {
        const auto rel = p.file.getRelativePathFrom (userFolder()).replaceCharacter ('\\', '/');
        return "user:" + rel;
    }
    return "user:" + p.name;
}

// ------------------------------------------------------------------------------------------
std::vector<float> resolvePresetValues (const Preset& p)
{
    const auto& reg = ParamRegistry::get();
    std::vector<float> target ((size_t) reg.size());
    for (int i = 0; i < reg.size(); ++i) target[(size_t) i] = reg.def (i).defV;
    for (auto& v : p.values)
    {
        const int idx = reg.find (v.first);
        if (idx >= 0) target[(size_t) idx] = v.second;
    }
    return target;
}

void applyPresetEngineState (const Preset& p, SynthEngine& engine)
{
    const auto& reg = ParamRegistry::get();
    engine.matrix.clear();
    int slot = 0;
    for (auto& m : p.mods)
    {
        const int d = reg.find (m.dest);
        if (d < 0 || ! reg.def (d).modulatable || slot >= kNumSlots) continue;
        ModSlot s;
        s.src = m.src; s.dest = d; s.amount = m.amount; s.bipolar = m.bipolar; s.aux = m.aux; s.curve = m.curve;
        engine.matrix.set (slot++, s);
    }

    for (int l = 0; l < kNumLfos; ++l)
        engine.lfoShapes.setPoints (l, p.lfo[(size_t) l].empty() ? LfoShapes::library (0) : p.lfo[(size_t) l]);

    if (p.fxOrder.isNotEmpty()) engine.fx.orderFromString (p.fxOrder);
    else engine.fx.setOrder (FxChain::defaultOrder());
    engine.modx.motion.fromString (p.motion);
}

} // namespace planets
