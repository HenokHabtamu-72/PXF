#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace planets;

PlanetsProcessor::PlanetsProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PLANETS", ParamRegistry::get().createLayout())
{
    engine.bindParameters (apvts);
    for (int i = 0; i < kNumMacros; ++i) macroNames[(size_t) i] = "Macro " + juce::String (i + 1);

    const auto& f = PresetLibrary::factory();
    if (! f.empty())
    {
        applyPreset (f.front());
        currentFactoryIndex = 0;
    }
}

bool PlanetsProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void PlanetsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    preview.prepare (sampleRate, samplesPerBlock);
    keyboardState.reset();
}

void PlanetsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    if (const int b = uiBend.exchange (-1); b >= 0)
        midi.addEvent (juce::MidiMessage::pitchWheel (1, b), 0);
    if (const int w = uiModWheel.exchange (-1); w >= 0)
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, w), 0);
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    HostInfo h;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) h.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) h.ppq = *ppq;
            h.playing = pos->getIsPlaying();
        }
    }
    if (h.bpm < 1.0) h.bpm = 120.0;
    if (! h.playing)
    {
        h.ppq = internalPpq;
        internalPpq += (double) buffer.getNumSamples() / std::max (1.0, getSampleRate()) * h.bpm / 60.0;
    }
    else
        internalPpq = h.ppq;

    engine.process (buffer, midi, h);
    preview.process (buffer);
}

juce::AudioProcessorEditor* PlanetsProcessor::createEditor()
{
    return new PlanetsEditor (*this);
}

// ------------------------------------------------------------------------------------------
juce::String PlanetsProcessor::getMacroName (int i) const
{
    const juce::ScopedLock sl (nameLock);
    return macroNames[(size_t) juce::jlimit (0, kNumMacros - 1, i)];
}

void PlanetsProcessor::setMacroName (int i, const juce::String& n)
{
    const juce::ScopedLock sl (nameLock);
    macroNames[(size_t) juce::jlimit (0, kNumMacros - 1, i)] = n;
}

juce::ValueTree PlanetsProcessor::extraState() const
{
    juce::ValueTree x ("EXTRA");
    x.appendChild (engine.matrix.toTree(), nullptr);
    x.appendChild (engine.lfoShapes.toTree(), nullptr);
    juce::ValueTree m ("MACRONAMES");
    for (int i = 0; i < kNumMacros; ++i) m.setProperty ("m" + juce::String (i + 1), getMacroName (i), nullptr);
    x.appendChild (m, nullptr);
    x.appendChild (lab.toTree(), nullptr);
    x.setProperty ("fxorder", engine.fx.orderToString(), nullptr);
    x.setProperty ("motion", engine.modx.motion.toString(), nullptr);
    if (currentPackKey.isNotEmpty()) x.setProperty ("packKey", currentPackKey, nullptr);
    x.setProperty ("preset", currentPresetName, nullptr);
    x.setProperty ("category", currentPresetCategory, nullptr);
    x.setProperty ("factoryIndex", currentFactoryIndex, nullptr);
    x.setProperty ("planet", planetIndex.load(), nullptr);
    x.setProperty ("theme", themeIndex.load(), nullptr);
    x.setProperty ("scale", uiScale, nullptr);
    x.setProperty ("tab", lastTab, nullptr);
    x.setProperty ("cosmos", cosmosView, nullptr);
    for (int i = 0; i < 8; ++i)
        x.setProperty ("table" + juce::String (i), engine.imports.pathFor (i), nullptr);
    for (int o = 0; o < kNumOsc; ++o)
        x.setProperty ("sample" + juce::String (o), engine.getUserSamplePath (o), nullptr);
    return x;
}

void PlanetsProcessor::loadExtraState (const juce::ValueTree& x)
{
    if (! x.isValid()) return;
    engine.matrix.fromTree (x.getChildWithName ("MATRIX"));
    engine.lfoShapes.fromTree (x.getChildWithName ("LFOS"));
    auto m = x.getChildWithName ("MACRONAMES");
    for (int i = 0; i < kNumMacros; ++i)
        setMacroName (i, m.getProperty ("m" + juce::String (i + 1), "Macro " + juce::String (i + 1)).toString());
    lab.fromTree (x.getChildWithName ("LAB"));
    engine.fx.orderFromString (x.getProperty ("fxorder").toString());
    engine.modx.motion.fromString (x.getProperty ("motion").toString());
    currentPresetName = x.getProperty ("preset", "Init").toString();
    currentPresetCategory = PresetLibrary::normaliseCategory (x.getProperty ("category", "Synths").toString());
    currentFactoryIndex = (int) x.getProperty ("factoryIndex", -1);
    planetIndex.store ((int) x.getProperty ("planet", 2));
    themeIndex.store ((int) x.getProperty ("theme", 0));
    uiScale = (float) x.getProperty ("scale", 0.0f);
    lastTab = (int) x.getProperty ("tab", 0);
    cosmosView = (bool) x.getProperty ("cosmos", true);
    for (int i = 0; i < 8; ++i)
        engine.imports.load (i, x.getProperty ("table" + juce::String (i)).toString(), true);
    for (int o = 0; o < kNumOsc; ++o)
    {
        const juce::String path = x.getProperty ("sample" + juce::String (o)).toString();
        if (path.isNotEmpty())
        {
            juce::String err;
            if (auto s = GrainSourceBank::loadFile (juce::File (path), err))
                engine.setUserSample (o, std::move (s), path);
        }
    }
}

void PlanetsProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    auto old = state.getChildWithName ("EXTRA");
    if (old.isValid()) state.removeChild (old, nullptr);
    state.appendChild (extraState(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PlanetsProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (apvts.state.getType())) return;
    auto extra = tree.getChildWithName ("EXTRA").createCopy();
    auto params = tree.createCopy();
    auto ex = params.getChildWithName ("EXTRA");
    if (ex.isValid()) params.removeChild (ex, nullptr);
    apvts.replaceState (params);
    loadExtraState (extra);
    currentPackKey = extra["packKey"].toString();
    engine.ensureResources();
    presetVersion.fetch_add (1);
}

// ------------------------------------------------------------------------------------------
void PlanetsProcessor::applyPreset (const Preset& p)
{
    const auto& reg = ParamRegistry::get();
    currentPackKey = p.pack.isEmpty() ? juce::String() : PresetLibrary::keyFor (p);
    const auto target = resolvePresetValues (p);
    for (int i = 0; i < reg.size(); ++i)
    {
        if (auto* prm = apvts.getParameter (reg.def (i).id))
        {
            const float norm = prm->convertTo0to1 (target[(size_t) i]);
            if (std::abs (prm->getValue() - norm) > 1.0e-6f)
                prm->setValueNotifyingHost (norm);
        }
    }

    for (int i = 0; i < 8; ++i)
        if (p.tablePaths[(size_t) i].isNotEmpty()) engine.imports.load (i, p.tablePaths[(size_t) i], true);
    for (int o = 0; o < kNumOsc; ++o)
    {
        const auto& path = p.samplePaths[(size_t) o];
        if (path.isEmpty() || path == engine.getUserSamplePath (o)) continue;
        juce::String error;
        if (auto s = GrainSourceBank::loadFile (juce::File (path), error)) engine.setUserSample (o, std::move (s), path);
    }
    applyPresetEngineState (p, engine);

    for (int i = 0; i < kNumMacros; ++i)
        setMacroName (i, p.macroNames[(size_t) i].isNotEmpty() ? p.macroNames[(size_t) i] : "Macro " + juce::String (i + 1));

    currentPresetName = p.name;
    currentPresetCategory = p.category;
    planetIndex.store (p.planet);
    engine.ensureResources();
    presetVersion.fetch_add (1);
}

Preset PlanetsProcessor::captureState (const juce::String& name, const juce::String& category) const
{
    const auto& reg = ParamRegistry::get();
    Preset p;
    p.factory = false;
    p.name = name;
    p.category = category;
    p.planet = planetIndex.load();
    for (int i = 0; i < 8; ++i) p.tablePaths[(size_t) i] = engine.imports.pathFor (i);
    for (int o = 0; o < kNumOsc; ++o) p.samplePaths[(size_t) o] = engine.getUserSamplePath (o);
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (auto* prm = apvts.getParameter (d.id))
        {
            const float v = prm->convertFrom0to1 (prm->getValue());
            if (std::abs (v - d.defV) > 1.0e-5f * std::max (1.0f, std::abs (d.maxV - d.minV)))
                p.values.emplace_back (d.id, v);
        }
    }
    for (int i = 0; i < kNumSlots; ++i)
    {
        if (! engine.matrix.isUsed (i)) continue;
        const auto s = engine.matrix.get (i);
        PresetMod m;
        m.src = s.src; m.dest = reg.def (s.dest).id; m.amount = s.amount; m.bipolar = s.bipolar; m.aux = s.aux; m.curve = s.curve;
        p.mods.push_back (m);
    }
    for (int l = 0; l < kNumLfos; ++l) p.lfo[(size_t) l] = engine.lfoShapes.getPoints (l);
    for (int i = 0; i < kNumMacros; ++i) p.macroNames[(size_t) i] = getMacroName (i);
    p.fxOrder = engine.fx.orderToString();
    p.motion = engine.modx.motion.toString();
    return p;
}

void PlanetsProcessor::initSound()
{
    Preset p;
    p.name = "Init";
    p.category = "Synths";
    p.planet = planetIndex.load();
    for (int i = 0; i < 8; ++i) p.tablePaths[(size_t) i] = engine.imports.pathFor (i);
    applyPreset (p);
    currentFactoryIndex = -1;
}

// ------------------------------------------------------------------------------------------
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PlanetsProcessor();
}
