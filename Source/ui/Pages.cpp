#include "Pages.h"
#include "../PluginProcessor.h"
#include "../engine/Wavetables.h"
#include "../engine/Granular.h"
#include "../engine/AudioImport.h"
#include "BodyView.h"
#include <map>

namespace planets
{
namespace
{
juce::String oscPrefix (int i) { return juce::String ("osc") + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + "_"; }

void setupCaption (juce::Label& l, juce::Component& parent, const juce::String& text)
{
    l.setText (sentenceCase (text), juce::dontSendNotification);
    l.setFont (Fonts::ui (13.0f));
    l.setJustificationType (juce::Justification::centredLeft);
    l.setInterceptsMouseClicks (false, false);
    parent.addAndMakeVisible (l);
}

/** Puts a caption above a combo inside cell. */
void placeCombo (juce::Component* combo, juce::Label* cap, juce::Rectangle<int> cell)
{
    auto c = cell.reduced (3, 0);
    if (cap != nullptr) cap->setBounds (c.getX(), c.getCentreY() - 23, c.getWidth(), 16);
    combo->setBounds (c.getX(), c.getCentreY() - 6, c.getWidth(), 22);
}

/** Lays mixed knobs/combos left to right; combos get 'comboW' width. */
void flowRow (juce::Rectangle<int> row, const juce::Array<juce::Component*>& comps, int knobW, int comboW)
{
    int x = row.getX();
    for (auto* c : comps)
    {
        if (c == nullptr || ! c->isVisible()) continue;
        const bool isKnob = dynamic_cast<Knob*> (c) != nullptr;
        const int w = isKnob ? knobW : comboW;
        if (isKnob) c->setBounds (x, row.getY(), w, row.getHeight());
        else c->setBounds (x + 3, row.getCentreY() - 11, w - 6, 22);
        x += w;
    }
}

void drawCaption (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& s, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (theme().dim);
    g.setFont (Fonts::ui (13.0f));
    g.drawText (sentenceCase (s), r, j, false);
}
} // namespace

// --------------------------------------------------------------------------------------------
void Page::refresh()
{
    for (auto* k : knobs)
        if (k->isShowing()) k->refreshMod();
}

Knob& Page::addKnob (juce::Component& parent, const juce::String& id, const juce::String& label)
{
    auto* k = new Knob (proc, id, label);
    owned.add (k);
    knobs.add (k);
    parent.addAndMakeVisible (k);
    return *k;
}

ChoiceBox& Page::addChoice (juce::Component& parent, const juce::String& id)
{
    auto* c = new ChoiceBox (proc, id);
    owned.add (c);
    parent.addAndMakeVisible (c);
    return *c;
}

Switch& Page::addSwitch (juce::Component& parent, const juce::String& id, const juce::String& caption)
{
    auto* s = new Switch (proc, id, caption);
    owned.add (s);
    parent.addAndMakeVisible (s);
    return *s;
}

float Page::value (const juce::String& id) const
{
    if (auto* v = proc.apvts.getRawParameterValue (id)) return v->load();
    return 0.0f;
}

// ============================================================================================
OscDisplay::OscDisplay (PlanetsProcessor& p, int osc) : proc (p), o (osc), pre (oscPrefix (osc))
{
    setInterceptsMouseClicks (false, false);
}

OscDisplay::~OscDisplay() { stopTimer(); endScan(); }

juce::Rectangle<float> OscDisplay::scanBounds() const
{
    return getLocalBounds().toFloat().removeFromBottom (74).withTrimmedLeft (75).reduced (0, 7);
}

bool OscDisplay::hitTest (int x, int y)
{
    if ((int) pv ("engine") == engWavetable)
        return y < getHeight() - 80 || scanBounds().contains ((float) x, (float) y);
    return juce::Component::hitTest (x, y);
}

void OscDisplay::endScan()
{
    if (scanning != nullptr) scanning->endChangeGesture();
    scanning = nullptr;
}

void OscDisplay::mouseDown (const juce::MouseEvent& e)
{
    if ((int) pv ("engine") != engWavetable || ! e.mods.isLeftButtonDown()) return;
    endScan();
    if (auto* param = proc.apvts.getParameter (pre + "pos"))
    {
        scanning = param;
        absoluteScan = scanBounds().contains (e.position);
        startPosition = scanning->getValue();
        scanning->beginChangeGesture();
        if (absoluteScan) mouseDrag (e);
    }
}

void OscDisplay::mouseDrag (const juce::MouseEvent& e)
{
    if (scanning == nullptr) return;
    if ((int) pv ("engine") != engWavetable) { endScan(); return; }
    const auto track = scanBounds().reduced (scanInset, 0);
    if (track.isEmpty()) return;
    const float value = absoluteScan ? (e.position.x - track.getX()) / track.getWidth()
        : startPosition + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 280.0f;
    scanning->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, value));
}

void OscDisplay::mouseUp (const juce::MouseEvent&)
{
    endScan();
    repaint();
}

void OscDisplay::visibilityChanged()
{
    if (! isShowing()) { dragName.clear(); endScan(); }
}

float OscDisplay::pv (const char* suffix) const
{
    if (auto* v = proc.apvts.getRawParameterValue (pre + suffix)) return v->load();
    return 0.0f;
}

bool OscDisplay::isInterestedInFileDrag (const juce::StringArray& files)
{
    const int mode = (int) pv ("engine");
    if (mode == engSample) return ! pendingGrain.valid() && AudioImport::acceptsSample (files);
    return (mode == engWavetable || mode == engSpectral || (mode == engGranular && ! pendingGrain.valid()))
           && AudioImport::acceptsDrop (files);
}

void OscDisplay::fileDragEnter (const juce::StringArray& files, int, int)
{
    if (! isInterestedInFileDrag (files)) return;
    dragName = juce::File (files[0]).getFileName();
    repaint();
}

void OscDisplay::fileDragExit (const juce::StringArray&)
{
    dragName.clear();
    repaint();
}

void OscDisplay::filesDropped (const juce::StringArray& files, int, int)
{
    fileDragExit (files);
    if (isVisible() && isInterestedInFileDrag (files)) importFile (juce::File (files[0]));
}

void OscDisplay::timerCallback()
{
    if (pendingGrain.wait_for (std::chrono::seconds (0)) != std::future_status::ready) return;
    stopTimer();
    auto loaded = pendingGrain.get();
    repaint();
    const int mode = (int) pv ("engine");
    if (proc.presetVersion.load() != loaded.presetVersion || (mode != engGranular && mode != engSample)) return;
    if (loaded.sample == nullptr)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Planets", loaded.error);
        return;
    }
    proc.engine.setUserSample (o, std::move (loaded.sample), loaded.file.getFullPathName());
    if (auto* param = proc.apvts.getParameter (pre + "gr_src"))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (0.0f);
        param->endChangeGesture();
    }
    cachedSrc = nullptr;
}

void OscDisplay::importFile (const juce::File& file)
{
    const int mode = (int) pv ("engine");
    if (mode == engGranular || mode == engSample)
    {
        if (pendingGrain.valid()) return;
        // Decode away from the host's UI and audio threads. Only the timer publishes the result.
        pendingGrain = std::async (std::launch::async, [file, version = proc.presetVersion.load()]
        {
            GrainLoad result { file, {}, {}, version };
            result.sample = GrainSourceBank::loadFile (file, result.error);
            return result;
        });
        startTimerHz (30);
        repaint();
        return;
    }
    if (mode != engWavetable && mode != engSpectral) return;
    const int first = WavetableBank::firstUser();
    int slot = (int) pv ("table") - first;
    if (slot < 0)
    {
        slot = 0;
        while (slot < 8 && proc.engine.imports.pathFor (slot).isNotEmpty()) ++slot;
        if (slot == 8)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Planets",
                "Select a User table to replace, then import the file again.");
            return;
        }
    }
    proc.engine.imports.load (slot, file.getFullPathName(), true);
    if (auto* param = proc.apvts.getParameter (pre + "table"))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) (first + slot)));
        param->endChangeGesture();
    }
    refresh();
}

void OscDisplay::refresh()
{
    static const char* keys[] = { "engine", "table", "pos", "an_shape", "an_pw", "fm_ratio", "fm_index", "fm_fb", "fm_wave",
                                  "gr_src", "gr_pos", "gr_size", "gr_spray", "gr_density", "gr_play",
                                  "smp_start", "smp_end", "smp_loop", "smp_lstart", "smp_lend", "add_partials", "add_tilt", "add_oddeven",
                                  "add_formant", "add_famt", "add_fwidth", "add_comb", "add_combf", "add_stretch", "add_shimmer",
                                  "sp_partials", "sp_stretch", "sp_shift", "sp_oddeven", "sp_tilt", "sp_formant",
                                  "sp_fshift", "sp_seed", "sp_arrange", "sp_arr_amt", "sp_morph", "sp_btable", "sp_bpos",
                                  "ch_system", "ch_order", "ch_ratio", "ch_couple", "ch_drive", "ch_noise", "ch_feedback", "ch_proj" };
    float h = 0.0f, k = 1.0f;
    for (auto* key : keys) { h += pv (key) * k; k += 1.37f; }
    static const char* modalKeys[] = { "md_material", "md_exciter", "md_morph", "md_stiff", "md_decay", "md_bright", "md_pos",
                                       "md_width", "md_modes", "md_couple", "md_body2", "md_hard" };
    for (auto* key : modalKeys) { h += pv (key) * k; k += 1.37f; }
    if (proc.engine.display.voices.load() > 0) h += proc.engine.display.wtPos[(size_t) o].load() * 101.0f;
    const int engine = (int) pv ("engine");
    if (revision != proc.engine.imports.version.load())
    {
        revision = proc.engine.imports.version.load();
        cachedTable = -1;
        repaint();
    }
    if (engine == engSpectral)
        h += proc.engine.lookup ((int) pv ("sp_btable")) ? 3000.0f : 0.0f;
    if (engine == engSpectral || engine == engWavetable || (engine == engFm && (int) pv ("fm_wave") == 4))
        h += proc.engine.lookup ((int) pv ("table")) != nullptr ? 5000.0f : 0.0f;
    if (engine == engGranular || engine == engSample)
    {
        const int s = (int) pv ("gr_src");
        h += (s == 0 ? proc.engine.getUserSample (o) : proc.engine.grains().get (s)) != nullptr ? 7000.0f : 0.0f;
    }
    if (h != lastHash) { lastHash = h; repaint(); }
}

void OscDisplay::paint (juce::Graphics& g)
{
    UserTables::Reader guard (proc.engine.imports);
    auto r = getLocalBounds().toFloat();
    if ((int) pv ("engine") == engWavetable) r.removeFromBottom (80.0f);
    drawWell (g, r.withTrimmedBottom (1.0f), 7.0f);
    g.setColour (wellGrid());
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / 8.0f), r.getY() + 6.0f, r.getBottom() - 6.0f);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 6.0f, r.getRight() - 6.0f);

    const int engine = (int) pv ("engine");
    if (dragName.isNotEmpty() || ((engine == engGranular || engine == engSample) && pendingGrain.valid()))
    {
        const bool dragging = dragName.isNotEmpty();
        g.setColour (theme().accent);
        if (dragging) g.drawRoundedRectangle (r.reduced (2), 6, 1.5f);
        g.setFont (Fonts::title (20));
        g.setColour (wellText());
        g.drawText (! dragging ? "Loading sample" : engine == engGranular ? "Drop to granulate" : engine == engSample ? "Drop to play" : "Drop to import",
                    r.translated (0, dragging ? -16.0f : 0.0f), juce::Justification::centred);
        g.setFont (Fonts::regular (16));
        g.setColour (wellDim());
        g.drawText (dragName, r.reduced (20,0).translated (0,18), juce::Justification::centred);
        return;
    }
    int slot = (int) pv ("table") - WavetableBank::firstUser();
    if ((engine == engWavetable || engine == engSpectral) && slot >= 0)
    {
        int status = proc.engine.imports.status[slot].load();
        if (status != 0 || ! proc.engine.imports.get (slot))
        {
            g.setColour (wellText());
            g.setFont (Fonts::ui (15));
            g.drawText (status > 0 ? "Analysing audio" : status < 0 ? "Cannot load audio. Drop another file here."
                                                                    : "Drop audio here or choose Import",
                        r, juce::Justification::centred);
            return;
        }
    }
    float pos = pv ("pos");
    if (scanning == nullptr && proc.engine.display.voices.load() > 0) pos = proc.engine.display.wtPos[(size_t) o].load();
    switch (engine)
    {
        case engWavetable: paintTable (g, r, (int) pv ("table"), pos); break;
        case engFm:
            if ((int) pv ("fm_wave") == 4) paintTable (g, r, (int) pv ("table"), pos);
            else paintCycle (g, r, engine);
            break;
        case engAdditive: paintAdditive (g, r); break;
        case engGranular:
        case engSample: paintGrains (g, r); break;
        case engSpectral:
        {
            OscBlock block;
            auto& c = block.spec;
            block.wt = proc.engine.lookup ((int) pv ("table"));
            c.target = proc.engine.lookup ((int) pv ("sp_btable"));
            c.count = (int) pv ("sp_partials"); c.tilt = pv ("sp_tilt"); c.odd = pv ("sp_oddeven");
            c.shift = pv ("sp_shift"); c.stretch = pv ("sp_stretch"); c.arrange = (int) pv ("sp_arrange");
            c.seed = (int) pv ("sp_seed");
            c.amount = pv ("sp_arr_amt"); c.morph = pv ("sp_morph"); c.posB = pv ("sp_bpos");
            c.lock = pv ("sp_formant"); c.formant = pv ("sp_fshift");
            float amps[64], hz[64];
            Spectral::partials (block, pos, 261.63f, 48000, 0, amps, hz);
            auto area = r.reduced (13, 14).withTrimmedTop (18);
            g.setColour (theme().accent2);
            for (int i = 0; i < c.count; ++i)
            {
                const float ht = clamp01 (1 + gainToDb (amps[i]) / 64) * area.getHeight();
                float step = area.getWidth() / 90;
                g.fillRoundedRectangle (area.getX() + step * hz[i] / 261.63f, area.getBottom() - ht, step * .7f, ht, 1);
            }
            g.setColour (wellText()); g.setFont (Fonts::mono (12));
            const auto title = [] (const Wavetable* t) { return t ? t->name : juce::String ("Empty"); };
            g.drawText ("A  " + title (block.wt) + "     /     B  " + title (c.target), getLocalBounds().reduced (12),
                        juce::Justification::topLeft, true);
            break;
        }
        case engChaos:
        {
            OscBlock block;
            block.engine = engChaos;
            block.pitch = 69;
            auto& c = block.spec;
            c.system = (int) pv ("ch_system");
            c.order = pv ("ch_order"); c.noise = pv ("ch_noise");
            c.couple = pv ("ch_couple"); c.ratio = pv ("ch_ratio");
            c.proj = pv ("ch_proj"); c.feedback = pv ("ch_feedback"); c.drive = pv ("ch_drive");
            SpectralOscState st;
            Spectral::noteOn (st, block);
            st.rng.seed (108);
            float wave[2048], scratch[2048] {};
            Spectral::render (st, block, 35200, 2048, nullptr, scratch, scratch, wave);
            juce::Path trace;
            auto box = r.reduced (16);
            for (int i = 256; i < 2048; ++i)
            {
                const float x = box.getCentreX() + box.getWidth() * 0.49f * fastTanh (wave[i] * 1.5f);
                const float y = box.getCentreY() - box.getHeight() * 0.49f * fastTanh (wave[i-20] * 1.5f);
                if (i == 256) trace.startNewSubPath (x, y); else trace.lineTo (x, y);
            }
            g.setColour (theme().accent2);
            g.strokePath (trace, juce::PathStrokeType (1.1f));
            g.setColour (wellText());
            g.setFont (Fonts::mono (12));
            g.drawText ("Phase portrait", getLocalBounds().reduced (12), juce::Justification::topLeft);
            break;
        }
        case engModal: paintModal (g, r); break;
        default: paintCycle (g, r, engine); break;
    }
}

void OscDisplay::paintTable (juce::Graphics& g, juce::Rectangle<float> r, int table, float pos)
{
    const auto& t = theme();
    const Wavetable* wt = proc.engine.lookup (table);
    const auto& names = WavetableBank::tableNames();
    const juce::String name = wt ? wt->name : names[juce::jlimit (0, names.size() - 1, table)];
    g.setFont (Fonts::ui (14.0f));
    g.setColour (wellText());
    if (table >= WavetableBank::firstUser())
        g.drawText (name, r.reduced (12, 8).removeFromTop (16), juce::Justification::topLeft, false);
    if (wt == nullptr)
    {
        g.setColour (wellDim());
        g.drawText ("Forming", r, juce::Justification::centred, false);
        return;
    }
    const int sz = Wavetable::sizeForLevel (4);
    if (table != cachedTable)
    {
        cachedTable = table;
        frames.clear();
        const int nF = wt->numFrames;
        const int show = nF > 1 ? juce::jlimit (20, 36, nF) : 1;
        for (int k = 0; k < show; ++k)
        {
            const float frame = show > 1 ? (float) k * (float) (nF - 1) / (float) (show - 1) : 0;
            const int f = (int) frame;
            const float* a = wt->frame (4, f);
            const float* b = wt->frame (4, juce::jmin (f + 1, nF - 1));
            auto& layer = frames.emplace_back ((size_t) sz);
            for (int j = 0; j < sz; ++j) layer[(size_t) j] = a[j] + (b[j] - a[j]) * (frame - (float) f);
        }
        cachedFrames = nF;
    }
    const float depthX = r.getWidth() * 0.22f, depthY = r.getHeight() * 0.39f;
    auto base = r.reduced (18.0f, 16.0f);
    base.removeFromRight (depthX);
    base.removeFromTop (depthY);
    const float amp = base.getHeight() * 0.42f;
    const int n = (int) frames.size();
    for (int k = n - 1; k >= 0; --k)
    {
        const float d = n > 1 ? (float) k / (float) (n - 1) : 0.0f;
        const float ox = base.getX() + d * depthX, oy = base.getCentreY() - d * depthY;
        juce::Path p;
        for (int i = 0; i <= sz; i += 2)
        {
            const float x = ox + (float) i / (float) sz * base.getWidth();
            const float y = oy - frames[(size_t) k][(size_t) juce::jmin (i, sz - 1)] * amp;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (t.accent2.withAlpha (0.17f + 0.26f * (1.0f - d)));
        g.strokePath (p, juce::PathStrokeType (1.05f));
        p.lineTo (ox + base.getWidth(), oy + amp);
        p.lineTo (ox, oy + amp);
        p.closeSubPath();
        g.setColour (t.bg.withAlpha (0.13f));
        g.fillPath (p);
    }
    // the frame being played, interpolated
    const float fpos = juce::jlimit (0.0f, 1.0f, pos) * (float) (cachedFrames - 1);
    const int f0 = (int) fpos;
    const int f1 = juce::jmin (cachedFrames - 1, f0 + 1);
    const float fr = fpos - (float) f0;
    const float* a = wt->frame (4, f0);
    const float* b = wt->frame (4, f1);
    const float d = juce::jlimit (0.0f, 1.0f, pos);
    const float ox = base.getX() + d * depthX, oy = base.getCentreY() - d * depthY;
    juce::Path cur, fill;
    for (int i = 0; i <= sz; ++i)
    {
        const int j = juce::jmin (i, sz - 1);
        const float x = ox + (float) i / (float) sz * base.getWidth();
        const float y = oy - (a[j] + (b[j] - a[j]) * fr) * amp;
        if (i == 0) { cur.startNewSubPath (x, y); fill.startNewSubPath (x, oy); fill.lineTo (x, y); }
        else { cur.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (ox + base.getWidth(), oy);
    fill.closeSubPath();
    g.setColour (t.accent2.withAlpha (0.10f));
    g.fillPath (fill);
    g.setColour (t.accent2);
    g.strokePath (cur, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setFont (Fonts::mono (14));
    g.setColour (wellText());
    g.drawText ("Frame " + juce::String (f0 + 1) + " / " + juce::String (cachedFrames), r.reduced (12, 8), juce::Justification::bottomRight, false);
    if ((int) pv ("engine") == engWavetable)
    {
        const auto strip = scanBounds();
        drawWell (g, strip, 5);
        const auto track = strip.reduced (12, 0);
        const float mid = track.getCentreY() - 5;
        const int count = juce::jmin (cachedFrames, 10);
        const float step = track.getWidth() / (float) count;
        scanInset = 12 + (count > 1 ? step * 0.5f : 0.0f);
        for (int k = 0; k < count; ++k)
        {
            const float u = count > 1 ? (float) k / (float) (count - 1) : 0;
            const float* data = wt->frame (4, juce::roundToInt (u * (float) (cachedFrames - 1)));
            const float x = track.getX() + step * (float) k;
            const float width = juce::jmin (step - 14, 87.0f);
            const float left = x + (step - width) * 0.5f;
            g.setColour (wellGrid());
            if (k > 0) g.drawVerticalLine (juce::roundToInt (x), mid - 14, mid + 14);
            juce::Path shape;
            for (int j = 0; j <= 64; ++j)
            {
                const float px = left + width * (float) j / 64;
                const float py = mid - data[j * (sz - 1) / 64] * 14;
                if (j == 0) shape.startNewSubPath (px, py); else shape.lineTo (px, py);
            }
            const bool active = k == juce::roundToInt (d * (float) (count - 1));
            g.setColour (active ? t.accent2 : wellDim().withMultipliedAlpha (0.74f));
            g.strokePath (shape, juce::PathStrokeType (active ? 1.8f : 1.1f));
        }
        const float y = track.getBottom() - 10;
        g.setColour (wellText().withAlpha (0.2f));
        g.drawLine (track.getX(), y, track.getRight(), y, 1.0f);
        g.setColour (t.accent);
        const auto rail = strip.reduced (scanInset, 0);
        const float marker = rail.getX() + d * rail.getWidth();
        g.drawLine (track.getX(), y, marker, y, 1.5f);
        g.fillEllipse (marker - 3.5f, y - 3.5f, 7, 7);
        g.setFont (Fonts::mono (14));
        g.setColour (wellText());
        g.drawText (juce::String (d * 100.0f, 1) + "%", r.reduced (12, 8), juce::Justification::topRight);
    }
    if (table >= WavetableBank::firstPlanetTable() && table < WavetableBank::firstUser())
    {
        const int lat = juce::roundToInt (90.0f - d * 180.0f);
        g.drawText ("Latitude " + juce::String (std::abs (lat)) + juce::String (lat >= 0 ? " N" : " S"), r.reduced (12, 8),
                    juce::Justification::bottomLeft, false);
    }
}

void OscDisplay::paintCycle (juce::Graphics& g, juce::Rectangle<float> r, int engine)
{
    const auto& t = theme();
    auto area = r.reduced (18.0f, 22.0f);
    const int N = 256;
    std::vector<float> y ((size_t) N);
    const float twoPi = juce::MathConstants<float>::twoPi;
    if (engine == engAnalog)
    {
        const float s = pv ("an_shape") * 3.0f, pw = 0.5f + 0.46f * pv ("an_pw");
        for (int i = 0; i < N; ++i)
        {
            const float ph = (float) i / (float) N;
            const float sine = std::sin (twoPi * ph);
            const float tri = ph < 0.25f ? 4.0f * ph : (ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f);
            const float saw = 1.0f - 2.0f * ph;
            const float pulse = ph < pw ? 1.0f : -1.0f;
            float v;
            if (s < 1.0f) v = sine + (tri - sine) * s;
            else if (s < 2.0f) v = tri + (saw - tri) * (s - 1.0f);
            else v = saw + (pulse - saw) * (s - 2.0f);
            y[(size_t) i] = v;
        }
    }
    else
    {
        const float ratio = pv ("fm_ratio"), idx = pv ("fm_index"), fb = pv ("fm_fb");
        const int wave = (int) pv ("fm_wave");
        float prev = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const float ph = (float) i / (float) N;
            const float mp = std::fmod (ph * ratio, 1.0f);
            float m;
            switch (wave)
            {
                case 1: m = mp < 0.5f ? 4.0f * mp - 1.0f : 3.0f - 4.0f * mp; break;
                case 2: m = 1.0f - 2.0f * mp; break;
                case 3: m = mp < 0.5f ? 1.0f : -1.0f; break;
                default: m = std::sin (twoPi * mp); break;
            }
            const float v = std::sin (twoPi * ph + twoPi * 1.5f * idx * idx * m + 0.3f * fb * twoPi * prev);
            prev = v;
            y[(size_t) i] = v;
        }
    }
    juce::Path p, f;
    for (int i = 0; i < N; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / (float) (N - 1);
        const float yy = area.getCentreY() - y[(size_t) i] * area.getHeight() * 0.45f;
        if (i == 0) { p.startNewSubPath (x, yy); f.startNewSubPath (x, area.getCentreY()); f.lineTo (x, yy); }
        else { p.lineTo (x, yy); f.lineTo (x, yy); }
    }
    f.lineTo (area.getRight(), area.getCentreY());
    f.closeSubPath();
    g.setColour (t.accent2.withAlpha (0.10f));
    g.fillPath (f);
    g.setColour (t.accent2);
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    auto head = r.reduced (12, 8).removeFromTop (16);
    g.setFont (Fonts::ui (14.0f));
    g.setColour (wellText());
    if (engine == engAnalog)
    {
        static const char* shapes[] = { "Sine", "Triangle", "Saw", "Pulse" };
        const int sh = juce::jlimit (0, 3, juce::roundToInt (pv ("an_shape") * 3.0f));
        g.drawText (shapes[sh], head, juce::Justification::topLeft, false);
    }
    else
    {
        g.drawText ("FM", head, juce::Justification::topLeft, false);
        g.setFont (Fonts::mono (12.5f));
        g.setColour (wellDim());
        g.drawText ("Ratio " + juce::String (pv ("fm_ratio"), 2), r.reduced (12, 8), juce::Justification::bottomRight, false);
    }
}

void OscDisplay::paintAdditive (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& t = theme();
    const int np = juce::jlimit (1, 64, (int) pv ("add_partials"));
    const float tilt = pv ("add_tilt"), oe = pv ("add_oddeven"), famt = pv ("add_famt"), comb = pv ("add_comb");
    const float fC = 100.0f * std::exp2 (pv ("add_formant") * 6.0f), fW = 0.3f + pv ("add_fwidth") * 2.2f;
    const float combP = 2.0f + pv ("add_combf") * 14.0f, stretch = 1.0f + 0.25f * pv ("add_stretch");
    const float kTilt = 1.0f - 1.2f * tilt;
    std::vector<float> a ((size_t) np);
    float mx = 1.0e-6f;
    for (int h = 1; h <= np; ++h)
    {
        float v = std::pow ((float) h, -kTilt);
        if (h > 1) v *= (h % 2 == 0) ? juce::jlimit (0.0f, 1.0f, 1.0f + oe) : juce::jlimit (0.0f, 1.0f, 1.0f - oe);
        if (famt > 0.0f)
        {
            const float d = std::log2 (110.0f * std::pow ((float) h, stretch) / fC) / fW;
            v *= (1.0f - famt) + famt * 4.0f * std::exp (-0.5f * d * d);
        }
        if (comb > 0.0f) v *= 1.0f - comb * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) h / combP));
        a[(size_t) h - 1] = v;
        mx = juce::jmax (mx, v);
    }
    auto area = r.reduced (16.0f, 26.0f);
    for (int h = 0; h < np; ++h)
    {
        const float v = std::sqrt (a[(size_t) h] / mx);
        const float bx = area.getX() + area.getWidth() * (float) h / (float) np;
        const float w = juce::jmax (2.0f, area.getWidth() / (float) np - 2.0f);
        auto bar = juce::Rectangle<float> (bx, area.getBottom() - v * area.getHeight(), w, v * area.getHeight());
        g.setColour (t.accent2.withAlpha (0.25f + 0.65f * v));
        g.fillRect (bar);
    }
    g.setFont (Fonts::ui (14.0f));
    g.setColour (wellText());
    g.drawText ("Additive", r.reduced (12, 8).removeFromTop (16), juce::Justification::topLeft, false);
    g.setFont (Fonts::mono (12.5f));
    g.setColour (wellDim());
    g.drawText (juce::String (np) + " partials", r.reduced (12, 8), juce::Justification::bottomRight, false);
}

void OscDisplay::paintGrains (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& t = theme();
    const int s = (int) pv ("gr_src");
    const GrainSource* src = s == 0 ? proc.engine.getUserSample (o) : proc.engine.grains().get (s);
    const auto& names = GrainSourceBank::sourceNames();
    g.setFont (Fonts::ui (14.0f));
    g.setColour (wellText());
    const auto label = s == 0 && src != nullptr ? src->name : names[juce::jlimit (0, names.size() - 1, s)];
    g.drawText (label, r.reduced (12, 8).removeFromTop (16), juce::Justification::topLeft);
    auto area = r.reduced (14.0f, 26.0f);
    if (src != nullptr && ! src->zones.empty())
    {
        int lo = 127, hi = 0;
        for (const auto& z : src->zones) { lo = juce::jmin (lo, z.loKey); hi = juce::jmax (hi, z.hiKey); }
        g.setColour (wellDim());
        g.drawText (juce::String (src->zones.size()) + " recordings, " + juce::MidiMessage::getMidiNoteName (lo, true, true, 4) + " to "
                        + juce::MidiMessage::getMidiNoteName (hi, true, true, 4), area, juce::Justification::centred, false);
        return;
    }
    if (src == nullptr || src->length() < 16)
    {
        g.setColour (wellDim());
        g.drawText (s == 0 ? "Load a sample or drop one here" : "Forming", area, juce::Justification::centred, false);
        return;
    }
    if (src != cachedSrc)
    {
        cachedSrc = src;
        const int cols = 400;
        peaks.assign ((size_t) cols, 0.0f);
        const int len = src->length();
        float mx = 1.0e-6f;
        for (int c = 0; c < cols; ++c)
        {
            const int a = (int) ((int64_t) c * len / cols), b = (int) ((int64_t) (c + 1) * len / cols);
            float pk = 0.0f;
            for (int i = a; i < b; i += juce::jmax (1, (b - a) / 64)) pk = juce::jmax (pk, std::abs (src->data[(size_t) i]));
            peaks[(size_t) c] = pk;
            mx = juce::jmax (mx, pk);
        }
        for (auto& p : peaks) p /= mx;
    }
    const int cols = (int) peaks.size();
    if ((int) pv ("engine") == engSample || (int) pv ("gr_play") > 0)
    {
        // the part that plays, and the loop inside it
        const float from = pv ("smp_start"), to = pv ("smp_end");
        for (int c = 0; c < cols; ++c)
        {
            const float rel = (float) c / (float) cols, x = area.getX() + area.getWidth() * rel;
            const float h = peaks[(size_t) c] * area.getHeight() * 0.48f;
            g.setColour (t.accent2.withAlpha (rel >= from && rel <= to ? 0.85f : 0.25f));
            g.drawVerticalLine ((int) x, area.getCentreY() - h, area.getCentreY() + h);
        }
        if ((int) pv ("smp_loop") > 0)
        {
            const float a = juce::jmin (pv ("smp_lstart"), pv ("smp_lend")), b = juce::jmax (pv ("smp_lstart"), pv ("smp_lend"));
            g.setColour (t.accent.withAlpha (0.12f));
            g.fillRect (area.withX (area.getX() + area.getWidth() * a).withWidth (area.getWidth() * (b - a)));
            g.setColour (t.accent);
            for (float at : { a, b })
                g.drawVerticalLine ((int) (area.getX() + area.getWidth() * at), area.getY(), area.getBottom());
        }
        return;
    }
    const float pos = pv ("gr_pos"), spray = pv ("gr_spray"), size = pv ("gr_size");
    const float lenSec = (float) src->length() / src->sampleRate;
    const float sprayW = spray * 0.5f;
    auto sprayR = juce::Rectangle<float> (area.getX() + area.getWidth() * juce::jmax (0.0f, pos - sprayW), area.getY(),
                                          area.getWidth() * (juce::jmin (1.0f, pos + sprayW) - juce::jmax (0.0f, pos - sprayW)), area.getHeight());
    g.setColour (t.accent.withAlpha (0.10f));
    g.fillRect (sprayR);
    for (int c = 0; c < cols; ++c)
    {
        const float x = area.getX() + area.getWidth() * (float) c / (float) cols;
        const float h = peaks[(size_t) c] * area.getHeight() * 0.48f;
        const float rel = (float) c / (float) cols;
        const bool inGrain = std::abs (rel - pos) < juce::jmax (0.004f, size / juce::jmax (0.01f, lenSec) * 0.5f);
        g.setColour (inGrain ? t.accent : t.accent2.withAlpha (0.45f));
        g.drawVerticalLine ((int) x, area.getCentreY() - h, area.getCentreY() + h);
    }
    const float px = area.getX() + area.getWidth() * pos;
    g.setColour (wellText());
    g.drawLine (px, area.getY(), px, area.getBottom(), 1.5f);
}

// ============================================================================================
OscPage::OscPage (PlanetsProcessor& p) : Page (p)
{
    for (int i = 0; i < 4; ++i)
    {
        const auto pre = oscPrefix (i);
        auto& c = cards[(size_t) i];
        c.on = &addSwitch (*this, pre + "on");
        c.engine = &addChoice (*this, pre + "engine");
        c.level = &addKnob (*this, pre + "level", "Level");
        c.pan = &addKnob (*this, pre + "pan", "Pan");
        c.oct = &addKnob (*this, pre + "oct", "Octave");
        c.semi = &addKnob (*this, pre + "semi", "Semi");
        c.route = &addChoice (*this, pre + "route");

        details[(size_t) i] = std::make_unique<Detail>();
        auto& d = *details[(size_t) i];
        addChildComponent (d.holder);
        d.display = std::make_unique<OscDisplay> (p, i);
        d.holder.addAndMakeVisible (*d.display);
        d.table = &addChoice (d.holder, pre + "table");
        d.grSrc = &addChoice (d.holder, pre + "gr_src");
        d.holder.addAndMakeVisible (d.load);
        d.load.onClick = [this, i] { chooseSample (i); };
        d.pos = &addKnob (d.holder, pre + "pos", "Position");
        d.wt = { d.table, d.pos };
        d.an = { &addKnob (d.holder, pre + "an_shape", "Shape"), &addKnob (d.holder, pre + "an_pw", "Pulse W") };
        d.fmWave = &addChoice (d.holder, pre + "fm_wave");
        setupCaption (d.capFm, d.holder, "MOD WAVE");
        d.fm = { &addKnob (d.holder, pre + "fm_ratio", "Ratio"), &addKnob (d.holder, pre + "fm_index", "Index"),
                 &addKnob (d.holder, pre + "fm_fb", "Feedback"), d.fmWave, &d.capFm };
        d.add = { &addKnob (d.holder, pre + "add_partials", "Partials"), &addKnob (d.holder, pre + "add_tilt", "Tilt"),
                  &addKnob (d.holder, pre + "add_oddeven", "Odd/Even"), &addKnob (d.holder, pre + "add_stretch", "Stretch"),
                  &addKnob (d.holder, pre + "add_formant", "Formant"), &addKnob (d.holder, pre + "add_fwidth", "F Width"),
                  &addKnob (d.holder, pre + "add_famt", "F Amount"), &addKnob (d.holder, pre + "add_comb", "Comb"),
                  &addKnob (d.holder, pre + "add_combf", "Comb Sp"), &addKnob (d.holder, pre + "add_shimmer", "Shimmer") };
        d.gr = { d.grSrc, &d.load, &addKnob (d.holder, pre + "gr_pos", "Position"), &addKnob (d.holder, pre + "gr_size", "Size"),
                 &addKnob (d.holder, pre + "gr_density", "Density"), &addKnob (d.holder, pre + "gr_spray", "Spray"),
                 &addKnob (d.holder, pre + "gr_scan", "Scan"), &addKnob (d.holder, pre + "gr_pitch_rand", "Pitch Rnd"),
                 &addKnob (d.holder, pre + "gr_shape", "Window"), &addKnob (d.holder, pre + "gr_reverse", "Reverse"),
                 &addKnob (d.holder, pre + "gr_stereo", "Stereo") };
        d.grPlay = &addChoice (d.holder, pre + "gr_play");
        d.grPlay->setTooltip ("Cloud scatters grains, Scan and Stretch play through the sound");
        d.smp = { &addKnob (d.holder, pre + "smp_start", "Start"), &addKnob (d.holder, pre + "smp_end", "End"),
                  &addKnob (d.holder, pre + "smp_lstart", "Loop Start"), &addKnob (d.holder, pre + "smp_lend", "Loop End"),
                  &addKnob (d.holder, pre + "smp_fade", "Crossfade"), &addKnob (d.holder, pre + "smp_root", "Root Key"),
                  &addKnob (d.holder, pre + "key_lo", "Low Key"), &addKnob (d.holder, pre + "key_hi", "High Key") };
        d.smpLoop = &addChoice (d.holder, pre + "smp_loop");
        d.smpSlice = &addChoice (d.holder, pre + "smp_slice");
        d.smpTrack = &addSwitch (d.holder, pre + "smp_track", "KEY TRACK");
        d.smpReverse = &addSwitch (d.holder, pre + "smp_reverse", "REVERSE");
        setupCaption (d.capLoop, d.holder, "LOOP");
        setupCaption (d.capSlice, d.holder, "SLICES");
        d.warp1 = &addChoice (d.holder, pre + "warp1");
        d.w1 = &addKnob (d.holder, pre + "warp1_amt", "Warp 1");
        d.warp2 = &addChoice (d.holder, pre + "warp2");
        d.w2 = &addKnob (d.holder, pre + "warp2_amt", "Warp 2");
        d.modSrc = &addChoice (d.holder, pre + "mod_src");
        setupCaption (d.capW1, d.holder, "WARP 1");
        setupCaption (d.capW2, d.holder, "WARP 2");
        setupCaption (d.capSrc, d.holder, "WARP SOURCE");
        setupCaption (d.capUni, d.holder, "UNISON MODE");
        d.phase = &addKnob (d.holder, pre + "phase", "Phase");
        d.phaseRand = &addKnob (d.holder, pre + "phase_rand", "Phase Rnd");
        d.retrig = &addSwitch (d.holder, pre + "retrig", "RETRIG");
        d.uni = &addKnob (d.holder, pre + "uni", "Voices");
        d.detune = &addKnob (d.holder, pre + "detune", "Detune");
        d.blend = &addKnob (d.holder, pre + "blend", "Blend");
        d.width = &addKnob (d.holder, pre + "width", "Width");
        d.uniMode = &addChoice (d.holder, pre + "uni_mode");
        d.drift = &addKnob (d.holder, pre + "drift", "Drift");
        d.fine = &addKnob (d.holder, pre + "fine", "Fine");
        d.coarse = &addKnob (d.holder, pre + "coarse", "Pitch");
        d.classic = { d.warp1, d.w1, d.warp2, d.w2, &d.capW1, &d.capW2, d.phase, d.phaseRand, d.retrig,
                      d.uni, d.detune, d.blend, d.width, d.uniMode, &d.capUni, d.drift };

        auto control = [&] (const char* id, const char* label) { return &addKnob (d.holder, pre + id, label); };
        d.spec = { d.pos, control ("sp_partials","Partials"), control ("sp_stretch","Stretch"), control ("sp_shift","Shift"),
                   control ("sp_oddeven","Odd/even"), control ("sp_tilt","Tilt"), control ("sp_noise","Noise"),
                   control ("sp_attack","Transient"), control ("sp_decay","Decay"),
                   control ("sp_scan","Scan"), control ("sp_twarp","Time warp"), control ("sp_formant","Lock"),
                   control ("sp_fshift","Formant"), control ("sp_arr_amt","Amount"), &addChoice (d.holder, pre + "sp_arrange"),
                   &addSwitch (d.holder, pre + "sp_freeze","Freeze"), &addChoice (d.holder, pre + "sp_btable"),
                   control ("sp_bpos","B position"), control ("sp_morph","Morph"), control ("sp_seed","Seed") };
        for (auto* item : d.spec) item->setVisible (false);
        d.chaos = { &addKnob (d.holder, pre + "ch_order", "Chaos"), &addKnob (d.holder, pre + "ch_proj", "Projection"),
                    &addKnob (d.holder, pre + "ch_couple", "Coupling"), &addKnob (d.holder, pre + "ch_ratio", "Twin tune"),
                    &addKnob (d.holder, pre + "ch_drive", "Drive"), &addKnob (d.holder, pre + "ch_noise", "Noise"),
                    &addKnob (d.holder, pre + "ch_feedback", "Feedback"), &addKnob (d.holder, pre + "ch_force", "Force"),
                    &addChoice (d.holder, pre + "ch_system") };
        for (auto* c : d.chaos) c->setVisible (false);

        // Modal engine: the object (row 1), material and exciter (header), how it is played and coupled (row 2)
        d.modal = { &addKnob (d.holder, pre + "md_decay", "Decay"), &addKnob (d.holder, pre + "md_bright", "Brightness"),
                    &addKnob (d.holder, pre + "md_stiff", "Stiffness"), &addKnob (d.holder, pre + "md_morph", "Morph"),
                    &addKnob (d.holder, pre + "md_pos", "Position"), &addKnob (d.holder, pre + "md_width", "Pickup"),
                    &addKnob (d.holder, pre + "md_modes", "Modes"),
                    &addChoice (d.holder, pre + "md_material"), &addChoice (d.holder, pre + "md_exciter"),
                    &addKnob (d.holder, pre + "md_hard", "Hardness"), &addKnob (d.holder, pre + "md_force", "Force"),
                    &addKnob (d.holder, pre + "md_texture", "Texture"), &addKnob (d.holder, pre + "md_couple", "Coupling"),
                    &addKnob (d.holder, pre + "md_body2", "Body 2") };
        for (auto* c : d.modal) c->setVisible (false);
    }

    addAndMakeVisible (subHolder);
    addAndMakeVisible (noiseHolder);
    addSwitch (subHolder, "sub_on");
    addChoice (subHolder, "sub_shape");
    addChoice (subHolder, "sub_oct");
    addKnob (subHolder, "sub_level", "Level");
    addKnob (subHolder, "sub_pan", "Pan");
    addChoice (subHolder, "sub_route");
    addSwitch (noiseHolder, "noise_on");
    addChoice (noiseHolder, "noise_type");
    addKnob (noiseHolder, "noise_level", "Level");
    addKnob (noiseHolder, "noise_pan", "Pan");
    addKnob (noiseHolder, "noise_color", "Color");
    addKnob (noiseHolder, "noise_track", "Key Trk");
    addChoice (noiseHolder, "noise_route");
    addKnob (subHolder, "sub_coarse", "Tune");
    select (0);
}

void OscPage::select (int i)
{
    selected = juce::jlimit (0, 3, i);
    for (int k = 0; k < 4; ++k)
        details[(size_t) k]->holder.setVisible (k == selected);
    details[(size_t) selected]->shownEngine = -1;
    resized();
    repaint();
}

void OscPage::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 4; ++i)
        if (cards[(size_t) i].r.contains (e.getPosition())) select (i);
}

void OscPage::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    left = r.removeFromLeft (300);
    r.removeFromLeft (8);
    right = r.removeFromRight (276);
    r.removeFromRight (8);
    centre = r;

    auto column = left;
    for (int i = 0; i < 4; ++i)
    {
        auto& c = cards[(size_t) i];
        const bool expanded = i == selected;
        c.r = column.removeFromTop (expanded ? left.getHeight() - 3 * 68 : 60);
        column.removeFromTop (8);
        auto a = c.r.reduced (16, 0);
        auto head = a.removeFromTop (60);
        c.on->setBounds (head.removeFromLeft (34).withSizeKeepingCentre (34, 24));
        c.engine->setVisible (expanded);
        c.route->setVisible (expanded);
        for (auto* k : { c.level, c.pan, c.oct, c.semi }) k->setVisible (expanded);
        if (! expanded) continue;
        c.engine->setBounds (head.removeFromRight (139).withSizeKeepingCentre (139, 28));
        c.route->setBounds (a.removeFromBottom (62).removeFromRight (171).withSizeKeepingCentre (171, 28));
        layoutRow (a.removeFromTop (a.getHeight() / 2).reduced (10, 5), { c.level, c.pan }, 14);
        layoutRow (a.reduced (10, 5), { c.oct, c.semi }, 14);
    }
    for (int i = 0; i < 4; ++i)
    {
        details[(size_t) i]->holder.setBounds (centre);
        layoutDetail (*details[(size_t) i], i);
    }

    subR = right.withHeight (150);
    noiseR = right.withY (subR.getBottom() + 8).withHeight (178);
    scopeR = right.withTop (noiseR.getBottom() + 8);
    subHolder.setBounds (subR);
    noiseHolder.setBounds (noiseR);
    {
        auto a = subHolder.getLocalBounds().reduced (8, 4);
        auto head = a.removeFromTop (24);
        subHolder.getChildComponent (0)->setBounds (head.removeFromLeft (34).withSizeKeepingCentre (34, 18));
        head.removeFromLeft (44);
        subHolder.getChildComponent (2)->setBounds (head.removeFromRight (56).withSizeKeepingCentre (56, 20));
        subHolder.getChildComponent (1)->setBounds (head.removeFromRight (100).withSizeKeepingCentre (96, 20));
        auto foot = a.removeFromBottom (24);
        subHolder.getChildComponent (5)->setBounds (foot.removeFromRight (128).withSizeKeepingCentre (128, 20));
        layoutRow (a.reduced (12, 2), { subHolder.getChildComponent (3), subHolder.getChildComponent (4), subHolder.getChildComponent (6) }, 8);
    }
    {
        auto a = noiseHolder.getLocalBounds().reduced (8, 4);
        auto head = a.removeFromTop (24);
        noiseHolder.getChildComponent (0)->setBounds (head.removeFromLeft (34).withSizeKeepingCentre (34, 18));
        noiseHolder.getChildComponent (1)->setBounds (head.removeFromRight (120).withSizeKeepingCentre (116, 20));
        auto foot = a.removeFromBottom (24);
        noiseHolder.getChildComponent (6)->setBounds (foot.removeFromRight (128).withSizeKeepingCentre (128, 20));
        layoutRow (a.reduced (0, 4), { noiseHolder.getChildComponent (2), noiseHolder.getChildComponent (3),
                                       noiseHolder.getChildComponent (4), noiseHolder.getChildComponent (5) }, 2);
    }
}

void OscPage::layoutDetail (Detail& d, int osc)
{
    const auto pre = oscPrefix (osc);
    const int eng = (int) value (pre + "engine");
    const int fmWave = (int) value (pre + "fm_wave");
    d.shownEngine = eng;
    for (auto* arr : { &d.wt, &d.an, &d.fm, &d.add, &d.gr, &d.modal, &d.chaos, &d.spec, &d.smp })
        for (auto* c : *arr) c->setVisible (false);
    for (auto* c : std::initializer_list<juce::Component*> { d.grPlay, d.smpLoop, d.smpSlice, d.smpTrack, d.smpReverse, &d.capLoop, &d.capSlice })
        c->setVisible (false);

    auto a = d.holder.getLocalBounds().reduced (10, 4);
    auto head = a.removeFromTop (32);
    head.removeFromLeft (230);
    d.display->setInterceptsMouseClicks (eng == engWavetable || eng == engSpectral || eng == engGranular || eng == engSample, false);
    d.load.setButtonText (eng == engGranular || eng == engSample ? "Load sample" : "Import");
    if (eng == engWavetable || eng == engSpectral)
    {
        d.load.setVisible (true);
        d.load.setBounds (head.removeFromRight (88).withSizeKeepingCentre (84, 22));
    }
    if (eng == engSpectral || eng == engWavetable || (eng == engFm && fmWave == 4))
    {
        d.table->setVisible (true);
        d.table->setBounds (head.removeFromRight (300).withSizeKeepingCentre (300, 22));
    }
    if (eng == engGranular || eng == engSample)
    {
        d.grSrc->setVisible (true);
        d.load.setVisible (true);
        d.load.setBounds (head.removeFromRight (110).withSizeKeepingCentre (106, 22));
        d.grSrc->setBounds (head.removeFromRight (eng == engGranular ? 180 : 210).reduced (3, 0).withSizeKeepingCentre (eng == engGranular ? 174 : 204, 22));
    }
    if (eng == engGranular)
    {
        d.grPlay->setVisible (true);
        d.grPlay->setBounds (head.removeFromRight (100).withSizeKeepingCentre (94, 22));
    }
    auto scope = a.removeFromTop (juce::jmax (150, a.getHeight() - 3 * 74 - 8));
    d.display->setBounds (scope.withHeight (scope.getHeight() + (eng == engWavetable ? 80 : 0)));
    d.display->setMouseCursor (eng == engWavetable ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    a.removeFromTop (6);

    auto row = a.removeFromTop (74);
    juce::Array<juce::Component*> comps;
    switch (eng)
    {
        case engWavetable: comps.add (d.pos); break;
        case engAnalog: comps.addArray (d.an); break;
        case engFm:
            comps.add (d.fm[0]); comps.add (d.fm[1]); comps.add (d.fm[2]);
            d.fmWave->setVisible (true);
            d.capFm.setVisible (true);
            if (fmWave == 4) comps.add (d.pos);
            break;
        case engAdditive: comps.addArray (d.add); break;
        case engGranular:
            for (int i = 2; i < d.gr.size(); ++i) comps.add (d.gr[i]);
            break;

        case engSample: comps.addArray (d.smp); break;

        case engModal: for (int i = 0; i < 7; ++i) comps.add (d.modal[i]); break;

        case engChaos: for (int i = 0; i < 7; ++i) comps.add (d.chaos[i]); break;

        case engSpectral: for (int i = 0; i < 9; ++i) comps.add (d.spec[i]); break;

        default: break;
    }
    for (auto* c : comps) c->setVisible (true);
    flowRow (row, comps, eng == engSample ? 58 : 64, 120);
    if (eng == engFm)
    {
        int x = row.getX() + 64 * (fmWave == 4 ? 4 : 3) + 8;
        placeCombo (d.fmWave, &d.capFm, { x, row.getY(), 130, row.getHeight() });
    }

    const auto rows23 = a;   // the modal engine lays these two rows out itself (below)
    row = a.removeFromTop (74);
    placeCombo (d.warp1, &d.capW1, row.removeFromLeft (108));
    d.w1->setBounds (row.removeFromLeft (62));
    placeCombo (d.warp2, &d.capW2, row.removeFromLeft (108));
    d.w2->setBounds (row.removeFromLeft (62));
    placeCombo (d.modSrc, &d.capSrc, row.removeFromLeft (96));
    d.phase->setBounds (row.removeFromLeft (62));
    d.phaseRand->setBounds (row.removeFromLeft (62));
    d.retrig->setBounds (row.removeFromLeft (84).withSizeKeepingCentre (80, 22));

    row = a.removeFromTop (74);
    d.uni->setBounds (row.removeFromLeft (64));
    d.detune->setBounds (row.removeFromLeft (64));
    d.blend->setBounds (row.removeFromLeft (64));
    d.width->setBounds (row.removeFromLeft (64));
    placeCombo (d.uniMode, &d.capUni, row.removeFromLeft (124));
    d.drift->setBounds (row.removeFromLeft (64));
    d.fine->setBounds (row.removeFromLeft (64));
    d.coarse->setBounds (row.removeFromLeft (64));

    if (eng == engSample)
    {
        auto end = juce::Rectangle<int> (rows23.getX() + 58 * 8 + 6, rows23.getY() - 74, rows23.getWidth() - 58 * 8 - 6, 74);
        placeCombo (d.smpLoop, &d.capLoop, end.removeFromLeft (end.getWidth() / 2));
        placeCombo (d.smpSlice, &d.capSlice, end);
        for (auto* c : std::initializer_list<juce::Component*> { d.smpLoop, d.smpSlice, d.smpTrack, d.smpReverse, &d.capLoop, &d.capSlice }) c->setVisible (true);
        auto last = row;
        last.removeFromLeft (4);
        d.smpTrack->setBounds (last.withHeight (37).withWidth (juce::jmin (112, last.getWidth())).withSizeKeepingCentre (juce::jmin (108, last.getWidth()), 22));
        d.smpReverse->setBounds (d.smpTrack->getBounds().translated (0, 34));
    }

    // the modal engine has no warps, phase or unison: its own controls take those places
    const bool modal = eng == engModal;
    for (auto* c : d.classic) c->setVisible (! modal && eng != engChaos);
    d.modSrc->setVisible (eng != engSpectral);
    d.capSrc.setVisible (eng != engSpectral);
    if (eng == engSpectral)
    {
        for (auto* item : d.classic) item->setVisible (false);
        for (auto* item : d.spec) item->setVisible (true);
        auto second = rows23.withHeight (74);
        for (int i = 9; i < 14; ++i) d.spec[i]->setBounds (second.removeFromLeft (64));
        d.spec[14]->setBounds (second.removeFromLeft (132).withSizeKeepingCentre (126,22));
        d.spec[19]->setBounds (second.removeFromLeft (64));
        d.spec[15]->setBounds (second.removeFromLeft (96).withSizeKeepingCentre (90,22));
        auto third = rows23.withHeight (74).translated (0,74);
        d.spec[16]->setBounds (third.removeFromLeft (224).withSizeKeepingCentre (218,22));
        d.spec[17]->setBounds (third.removeFromLeft (74));
        d.spec[18]->setBounds (third.removeFromLeft (74));
        d.fine->setBounds (third.removeFromLeft (74));
        d.coarse->setBounds (third.removeFromLeft (74));
    }
    if (eng == engChaos)
    {
        for (auto* c : d.chaos) c->setVisible (true);
        d.chaos[8]->setBounds (head.removeFromRight (200).withSizeKeepingCentre (196, 22));
        auto second = rows23.withHeight (74);
        placeCombo (d.modSrc, &d.capSrc, second.removeFromLeft (130));
        d.chaos[7]->setBounds (second.removeFromLeft (72));
        d.fine->setBounds (second.removeFromLeft (72));
        d.coarse->setBounds (second.removeFromLeft (72));
    }
    d.capSrc.setText (modal ? "Exciter input" : "Warp source", juce::dontSendNotification);
    if (modal)
    {
        for (auto* c : d.modal) c->setVisible (true);
        d.modal[8]->setBounds (head.removeFromRight (150).withSizeKeepingCentre (146, 22));
        d.modal[7]->setBounds (head.removeFromRight (196).withSizeKeepingCentre (190, 22));
        auto r2 = rows23.withHeight (74);
        for (int i = 9; i < 12; ++i) d.modal[i]->setBounds (r2.removeFromLeft (64));
        placeCombo (d.modSrc, &d.capSrc, r2.removeFromLeft (118));
        for (int i = 12; i < 14; ++i) d.modal[i]->setBounds (r2.removeFromLeft (64));
        auto r3 = rows23.withHeight (74).translated (0, 74);
        d.fine->setBounds (r3.removeFromLeft (64));
        d.coarse->setBounds (r3.removeFromLeft (64));
    }
}

void OscPage::paint (juce::Graphics& g)
{
    const auto& t = theme();
    static const char* engNames[] = { "Wavetable", "Analog", "FM", "Additive", "Granular", "Modal", "Chaos", "Spectral", "Sample" };
    static_assert (std::size (engNames) == kNumEngines);
    for (int i = 0; i < 4; ++i)
    {
        const auto& c = cards[(size_t) i];
        const bool on = value (oscPrefix (i) + "on") > 0.5f;
        const bool expanded = i == selected;
        if (expanded)
        {
            g.setColour (t.text.withAlpha (0.04f));
            g.fillRoundedRectangle (c.r.toFloat(), 9.0f);
        }
        drawPanel (g, c.r.toFloat(), {}, on);
        auto head = c.r.withHeight (60).reduced (16, 0);
        g.setFont (Fonts::ui (19, true));
        g.setColour (on || expanded ? t.text : t.dim);
        g.drawText ("Osc " + juce::String::charToString ((juce::juce_wchar) ('A' + i)), head.withTrimmedLeft (44),
                    juce::Justification::centredLeft);
        if (expanded)
        {
            g.setColour (t.accent);
            g.fillRoundedRectangle ((float) c.r.getX() - 1, (float) c.r.getY() + 15, 3, 30, 1.5f);
            g.setColour (t.dim);
            g.setFont (Fonts::ui (16));
            g.drawText ("Output", c.r.withTop (c.r.getBottom() - 62).withTrimmedLeft (20), juce::Justification::centredLeft);
        }
        else
        {
            g.setColour (t.dim);
            g.setFont (Fonts::ui (17));
            const int type = juce::jlimit (0, (int) kNumEngines - 1, (int) value (oscPrefix (i) + "engine"));
            g.drawText (engNames[type], head, juce::Justification::centredRight);
        }
    }
    const int eng = juce::jlimit (0, (int) kNumEngines - 1, (int) value (oscPrefix (selected) + "engine"));
    drawPanel (g, centre.toFloat(), {}, true);
    {
        const auto f = Fonts::ui (17.0f, true);
        const juce::String oscName = "Osc " + juce::String::charToString ((juce::juce_wchar) ('A' + selected));
        g.setFont (f);
        g.setColour (t.text);
        g.drawText (oscName, centre.getX() + 13, centre.getY() + 6, 220, 24, juce::Justification::centredLeft, false);
        g.setColour (t.dim);
        g.drawText (sentenceCase (engNames[eng]), centre.getX() + 13 + (int) juce::GlyphArrangement::getStringWidth (f, oscName) + 10,
                    centre.getY() + 6, 220, 24, juce::Justification::centredLeft, false);
    }

    drawPanel (g, subR.toFloat(), {}, value ("sub_on") > 0.5f);
    g.setFont (Fonts::ui (17.0f, true));
    g.setColour (value ("sub_on") > 0.5f ? t.text : t.dim);
    g.drawText ("Sub", subR.getX() + 48, subR.getY() + 4, 60, 24, juce::Justification::centredLeft, false);
    drawCaption (g, { subR.getX() + 10, subR.getBottom() - 28, 100, 24 }, "OUTPUT");
    drawPanel (g, noiseR.toFloat(), {}, value ("noise_on") > 0.5f);
    g.setFont (Fonts::ui (17.0f, true));
    g.setColour (value ("noise_on") > 0.5f ? t.text : t.dim);
    g.drawText ("Noise", noiseR.getX() + 48, noiseR.getY() + 4, 80, 24, juce::Justification::centredLeft, false);
    drawCaption (g, { noiseR.getX() + 10, noiseR.getBottom() - 28, 100, 24 }, "OUTPUT");

    // scope
    drawPanel (g, scopeR.toFloat(), "Scope");
    const auto& d = proc.engine.display;
    const int N = EngineDisplay::kScopeSize;
    const int w = d.scopeWrite.load();
    const auto well = scopeR.toFloat().reduced (10.0f, 10.0f).withTrimmedTop (22.0f);
    drawWell (g, well, 6.0f);
    g.setColour (wellGrid());
    g.drawHorizontalLine ((int) well.getCentreY(), well.getX() + 6.0f, well.getRight() - 6.0f);
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine ((int) (well.getX() + well.getWidth() * (float) i / 8), well.getY() + 6, well.getBottom() - 6);
    for (float v : { 0.25f, 0.75f })
        g.drawHorizontalLine ((int) (well.getY() + v * well.getHeight()), well.getX() + 6, well.getRight() - 6);
    auto area = well.reduced (8.0f, 10.0f);
    const int span = 1024;
    int start = (w - span - 512 + N) % N;
    for (int k = 0; k < 512; ++k)
    {
        const int i0 = (start + k) % N, i1 = (start + k + 1) % N;
        if (d.scope[(size_t) i0] <= 0.0f && d.scope[(size_t) i1] > 0.0f) { start = i1; break; }
    }
    juce::Path p;
    for (int k = 0; k < span; k += 2)
    {
        const float v = d.scope[(size_t) ((start + k) % N)];
        const float x = area.getX() + area.getWidth() * (float) k / (float) span;
        const float y = area.getCentreY() - juce::jlimit (-1.2f, 1.2f, v) * area.getHeight() * 0.42f;
        if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (t.accent2);
    g.strokePath (p, juce::PathStrokeType (1.5f));
}

void OscPage::refresh()
{
    Page::refresh();
    auto& d = *details[(size_t) selected];
    d.display->refresh();
    const auto pre = oscPrefix (selected);
    const int eng = (int) value (pre + "engine");
    const int wave = (int) value (pre + "fm_wave");
    if (eng == engSpectral) d.spec[19]->setEnabled ((int) value (pre + "sp_arrange") == 2);
    if (eng != d.shownEngine || (eng == engFm && wave != lastWave))
    {
        lastWave = wave;
        layoutDetail (d, selected);
        repaint (centre);
    }
    repaint (scopeR);
    float on = 0.0f;
    for (int i = 0; i < 4; ++i) on += value (oscPrefix (i) + "on") * (float) (1 << i) + value (oscPrefix (i) + "engine") * 16.0f * (float) (i + 1);
    on += value ("sub_on") * 1000.0f + value ("noise_on") * 2000.0f;
    if (on != lastOnHash)
    {
        lastOnHash = on;
        repaint();
    }
}

void OscPage::chooseSample (int osc)
{
    const int engine = (int) value (oscPrefix (osc) + "engine");
    chooser = std::make_unique<juce::FileChooser> (engine == engGranular || engine == engSample ? "Load a sample" : "Import a table or audio", juce::File(),
                                                   engine == engSample ? AudioImport::sampleFilter : AudioImport::fileFilter);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, osc, engine] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        if (engine == (int) value (oscPrefix (osc) + "engine"))
            details[(size_t) osc]->display->importFile (f);
    });
}

// ============================================================================================
FilterPage::FilterPage (PlanetsProcessor& p) : Page (p)
{
    for (int i = 0; i < 3; ++i)
    {
        const juce::String pre = "filt" + juce::String (i + 1) + "_";
        auto& u = units[(size_t) i];
        u.on = &addSwitch (*this, pre + "on");
        u.type = &addChoice (*this, pre + "type");
        u.cut = &addKnob (*this, pre + "cutoff", "Cutoff");
        u.res = &addKnob (*this, pre + "res", "Resonance");
        u.drive = &addKnob (*this, pre + "drive", "Drive");
        u.aux = &addKnob (*this, pre + "aux", "Morph");
        u.key = &addKnob (*this, pre + "key", "Key Track");
        u.mix = &addKnob (*this, pre + "mix", "Mix");
        u.stereo = &addKnob (*this, pre + "stereo", "Stereo");
        u.gain = &addKnob (*this, pre + "gain", "Gain");
    }
    mode = &addChoice (*this, "filter_mode");
    const char* ids[] = { "oscA_route", "oscB_route", "oscC_route", "oscD_route", "sub_route", "noise_route" };
    const char* names[] = { "OSC A", "OSC B", "OSC C", "OSC D", "SUB", "NOISE" };
    for (int i = 0; i < 6; ++i)
    {
        routes[(size_t) i] = &addChoice (*this, ids[i]);
        setupCaption (routeLabels[(size_t) i], *this, names[i]);
    }
}

void FilterPage::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    routeR = r.removeFromBottom (96);
    r.removeFromBottom (8);
    const int w = (r.getWidth() - 16) / 3;
    for (int i = 0; i < 3; ++i)
    {
        auto& u = units[(size_t) i];
        u.r = juce::Rectangle<int> (r.getX() + i * (w + 8), r.getY(), w, r.getHeight());
        auto a = u.r.reduced (10, 4);
        auto head = a.removeFromTop (26);
        u.on->setBounds (head.removeFromLeft (34).withSizeKeepingCentre (34, 18));
        u.type->setBounds (head.removeFromRight (150).withSizeKeepingCentre (150, 22));
        auto row2 = a.removeFromBottom (78);
        auto row1 = a.removeFromBottom (86);
        u.graph = a.reduced (0, 6);
        layoutRow (row1, { u.cut, u.res, u.drive, u.aux }, 4);
        layoutRow (row2, { u.key, u.mix, u.stereo, u.gain }, 4);
    }
    auto a = routeR.reduced (12, 8);
    a.removeFromTop (22);
    auto m = a.removeFromLeft (170);
    placeCombo (mode, nullptr, m.withTrimmedTop (10).reduced (0, 0).withWidth (150));
    const int cw = a.getWidth() / 6;
    for (int i = 0; i < 6; ++i)
        placeCombo (routes[(size_t) i], &routeLabels[(size_t) i], { a.getX() + i * cw, a.getY(), cw - 6, a.getHeight() });
}

namespace
{
float filterMag (int type, float f, float fc, float res, float aux)
{
    const float s = f / fc;
    const float q = 0.55f + res * 9.0f;
    const float den = std::sqrt ((1.0f - s * s) * (1.0f - s * s) + (s / q) * (s / q));
    const float lp = 1.0f / den, hp = s * s / den, bp = (s / q) / den, notch = std::abs (1.0f - s * s) / den;
    const float twoPi = juce::MathConstants<float>::twoPi;
    switch (type)
    {
        case 0: return lp;
        case 1: case 2: case 3: case 4: return lp * lp / juce::jmax (1.0f, q * 0.7f) * (type == 1 ? 1.0f : 1.0f);
        case 5: return hp;
        case 6: case 7: return hp * hp / juce::jmax (1.0f, q * 0.7f);
        case 8: return bp;
        case 9: return bp * bp;
        case 10: return notch;
        case 11: return 1.0f + bp * res * 3.0f;
        case 12: return 1.0f;
        case 13:
        {
            float v = 0.0f;
            for (float k : { 1.0f, 2.2f + aux, 3.6f + aux * 2.0f })
            {
                const float ss = f / (fc * k);
                v += (ss / q) / std::sqrt ((1.0f - ss * ss) * (1.0f - ss * ss) + (ss / q) * (ss / q)) / k;
            }
            return v;
        }
        case 14: { const float gg = 0.2f + res * 0.75f; return std::sqrt (1.0f + gg * gg + 2.0f * gg * std::cos (twoPi * f / fc)) / (1.0f + gg) * 1.4f; }
        case 15: { const float gg = 0.2f + res * 0.75f; return std::sqrt (1.0f + gg * gg - 2.0f * gg * std::cos (twoPi * f / fc)) / (1.0f + gg) * 1.4f; }
        case 16:
        {
            float v = 1.0f;
            for (float k : { 1.0f, 1.9f, 3.4f })
            {
                const float ss = f / (fc * k);
                v *= 0.3f + 0.7f * std::abs (1.0f - ss * ss) / std::sqrt ((1.0f - ss * ss) * (1.0f - ss * ss) + (ss / (0.6f + res * 2.0f)) * (ss / (0.6f + res * 2.0f)));
            }
            return v;
        }
        case 17:
        {
            const float ss = f / (fc * (1.0f + aux * 4.0f));
            const float b2 = (ss / q) / std::sqrt ((1.0f - ss * ss) * (1.0f - ss * ss) + (ss / q) * (ss / q));
            return bp + b2;
        }
        default:
        {
            const float m = aux * 2.0f;
            return m < 1.0f ? lp + (bp - lp) * m : bp + (hp - bp) * (m - 1.0f);
        }
    }
}
} // namespace

void FilterPage::paint (juce::Graphics& g)
{
    const auto& t = theme();
    for (int i = 0; i < 3; ++i)
    {
        const auto& u = units[(size_t) i];
        const juce::String pre = "filt" + juce::String (i + 1) + "_";
        const bool on = value (pre + "on") > 0.5f;
        drawPanel (g, u.r.toFloat(), {}, on);
        g.setFont (Fonts::ui (17.0f, true));
        g.setColour (on ? t.text : t.dim);
        g.drawText ("Filter " + juce::String (i + 1), u.r.getX() + 52, u.r.getY() + 4, 120, 26, juce::Justification::centredLeft, false);

        auto gr = u.graph.toFloat();
        drawWell (g, gr, 7.0f);
        g.setColour (wellGrid());
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = gr.getX() + gr.getWidth() * std::log (f / 20.0f) / std::log (1000.0f);
            g.drawVerticalLine ((int) x, gr.getY(), gr.getBottom());
        }
        g.setFont (Fonts::mono (13));
        g.setColour (wellDim());
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = gr.getX() + gr.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f);
            g.drawText (hz < 1000 ? "100 Hz" : (hz < 10000 ? "1 kHz" : "10 kHz"),
                        (int) x - 30, (int) gr.getBottom() - 24, 60, 18, juce::Justification::centred);
        }
        g.setColour (wellGrid());
        const float zeroY = gr.getY() + gr.getHeight() * (18.0f / 54.0f);
        g.drawHorizontalLine ((int) zeroY, gr.getX(), gr.getRight());
        const int type = (int) value (pre + "type");
        const float fc = value (pre + "cutoff"), res = value (pre + "res"), aux = value (pre + "aux");
        g.setColour (wellText());
        g.setFont (Fonts::mono (14));
        g.drawText (fc >= 1000 ? juce::String (fc * 0.001f, 2) + " kHz" : juce::String (juce::roundToInt (fc)) + " Hz",
                    gr.reduced (12, 10), juce::Justification::topLeft);
        juce::Path p, f;
        const int N = 160;
        for (int k = 0; k <= N; ++k)
        {
            const float fr = 20.0f * std::pow (1000.0f, (float) k / (float) N);
            const float db = juce::jlimit (-36.0f, 18.0f, juce::Decibels::gainToDecibels (filterMag (type, fr, fc, res, aux), -60.0f));
            const float x = gr.getX() + gr.getWidth() * (float) k / (float) N;
            const float y = gr.getY() + gr.getHeight() * (18.0f - db) / 54.0f;
            if (k == 0) { p.startNewSubPath (x, y); f.startNewSubPath (x, gr.getBottom()); f.lineTo (x, y); }
            else { p.lineTo (x, y); f.lineTo (x, y); }
        }
        f.lineTo (gr.getRight(), gr.getBottom());
        f.closeSubPath();
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (gr.reduced (1.0f).toNearestInt());
            g.setColour ((on ? t.accent2 : wellDim()).withAlpha (0.10f));
            g.fillPath (f);
            g.setColour (on ? t.accent2 : wellDim());
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    drawPanel (g, routeR.toFloat(), "ROUTING");
    drawCaption (g, { routeR.getX() + 12, routeR.getY() + 30, 160, 16 }, "FILTER LAYOUT");
}

void FilterPage::refresh()
{
    Page::refresh();
    float h = 0.0f;
    for (int i = 0; i < 3; ++i)
    {
        const juce::String pre = "filt" + juce::String (i + 1) + "_";
        h += value (pre + "on") * (float) (i + 1) + value (pre + "type") * 3.1f * (float) (i + 1) + value (pre + "cutoff") * 0.001f * (float) (i + 2)
           + value (pre + "res") * 7.7f * (float) (i + 1) + value (pre + "aux") * 5.3f * (float) (i + 3);
    }
    if (h != lastHash) { lastHash = h; repaint(); }
}

// ============================================================================================
LfoEditor::LfoEditor (PlanetsProcessor& p) : proc (p) {}

juce::Point<float> LfoEditor::toScreen (float x, float y) const
{
    auto r = getLocalBounds().toFloat().reduced (8.0f);
    return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() };
}

juce::Point<float> LfoEditor::fromScreen (juce::Point<float> s) const
{
    auto r = getLocalBounds().toFloat().reduced (8.0f);
    return { juce::jlimit (0.0f, 1.0f, (s.x - r.getX()) / r.getWidth()), juce::jlimit (0.0f, 1.0f, (r.getBottom() - s.y) / r.getHeight()) };
}

void LfoEditor::push()
{
    proc.engine.lfoShapes.setPoints (lfo, pts);
    seenVersion = proc.engine.lfoShapes.version.load();
}

void LfoEditor::refresh()
{
    const int v = proc.engine.lfoShapes.version.load();
    if (v != seenVersion || pts.empty())
    {
        seenVersion = v;
        pts = proc.engine.lfoShapes.getPoints (lfo);
        repaint();
    }
    const float ph = proc.engine.display.lfoPhase[(size_t) lfo].load();
    if (std::abs (ph - phase) > 0.002f) { phase = ph; repaint(); }
}

void LfoEditor::paint (juce::Graphics& g)
{
    const auto& t = theme();
    auto r = getLocalBounds().toFloat();
    drawWell (g, r.withTrimmedBottom (1.0f), 7.0f);
    auto in = r.reduced (8.0f);
    g.setColour (wellGrid());
    if (grid > 0)
        for (int i = 1; i < grid; ++i)
            g.drawVerticalLine ((int) (in.getX() + in.getWidth() * (float) i / (float) grid), in.getY(), in.getBottom());
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) (in.getY() + in.getHeight() * (float) i / 4.0f), in.getX(), in.getRight());
    if (pts.size() < 2) return;

    juce::Path p, f;
    const int N = 300;
    size_t seg = 0;
    for (int i = 0; i <= N; ++i)
    {
        const float x = (float) i / (float) N;
        while (seg + 2 < pts.size() && x > pts[seg + 1].x) ++seg;
        const auto& a = pts[seg];
        const auto& b = pts[seg + 1];
        const float w = b.x - a.x;
        float tt = w > 1.0e-6f ? juce::jlimit (0.0f, 1.0f, (x - a.x) / w) : 1.0f;
        const float k = std::exp2 (-juce::jlimit (-1.0f, 1.0f, a.curve) * 4.0f);
        const float d = tt + k * (1.0f - tt);
        tt = d > 1.0e-9f ? tt / d : 0.0f;
        const auto s = toScreen (x, a.y + (b.y - a.y) * tt);
        if (i == 0) { p.startNewSubPath (s); f.startNewSubPath (in.getX(), in.getBottom()); f.lineTo (s); }
        else { p.lineTo (s); f.lineTo (s); }
    }
    f.lineTo (in.getRight(), in.getBottom());
    f.closeSubPath();
    g.setColour (t.accent2.withAlpha (0.10f));
    g.fillPath (f);
    g.setColour (t.accent2);
    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (size_t i = 0; i < pts.size(); ++i)
    {
        const auto s = toScreen (pts[i].x, pts[i].y);
        g.setColour ((int) i == drag ? t.accent : wellText());
        g.fillEllipse (s.x - 4.0f, s.y - 4.0f, 8.0f, 8.0f);
        g.setColour (t.bg);
        g.fillEllipse (s.x - 1.75f, s.y - 1.75f, 3.5f, 3.5f);
    }
    // playhead
    const float px = in.getX() + phase * in.getWidth();
    g.setColour (wellText().withAlpha (0.35f));
    g.drawVerticalLine ((int) px, in.getY(), in.getBottom());
    const float lv = proc.engine.display.lfoValue[(size_t) lfo].load();
    g.setColour (t.accent);
    g.fillEllipse (px - 3.5f, in.getBottom() - lv * in.getHeight() - 3.5f, 7.0f, 7.0f);
}

void LfoEditor::mouseDown (const juce::MouseEvent& e)
{
    drag = -1;
    curveSeg = -1;
    for (size_t i = 0; i < pts.size(); ++i)
        if (toScreen (pts[i].x, pts[i].y).getDistanceFrom (e.position) < 8.0f) drag = (int) i;
    if (drag >= 0 && e.mods.isPopupMenu())
    {
        if (drag > 0 && drag < (int) pts.size() - 1)
        {
            pts.erase (pts.begin() + drag);
            push();
        }
        drag = -1;
        repaint();
        return;
    }
    if (drag < 0)
    {
        const float x = fromScreen (e.position).x;
        for (size_t i = 0; i + 1 < pts.size(); ++i)
            if (x >= pts[i].x && x <= pts[i + 1].x) { curveSeg = (int) i; curveStart = pts[i].curve; break; }
    }
}

void LfoEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (drag >= 0)
    {
        auto v = fromScreen (e.position);
        auto& pt = pts[(size_t) drag];
        if (drag == 0 || drag == (int) pts.size() - 1) v.x = pt.x;
        else
        {
            if (grid > 0 && ! e.mods.isShiftDown()) v.x = std::round (v.x * (float) grid) / (float) grid;
            v.x = juce::jlimit (pts[(size_t) drag - 1].x, pts[(size_t) drag + 1].x, v.x);
        }
        if (grid > 0 && ! e.mods.isShiftDown() && e.mods.isCtrlDown()) v.y = std::round (v.y * 8.0f) / 8.0f;
        pt.x = v.x;
        pt.y = v.y;
        push();
        repaint();
    }
    else if (curveSeg >= 0)
    {
        const auto& a = pts[(size_t) curveSeg];
        const auto& b = pts[(size_t) curveSeg + 1];
        const float dir = b.y >= a.y ? 1.0f : -1.0f;
        pts[(size_t) curveSeg].curve = juce::jlimit (-1.0f, 1.0f, curveStart - dir * (float) e.getDistanceFromDragStartY() / 120.0f);
        push();
        repaint();
    }
}

void LfoEditor::mouseUp (const juce::MouseEvent&)
{
    drag = -1;
    curveSeg = -1;
    repaint();
}

void LfoEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    for (size_t i = 1; i + 1 < pts.size(); ++i)
        if (toScreen (pts[i].x, pts[i].y).getDistanceFrom (e.position) < 8.0f)
        {
            pts.erase (pts.begin() + (std::ptrdiff_t) i);
            push();
            repaint();
            return;
        }
    auto v = fromScreen (e.position);
    if (grid > 0) v.x = std::round (v.x * (float) grid) / (float) grid;
    if (v.x <= 0.0f || v.x >= 1.0f) return;
    pts.push_back ({ v.x, v.y, 0.0f });
    std::stable_sort (pts.begin(), pts.end(), [] (const LfoPoint& a, const LfoPoint& b) { return a.x < b.x; });
    push();
    repaint();
}

// ============================================================================================
ModPage::ModPage (PlanetsProcessor& p) : Page (p)
{
    for (int i = 0; i < 4; ++i)
    {
        auto* b = envTabs.add (new juce::TextButton ("Env " + juce::String (i + 1)));
        setButtonStyle (*b, ButtonStyle::led);
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { selectEnv (i); };
        addAndMakeVisible (b);
        const juce::String pre = "env" + juce::String (i + 1) + "_";
        auto& h = envHolders[(size_t) i];
        addChildComponent (h);
        for (auto* id : { "delay", "attack", "hold", "decay", "sustain", "release", "acurve", "dcurve", "rcurve" })
        {
            static const std::map<juce::String, juce::String> lbl { { "delay", "Delay" }, { "attack", "Attack" }, { "hold", "Hold" },
                { "decay", "Decay" }, { "sustain", "Sustain" }, { "release", "Release" }, { "acurve", "A Curve" }, { "dcurve", "D Curve" }, { "rcurve", "R Curve" } };
            addKnob (h, pre + id, lbl.at (id));
        }
    }
    for (int i = 0; i < 8; ++i)
    {
        auto* b = lfoTabs.add (new juce::TextButton ("LFO " + juce::String (i + 1)));
        setButtonStyle (*b, ButtonStyle::led);
        b->onClick = [this, i] { selectLfo (i); };
        addAndMakeVisible (b);
        const juce::String pre = "lfo" + juce::String (i + 1) + "_";
        auto& h = lfoHolders[(size_t) i];
        addChildComponent (h);
        addChoice (h, pre + "type");          // 0
        addSwitch (h, pre + "sync", "SYNC");  // 1
        addKnob (h, pre + "rate", "Rate");    // 2
        addChoice (h, pre + "div");           // 3
        addChoice (h, pre + "mode");          // 4
        addKnob (h, pre + "phase", "Phase");  // 5
        addKnob (h, pre + "delay", "Delay");  // 6
        addKnob (h, pre + "rise", "Rise");    // 7
        addKnob (h, pre + "smooth", "Smooth");// 8
        addKnob (h, pre + "speed", "Speed");  // 9, how fast a synced LFO runs against its division
    }
    editor = std::make_unique<LfoEditor> (p);
    addAndMakeVisible (*editor);
    shapeLib.addItemList (LfoShapes::libraryNames(), 1);
    shapeLib.setTextWhenNothingSelected ("Shape library");
    shapeLib.onChange = [this]
    {
        const int id = shapeLib.getSelectedId();
        if (id <= 0) return;
        proc.engine.lfoShapes.setPoints (lfoSel, LfoShapes::library (id - 1));
        shapeLib.setSelectedId (0, juce::dontSendNotification);
        editor->setLfo (lfoSel);
        editor->refresh();
    };
    addAndMakeVisible (shapeLib);
    gridBox.addItemList ({ "Grid off", "Grid 4", "Grid 8", "Grid 16", "Grid 32" }, 1);
    gridBox.setSelectedId (3, juce::dontSendNotification);
    gridBox.onChange = [this]
    {
        static const int g[] = { 0, 4, 8, 16, 32 };
        editor->grid = g[juce::jlimit (0, 4, gridBox.getSelectedId() - 1)];
        editor->repaint();
    };
    addAndMakeVisible (gridBox);

    for (int i = 0; i < 4; ++i)
    {
        const juce::String pre = "orb" + juce::String (i + 1) + "_";
        auto& h = orbHolders[(size_t) i];
        addAndMakeVisible (h);
        addKnob (h, pre + "ecc", "Ellipse");   // 0
        addKnob (h, pre + "tilt", "Tilt");     // 1
        addKnob (h, pre + "phase", "Phase");   // 2
        addKnob (h, pre + "size", "Planet");   // 3
        addKnob (h, pre + "rate", "Rate");     // 4
        addChoice (h, pre + "div");            // 5
        addSwitch (h, pre + "sync", "SYNC");   // 6
        addChoice (h, pre + "out");            // 7
    }
    gravity = &addKnob (*this, "orb_gravity", "Gravity");
    gravityLockBox = &addChoice (*this, "orb_lock");
    selectEnv (0);
    selectLfo (0);
}

void ModPage::selectEnv (int i)
{
    env = juce::jlimit (0, 3, i);
    for (int k = 0; k < 4; ++k)
    {
        envHolders[(size_t) k].setVisible (k == env);
        envTabs[k]->setToggleState (k == env, juce::dontSendNotification);
    }
    repaint();
}

void ModPage::selectLfo (int i)
{
    lfoSel = juce::jlimit (0, 7, i);
    for (int k = 0; k < 8; ++k)
    {
        lfoHolders[(size_t) k].setVisible (k == lfoSel);
        lfoTabs[k]->setToggleState (k == lfoSel, juce::dontSendNotification);
    }
    editor->setLfo (lfoSel);
    editor->refresh();
    repaint();
}

void ModPage::stateChanged()
{
    editor->setLfo (lfoSel);
    editor->refresh();
}

void ModPage::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    envR = r.removeFromLeft (372);
    r.removeFromLeft (8);
    orbR = r.removeFromRight (392);
    r.removeFromRight (8);
    lfoR = r;

    {
        auto a = envR.reduced (10, 6);
        a.removeFromTop (22);
        auto tabs = a.removeFromTop (26);
        for (int i = 0; i < 4; ++i)
            envTabs[i]->setBounds (tabs.removeFromLeft (tabs.getWidth() / (4 - i)).reduced (2, 0));
        a.removeFromTop (6);
        auto knobsArea = a.removeFromBottom (170);
        envGraph = a.reduced (0, 4);
        for (auto& h : envHolders)
        {
            h.setBounds (knobsArea);
            auto k = h.getLocalBounds();
            auto r1 = k.removeFromTop (84);
            layoutRow (r1, { h.getChildComponent (0), h.getChildComponent (1), h.getChildComponent (2), h.getChildComponent (3), h.getChildComponent (4) }, 2);
            layoutRow (k.reduced (34, 0), { h.getChildComponent (5), h.getChildComponent (6), h.getChildComponent (7), h.getChildComponent (8) }, 2);
        }
    }
    {
        auto a = lfoR.reduced (10, 6);
        a.removeFromTop (22);
        auto tabs = a.removeFromTop (26);
        for (int i = 0; i < 8; ++i)
            lfoTabs[i]->setBounds (tabs.removeFromLeft (tabs.getWidth() / (8 - i)).reduced (2, 0));
        a.removeFromTop (6);
        auto tools = a.removeFromTop (26);
        shapeLib.setBounds (tools.removeFromLeft (170).reduced (0, 2));
        gridBox.setBounds (tools.removeFromRight (100).reduced (0, 2));
        a.removeFromTop (4);
        auto knobsArea = a.removeFromBottom (170);
        editor->setBounds (a.reduced (0, 2));
        for (auto& h : lfoHolders)
        {
            h.setBounds (knobsArea);
            auto k = h.getLocalBounds();
            auto top = k.removeFromTop (34);
            const int cw = top.getWidth() / 4;
            h.getChildComponent (0)->setBounds (top.removeFromLeft (cw).reduced (3, 5));
            h.getChildComponent (4)->setBounds (top.removeFromLeft (cw).reduced (3, 5));
            h.getChildComponent (1)->setBounds (top.removeFromLeft (cw).reduced (6, 6));
            h.getChildComponent (3)->setBounds (top.reduced (3, 5));
            layoutRow (k.reduced (0, 4), { h.getChildComponent (2), h.getChildComponent (5), h.getChildComponent (6),
                                           h.getChildComponent (7), h.getChildComponent (8) }, 2);
            h.getChildComponent (9)->setBounds (h.getChildComponent (2)->getBounds());   // Speed takes the place of Rate while synced
        }
    }
    {
        auto a = orbR.reduced (10, 6);
        a.removeFromTop (22);
        auto bottom = a.removeFromBottom (70);
        gravity->setBounds (bottom.removeFromLeft (72));
        placeCombo (gravityLockBox, nullptr, bottom.removeFromLeft (170).withTrimmedTop (16));
        const int h = (a.getHeight() - 9) / 4;
        for (int i = 0; i < 4; ++i)
        {
            auto c = juce::Rectangle<int> (a.getX(), a.getY() + i * (h + 3), a.getWidth(), h);
            orbView[(size_t) i] = c.removeFromLeft (h).reduced (4);
            auto& hh = orbHolders[(size_t) i];
            hh.setBounds (c);
            auto k = hh.getLocalBounds();
            auto top = k.removeFromTop (28);
            hh.getChildComponent (6)->setBounds (top.removeFromLeft (76).reduced (2, 5));
            hh.getChildComponent (7)->setBounds (top.removeFromRight (112).reduced (2, 3));
            hh.getChildComponent (5)->setBounds (top.removeFromRight (80).reduced (2, 3));
            layoutRow (k, { hh.getChildComponent (4), hh.getChildComponent (0), hh.getChildComponent (1), hh.getChildComponent (2), hh.getChildComponent (3) }, 0);
        }
    }
}

void ModPage::paint (juce::Graphics& g)
{
    const auto& t = theme();
    drawPanel (g, envR.toFloat(), "Envelopes");
    drawPanel (g, lfoR.toFloat(), "LFOs");
    drawPanel (g, orbR.toFloat(), "Orbits");
    g.setFont (Fonts::ui (13.0f));
    g.setColour (t.dim);
    g.drawText ("Env 1 shapes the amplitude", envR.reduced (13, 0).removeFromTop (27), juce::Justification::centredRight, false);
    g.drawText ("Double-click to add or remove points. Drag to bend.", lfoR.reduced (13, 0).removeFromTop (27),
                juce::Justification::centredRight, false);

    // envelope graph
    {
        const juce::String pre = "env" + juce::String (env + 1) + "_";
        const float dl = value (pre + "delay"), at = value (pre + "attack"), ho = value (pre + "hold"), de = value (pre + "decay");
        const float su = value (pre + "sustain"), re = value (pre + "release");
        const float ac = value (pre + "acurve"), dc = value (pre + "dcurve"), rc = value (pre + "rcurve");
        auto gr = envGraph.toFloat();
        drawWell (g, gr, 7.0f);
        auto in = gr.reduced (8.0f, 10.0f);
        const auto tw = [] (float s) { return std::sqrt (juce::jmax (0.0f, s)) + 0.04f; };
        const float wDl = dl > 0.0f ? tw (dl) : 0.0f, wAt = tw (at), wHo = ho > 0.0f ? tw (ho) : 0.0f, wDe = tw (de), wSu = 0.5f, wRe = tw (re);
        const float total = wDl + wAt + wHo + wDe + wSu + wRe;
        const float sx = in.getWidth() / total;
        juce::Path p;
        float x = in.getX();
        const auto Y = [&] (float v) { return in.getBottom() - v * in.getHeight(); };
        p.startNewSubPath (x, Y (0));
        x += wDl * sx;
        p.lineTo (x, Y (0));
        for (int k = 1; k <= 24; ++k)
        {
            const float tt = (float) k / 24.0f;
            p.lineTo (x + wAt * sx * tt, Y (std::pow (tt, std::exp2 (-ac * 2.0f))));
        }
        x += wAt * sx;
        x += wHo * sx;
        p.lineTo (x, Y (1));
        for (int k = 1; k <= 24; ++k)
        {
            const float tt = (float) k / 24.0f;
            p.lineTo (x + wDe * sx * tt, Y (su + (1.0f - su) * std::pow (1.0f - tt, std::exp2 (dc * 2.0f))));
        }
        x += wDe * sx;
        x += wSu * sx;
        p.lineTo (x, Y (su));
        for (int k = 1; k <= 24; ++k)
        {
            const float tt = (float) k / 24.0f;
            p.lineTo (x + wRe * sx * tt, Y (su * std::pow (1.0f - tt, std::exp2 (rc * 2.0f))));
        }
        juce::Path f (p);
        f.lineTo (in.getRight(), in.getBottom());
        f.lineTo (in.getX(), in.getBottom());
        f.closeSubPath();
        g.setColour (t.accent2.withAlpha (0.10f));
        g.fillPath (f);
        g.setColour (t.accent2);
        g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float lv = proc.engine.display.envValue[(size_t) env].load();
        g.setColour (t.accent.withAlpha (0.8f));
        g.drawHorizontalLine ((int) Y (lv), in.getX(), in.getRight());
    }

    // orbit diagrams
    for (int i = 0; i < 4; ++i)
    {
        const juce::String pre = "orb" + juce::String (i + 1) + "_";
        auto v = orbView[(size_t) i].toFloat();
        g.setColour (juce::Colours::white.withAlpha (t.light ? 0.6f : 0.05f));
        g.fillEllipse (v.translated (0.0f, 1.0f));
        g.setColour (t.bg);
        g.fillEllipse (v);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (v.reduced (0.5f), 1.0f);
        const float e = value (pre + "ecc"), incl = value (pre + "tilt") * 1.5707963f, size = value (pre + "size");
        const float sc = v.getWidth() * 0.5f / (1.0f + e) * 0.92f;
        const auto c = v.getCentre().translated (e * sc * 0.5f, 0.0f);
        juce::Path orbit;
        for (int k = 0; k <= 64; ++k)
        {
            const float E = juce::MathConstants<float>::twoPi * (float) k / 64.0f;
            const float x = (std::cos (E) - e) * sc, y = std::sqrt (1.0f - e * e) * std::sin (E) * std::sin (incl) * sc;
            if (k == 0) orbit.startNewSubPath (c.x + x, c.y - y); else orbit.lineTo (c.x + x, c.y - y);
        }
        g.setColour (t.accent2.withAlpha (0.35f));
        g.strokePath (orbit, juce::PathStrokeType (1.0f));
        const float mx = c.x + ox[(size_t) i] * sc, my = c.y - oy[(size_t) i] * sc;
        const float pr = juce::jmax (3.0f, size * sc);
        const auto drawMoon = [&]
        {
            g.setColour (t.accent2);
            g.fillEllipse (mx - 4.0f, my - 4.0f, 8.0f, 8.0f);
        };
        if (oz[(size_t) i] <= 0.0f) drawMoon();
        const float ecl = proc.engine.display.orbEclipse[(size_t) i].load();
        juce::ColourGradient pg (wellText(), c.x - pr * 0.4f, c.y - pr * 0.4f, wellText().withMultipliedBrightness (0.25f), c.x + pr, c.y + pr, true);
        g.setGradientFill (pg);
        g.fillEllipse (c.x - pr, c.y - pr, pr * 2.0f, pr * 2.0f);
        if (ecl > 0.01f)
        {
            g.setColour (t.accent.withAlpha (0.7f * ecl));
            g.drawEllipse (c.x - pr - 3.0f, c.y - pr - 3.0f, pr * 2.0f + 6.0f, pr * 2.0f + 6.0f, 1.5f);
        }
        if (oz[(size_t) i] > 0.0f) drawMoon();
        g.setColour (t.dim);
        g.setFont (Fonts::ui (13.0f));
        g.drawText ("Orb " + juce::String (i + 1), v.toNearestInt().removeFromTop (14), juce::Justification::centredLeft, false);
    }
    drawCaption (g, { orbR.getX() + 84, orbR.getBottom() - 74, 200, 16 }, "Orbital resonance");
}

void ModPage::refresh()
{
    Page::refresh();
    editor->refresh();
    const auto& d = proc.engine.display;
    bool orbitsMoved = false;
    for (int i = 0; i < 4; ++i)
    {
        const float x = d.orbX[(size_t) i].load(), y = d.orbY[(size_t) i].load(), z = d.orbZ[(size_t) i].load();
        if (std::abs (x - ox[(size_t) i]) + std::abs (y - oy[(size_t) i]) > 0.002f || (z > 0) != (oz[(size_t) i] > 0)) orbitsMoved = true;
        ox[(size_t) i] = x; oy[(size_t) i] = y; oz[(size_t) i] = z;
        // rate or division depending on sync
        auto& h = orbHolders[(size_t) i];
        const bool sync = value ("orb" + juce::String (i + 1) + "_sync") > 0.5f;
        h.getChildComponent (4)->setVisible (! sync);
        h.getChildComponent (5)->setVisible (sync);
    }
    for (int i = 0; i < 8; ++i)
    {
        auto& h = lfoHolders[(size_t) i];
        const bool sync = value ("lfo" + juce::String (i + 1) + "_sync") > 0.5f;
        h.getChildComponent (2)->setVisible (! sync);
        h.getChildComponent (9)->setVisible (sync);
        h.getChildComponent (3)->setVisible (sync);
    }
    if (orbitsMoved)
        for (auto& v : orbView) repaint (v.expanded (4));
    const juce::String pre = "env" + juce::String (env + 1) + "_";
    float h = d.envValue[(size_t) env].load() * 13.0f;
    for (auto* id : { "delay", "attack", "hold", "decay", "sustain", "release", "acurve", "dcurve", "rcurve" })
        h = h * 1.1f + value (pre + id);
    for (int i = 0; i < 4; ++i)
    {
        const juce::String op = "orb" + juce::String (i + 1) + "_";
        h += value (op + "ecc") * 3.0f + value (op + "tilt") * 5.0f + value (op + "size") * 7.0f;
    }
    if (h != lastEnvHash) { lastEnvHash = h; repaint (envGraph); for (auto& v : orbView) repaint (v.expanded (4)); }
}

// ============================================================================================
void MatrixPage::Row::resized()
{
    auto r = getLocalBounds().reduced (4, 3);
    r.removeFromLeft (30);
    src.setBounds (r.removeFromLeft (130));
    r.removeFromLeft (6);
    aux.setBounds (r.removeFromLeft (130));
    r.removeFromLeft (6);
    dest.setBounds (r.removeFromLeft (270));
    r.removeFromLeft (10);
    remove.setBounds (r.removeFromRight (26));
    r.removeFromRight (8);
    bipolar.setBounds (r.removeFromRight (58));
    r.removeFromRight (8);
    curve.setBounds (r.removeFromRight (150));
    r.removeFromRight (10);
    amount.setBounds (r);
}

void MatrixPage::Row::paint (juce::Graphics& g)
{
    const auto& t = theme();
    if (slot % 2)
    {
        g.setColour (t.text.withAlpha (t.light ? 0.04f : 0.025f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f, 1.0f), 5.0f);
    }
    g.setColour (t.dim);
    g.setFont (Fonts::mono (12.5f));
    g.drawText (juce::String (slot + 1), 4, 0, 26, getHeight(), juce::Justification::centred, false);
}

MatrixPage::MatrixPage (PlanetsProcessor& p) : Page (p)
{
    addAndMakeVisible (view);
    view.setViewedComponent (&list, false);
    view.setScrollBarsShown (true, false);
    const auto& names = ParamRegistry::modSourceNames();
    for (int i = 0; i < kNumSlots; ++i)
    {
        auto* r = rows.add (new Row());
        r->slot = i;
        list.addAndMakeVisible (r);
        for (auto* cb : { &r->src, &r->aux })
        {
            cb->addItem ("-", 1);
            for (int s = 1; s < names.size(); ++s) cb->addItem (names[s], s + 1);
            cb->onChange = [this, i] { pushRow (i); };
            r->addAndMakeVisible (*cb);
        }
        r->aux.setTooltip ("Scale this routing by a second source (via)");
        r->dest.onClick = [this, i] { chooseDest (i); };
        r->addAndMakeVisible (r->dest);
        for (auto* s : { &r->amount, &r->curve })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal);
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
            s->setRange (-1.0, 1.0, 0.001);
            s->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
            s->valueFromTextFunction = [] (const juce::String& txt) { return txt.retainCharacters ("-0123456789.").getDoubleValue() / 100.0; };
            s->setDoubleClickReturnValue (true, 0.0);
            s->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            s->updateText();
            s->onValueChange = [this, i] { pushRow (i); };
            r->addAndMakeVisible (*s);
        }
        r->curve.setTooltip ("Response curve of the source");
        r->bipolar.setButtonText ("Bi");
        r->bipolar.setTooltip ("Bipolar: the source swings both ways around the knob position");
        r->bipolar.onClick = [this, i] { pushRow (i); };
        r->addAndMakeVisible (r->bipolar);
        r->remove.onClick = [this, i] { proc.engine.matrix.remove (i); rebuild(); };
        r->addAndMakeVisible (r->remove);
    }
    clearAll.onClick = [this] { proc.engine.matrix.clear(); rebuild(); };
    addAndMakeVisible (clearAll);
    rebuild();
}

void MatrixPage::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    auto head = r.removeFromTop (54);
    clearAll.setBounds (head.removeFromRight (110).removeFromTop (26).translated (-8, 4));
    view.setBounds (r.reduced (6));
    list.setBounds (0, 0, view.getWidth() - view.getScrollBarThickness(), kNumSlots * 32);
    for (int i = 0; i < kNumSlots; ++i)
        rows[i]->setBounds (0, i * 32, list.getWidth(), 32);
}

void MatrixPage::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (8, 6);
    drawPanel (g, r.toFloat(), "Modulation matrix");
    auto h = r.reduced (6, 0).withTrimmedTop (30).withHeight (20);
    h.removeFromLeft (38);
    drawCaption (g, h.removeFromLeft (136), "Source");
    drawCaption (g, h.removeFromLeft (136), "Via");
    drawCaption (g, h.removeFromLeft (280), "Destination");
    drawCaption (g, h.removeFromLeft (200), "Amount");
    {
        const int right = view.getX() + list.getWidth() - 4;
        const int biX = right - 26 - 8 - 58, curveX = biX - 8 - 150;
        drawCaption (g, { curveX, h.getY(), 150, h.getHeight() }, "Curve");
        drawCaption (g, { biX, h.getY(), 58, h.getHeight() }, "Bipolar");
    }
    g.setFont (Fonts::ui (13.0f));
    g.setColour (theme().dim);
    g.drawText ("Open Mod sources to drag a source onto a knob, or pick one here.", r.reduced (14, 6).removeFromTop (22).withTrimmedRight (130),
                juce::Justification::centredRight, false);
}

void MatrixPage::rebuild()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    auto& m = proc.engine.matrix;
    const auto& reg = ParamRegistry::get();
    for (int i = 0; i < kNumSlots; ++i)
    {
        auto* r = rows[i];
        const auto s = m.get (i);
        const bool used = m.isUsed (i);
        r->src.setSelectedId (s.src + 1, juce::dontSendNotification);
        r->aux.setSelectedId (s.aux + 1, juce::dontSendNotification);
        r->dest.setButtonText (s.dest >= 0 ? reg.def (s.dest).name : juce::String ("choose destination"));
        r->amount.setValue (s.amount, juce::dontSendNotification);
        r->curve.setValue (s.curve, juce::dontSendNotification);
        r->bipolar.setToggleState (s.bipolar, juce::dontSendNotification);
        r->setAlpha (used || s.src != msNone || s.dest >= 0 ? 1.0f : 0.55f);
    }
    seenVersion = m.version.load();
    Page::refresh();
}

void MatrixPage::pushRow (int slot)
{
    if (updating) return;
    auto* r = rows[slot];
    auto m = proc.engine.matrix.get (slot);
    m.src = juce::jmax (0, r->src.getSelectedId() - 1);
    m.aux = juce::jmax (0, r->aux.getSelectedId() - 1);
    m.amount = (float) r->amount.getValue();
    m.curve = (float) r->curve.getValue();
    m.bipolar = r->bipolar.getToggleState();
    proc.engine.matrix.set (slot, m);
    seenVersion = proc.engine.matrix.version.load();
    r->setAlpha (1.0f);
}

void MatrixPage::chooseDest (int slot)
{
    const auto& reg = ParamRegistry::get();
    juce::PopupMenu menu;
    juce::String group;
    juce::PopupMenu sub;
    for (int i = 0; i < reg.size(); ++i)
    {
        const auto& d = reg.def (i);
        if (! d.modulatable) continue;
        if (d.group != group)
        {
            if (group.isNotEmpty()) menu.addSubMenu (group, sub);
            sub = juce::PopupMenu();
            group = d.group;
        }
        sub.addItem (i + 1, d.name);
    }
    if (group.isNotEmpty()) menu.addSubMenu (group, sub);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rows[slot]->dest), [this, slot] (int res)
    {
        if (res <= 0) return;
        auto m = proc.engine.matrix.get (slot);
        m.dest = res - 1;
        if (m.src == msNone) m.src = msLfo1;
        if (m.amount == 0.0f) m.amount = 0.3f;
        proc.engine.matrix.set (slot, m);
        rebuild();
    });
}

void MatrixPage::refresh()
{
    for (auto* row : rows)
        for (auto* control : { &row->amount, &row->curve })
            if (control->findColour (juce::Slider::textBoxTextColourId) != theme().text
                || ! control->isColourSpecified (juce::Slider::textBoxTextColourId))
                control->setColour (juce::Slider::textBoxTextColourId, theme().text);
    if (proc.engine.matrix.version.load() != seenVersion) rebuild();
}

// ============================================================================================
void FxPage::FxPanel::paint (juce::Graphics& g)
{
    const auto& t = theme();
    drawPanel (g, getLocalBounds().toFloat().reduced (0.0f, 3.0f), {}, true);
    g.setFont (Fonts::ui (14.0f, true));
    g.setColour (t.text);
    g.drawText (sentenceCase (ParamRegistry::fxNames()[fx]), 50, 7, 200, 22, juce::Justification::centredLeft, false);
}

namespace { constexpr int kFxRow = 84; }

void FxPage::FxPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto head = r.removeFromTop (24);
    if (on != nullptr) on->setBounds (head.removeFromLeft (34).withSizeKeepingCentre (34, 18));
    if (add != nullptr) add->setBounds (head.removeFromRight (96).withSizeKeepingCentre (96, 20));
    head.removeFromRight (8);
    if (chain != nullptr) chain->setBounds (head.removeFromRight (84).withSizeKeepingCentre (84, 20));
    int x = r.getX(), y = r.getY();
    for (auto& control : controls)
    {
        if (! control.c->isVisible()) continue;
        if (x + control.width > r.getRight() && x > r.getX()) { x = r.getX(); y += kFxRow; }
        const juce::Rectangle<int> cell (x, y, control.width, kFxRow - 4);
        if (dynamic_cast<Knob*> (control.c) != nullptr) control.c->setBounds (cell);
        else control.c->setBounds (cell.withSizeKeepingCentre (control.width - 8, 22));
        x += control.width;
    }
}

int FxPage::FxPanel::arrange (const FxPage& page, int width)
{
    int x = 0, count = 1;
    for (auto& control : controls)
    {
        const bool shown = page.wanted (fx, control.id);
        control.c->setVisible (shown);
        if (! shown) continue;
        if (x + control.width > width - 20 && x > 0) { x = 0; ++count; }
        x += control.width;
    }
    return 32 + count * kFxRow;
}

/** Controls that do nothing in the current mode stay out of the way. */
bool FxPage::wanted (int fx, const juce::String& id) const
{
    const auto pre = "fx_" + ParamRegistry::fxIds()[fx] + "_";
    const auto key = id.substring (pre.length());
    if (fxBase (fx) == fxOtt)
    {
        const bool adjustable = value (pre + "mode") > 0.5f;
        if (key == "thresh" || key == "tlow" || key == "thigh" || key == "range" || key == "attack" || key == "release") return adjustable;
        if (key == "time") return ! adjustable;
    }
    if (fxBase (fx) == fxEq && (key.startsWith ("a_") || key.startsWith ("b_")) && ! key.endsWith ("type"))
    {
        const int type = (int) value (pre + key.substring (0, 2) + "type");
        return type > 0 && (type < 3 || ! key.endsWith ("gain"));
    }
    if (fxBase (fx) == fxDelay || fxBase (fx) == fxRedshift)
    {
        const bool sync = value (pre + "sync") > 0.5f;
        if (key == "div") return sync;
        if (key == "time") return ! sync;
    }
    return true;
}

bool FxPage::usesChains() const
{
    const auto& reg = ParamRegistry::get();
    for (int f = 0; f < kNumFx; ++f)
        if (isOn (f) && value (reg.def (reg.idx().fx[(size_t) f].chain).id) > 0.5f) return true;
    for (auto& row : sends.rows)
        if (value (row.on) > 0.5f)
            for (auto* k : row.knobs)
                if (const float v = value (ParamRegistry::get().def (k->paramIndex()).id); k == row.knobs.getFirst() ? v < 1.0f : v > 0.0f) return true;
    return false;
}

int64_t FxPage::shape() const
{
    uint64_t h = 1469598103934665603ull;
    const auto mix = [&h] (bool b) { h = (h ^ (b ? 2u : 1u)) * 1099511628211ull; };
    for (int f = 0; f < kNumFx; ++f)
    {
        mix (isOn (f));
        if (isOn (f))
            for (auto& control : panels[(size_t) f]->controls) mix (wanted (f, control.id));
    }
    mix (usesChains());
    for (auto& row : sends.rows) mix (value (row.on) > 0.5f);
    return (int64_t) h;
}

int FxPage::SendsPanel::arrange (const FxPage& page, int width)
{
    int count = 0;
    for (auto& row : rows)
    {
        row.shown = page.value (row.on) > 0.5f;
        row.r = {};
        for (auto* k : row.knobs) k->setVisible (row.shown);
        if (! row.shown) continue;
        const int w = (width - 20) / 2;
        row.r = { 10 + (count % 2) * w, 30 + (count / 2) * kFxRow, w, kFxRow };
        auto cells = row.r.withTrimmedLeft (90);
        for (auto* k : row.knobs) k->setBounds (cells.removeFromLeft (74).withTrimmedBottom (4));
        ++count;
    }
    return count == 0 ? 0 : 32 + ((count + 1) / 2) * kFxRow;
}

void FxPage::SendsPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat().reduced (0.0f, 3.0f), "Sends", true);
    g.setFont (Fonts::ui (15.0f));
    g.setColour (theme().text);
    for (auto& row : rows)
        if (row.shown) g.drawText (row.name, row.r.withTrimmedLeft (6).withWidth (84), juce::Justification::centredLeft, false);
}

FxPage::FxPage (PlanetsProcessor& p) : Page (p)
{
    const auto& reg = ParamRegistry::get();
    const auto& ix = reg.idx();
    addAndMakeVisible (view);
    view.setViewedComponent (&rack, false);
    view.setScrollBarsShown (true, false);
    for (int f = 0; f < kNumFx; ++f)
    {
        const auto& fi = ix.fx[(size_t) f];
        rowSwitch[(size_t) f] = &addSwitch (*this, reg.def (fi.on).id);
        auto* panel = new FxPanel();
        owned.add (panel);
        panels[(size_t) f] = panel;
        panel->fx = f;
        panel->on = &addSwitch (*panel, reg.def (fi.on).id);
        const int prefix = ParamRegistry::fxPrefix (f).length();
        for (int k = 0; k < fi.numP; ++k)
        {
            const auto& d = reg.def (fi.p[(size_t) k]);
            const juce::String lbl = d.name.substring (prefix);
            if (d.kind == PKind::Choice) panel->controls.push_back ({ &addChoice (*panel, d.id), d.id, 130 });
            else if (d.kind == PKind::Bool) panel->controls.push_back ({ &addSwitch (*panel, d.id, lbl), d.id, 100 });
            else panel->controls.push_back ({ &addKnob (*panel, d.id, lbl), d.id, 70 });
        }
        if (fi.mix >= 0) panel->controls.push_back ({ &addKnob (*panel, reg.def (fi.mix).id, "Mix"), reg.def (fi.mix).id, 70 });
        panel->chain = &addChoice (*panel, reg.def (fi.chain).id);
        panel->chain->setTooltip ("Main processes the whole sound. A and B run beside it and process what the sources send them.");

        bool hasCopies = false;
        for (int c = kNumFxFirst; c < kNumFx; ++c) hasCopies = hasCopies || (fxBase (c) == fxBase (f) && c != fxTone);
        if (hasCopies)
        {
            panel->add = std::make_unique<juce::TextButton> ("Add another");
            panel->add->setTooltip ("Adds a second copy of this effect right after it");
            panel->add->onClick = [this, f] { duplicate (f); };
            panel->addAndMakeVisible (*panel->add);
        }
        rack.addChildComponent (panel);
    }
    for (const auto& [id, name] : { std::pair<const char*, const char*> { "oscA", "Osc A" }, { "oscB", "Osc B" }, { "oscC", "Osc C" }, { "oscD", "Osc D" },
                                    { "sub", "Sub" }, { "noise", "Noise" }, { "filt1", "Filter 1" }, { "filt2", "Filter 2" }, { "filt3", "Filter 3" } })
    {
        const juce::String pre = juce::String (id) + "_";
        SendsPanel::Row row { name, pre + "on", { &addKnob (sends, pre + "main", "Main"), &addKnob (sends, pre + "send_a", "Chain A"),
                                                  &addKnob (sends, pre + "send_b", "Chain B") }, {}, false };
        if (reg.find (pre + "split") >= 0) row.knobs.add (&addKnob (sends, pre + "split", "To filter 2"));
        sends.rows.push_back (std::move (row));
    }
    rack.addChildComponent (sends);
    lastOrder.fill (-1);
}

bool FxPage::isOn (int fx) const
{
    const auto& reg = ParamRegistry::get();
    return value (reg.def (reg.idx().fx[(size_t) fx].on).id) > 0.5f;
}

void FxPage::duplicate (int fx)
{
    int copy = -1;
    for (int c = kNumFxFirst; c < kNumFx && copy < 0; ++c)
        if (fxBase (c) == fxBase (fx) && c != fx && ! isOn (c)) copy = c;
    if (copy < 0) return;

    const auto& reg = ParamRegistry::get();
    auto set = [&] (int index, float plain)
    {
        if (auto* p = proc.apvts.getParameter (reg.def (index).id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
            p->endChangeGesture();
        }
    };
    const auto& from = reg.idx().fx[(size_t) fx];
    const auto& to = reg.idx().fx[(size_t) copy];
    for (int k = 0; k < std::min (from.numP, to.numP); ++k) set (to.p[(size_t) k], value (reg.def (from.p[(size_t) k]).id));
    if (from.mix >= 0 && to.mix >= 0) set (to.mix, value (reg.def (from.mix).id));
    set (to.on, 1.0f);

    const auto order = proc.engine.fx.getOrder();
    const int at = (int) (std::find (order.begin(), order.end(), fx) - order.begin());
    const int now = (int) (std::find (order.begin(), order.end(), copy) - order.begin());
    proc.engine.fx.move (now, now > at ? at + 1 : at);
    layoutRack();
}

void FxPage::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    listR = r.removeFromLeft (250);
    r.removeFromLeft (8);
    rackR = r;
    view.setBounds (rackR);
    layoutRack();
}

void FxPage::layoutRack()
{
    const auto order = proc.engine.fx.getOrder();
    auto a = listR.reduced (8, 4);
    a.removeFromTop (24);
    rows.clear();
    for (int pos = 0; pos < kNumFx; ++pos)
        if (order[(size_t) pos] < kNumFxFirst || isOn (order[(size_t) pos])) rows.push_back (pos);
    const int rh = juce::jmin (30, a.getHeight() / juce::jmax (1, (int) rows.size()));
    for (auto* s : rowSwitch) s->setVisible (false);
    for (auto& r : rowR) r = {};
    for (int row = 0; row < (int) rows.size(); ++row)
    {
        const int pos = rows[(size_t) row], f = order[(size_t) pos];
        rowR[(size_t) pos] = { a.getX(), a.getY() + row * rh, a.getWidth(), rh };
        rowSwitch[(size_t) f]->setVisible (true);
        rowSwitch[(size_t) f]->setBounds (rowR[(size_t) pos].withTrimmedLeft (22).withWidth (34).withSizeKeepingCentre (34, 16));
    }
    int y = 0;
    const int w = view.getWidth() - view.getScrollBarThickness();
    sends.setVisible (usesChains());
    if (sends.isVisible())
    {
        const int h = sends.arrange (*this, w);
        sends.setBounds (0, y, w, h);
        y += h;
    }
    for (int pos = 0; pos < kNumFx; ++pos)
    {
        const int f = order[(size_t) pos];
        auto* panel = panels[(size_t) f];
        const bool on = isOn (f);
        panel->setVisible (on);
        if (on)
        {
            const int h = panel->arrange (*this, w);
            panel->setBounds (0, y, w, h);
            panel->resized();
            y += h;
        }
        lastOn[(size_t) f] = on;
    }
    rack.setSize (w, juce::jmax (y, 10));
    lastOrder = order;
    lastShape = shape();
    repaint();
}

void FxPage::paint (juce::Graphics& g)
{
    const auto& t = theme();
    drawPanel (g, listR.toFloat(), "FX chain");
    const auto order = proc.engine.fx.getOrder();
    for (int pos : rows)
    {
        const int f = order[(size_t) pos];
        auto r = rowR[(size_t) pos];
        if (pos == dragTo && dragFrom >= 0)
        {
            g.setColour (t.accent);
            g.fillRect (r.getX(), dragTo > dragFrom ? r.getBottom() - 2 : r.getY(), r.getWidth(), 2);
        }
        if (pos == dragFrom)
        {
            g.setColour (t.text.withAlpha (0.07f));
            g.fillRoundedRectangle (r.toFloat(), 5.0f);
        }
        g.setColour (t.dim);
        for (int k = 0; k < 3; ++k)
            g.fillRect (r.getX() + 4, r.getCentreY() - 3 + k * 3, 10, 1);
        const bool on = lastOn[(size_t) f];
        g.setColour (on ? t.text : t.dim);
        g.setFont (Fonts::ui (r.getHeight() < 22 ? 13.0f : 15.0f));
        g.drawText (sentenceCase (ParamRegistry::fxNames()[f]), r.withTrimmedLeft (64), juce::Justification::centredLeft, false);
        const float act = juce::jlimit (0.0f, 1.0f, proc.engine.fx.activity[(size_t) f].load() * 2.0f);
        drawLed (g, { (float) r.getRight() - 12.0f, (float) r.getCentreY() }, 2.5f, on ? act : 0.0f);
    }
    const int used = rack.getHeight() <= 10 ? 0 : rack.getHeight();
    if (rackR.getHeight() - used > 60)
    {
        g.setColour (t.dim);
        g.setFont (Fonts::ui (15.0f));
        g.drawText ("Enable effects on the left. Drag a handle to reorder them.",
                    rackR.withTrimmedTop (used), juce::Justification::centred, false);
    }
}

void FxPage::refresh()
{
    Page::refresh();
    const auto order = proc.engine.fx.getOrder();
    if (order != lastOrder || shape() != lastShape) layoutRack();
    else repaint (listR);
}

void FxPage::mouseDown (const juce::MouseEvent& e)
{
    dragFrom = dragTo = -1;
    for (int pos : rows)
        if (rowR[(size_t) pos].contains (e.getPosition()) && (e.x <= rowR[(size_t) pos].getX() + 18 || e.x > rowR[(size_t) pos].getX() + 58)) dragFrom = pos;
    if (dragFrom >= 0)
    {
        // clicking a name scrolls the rack to its panel
        const int f = proc.engine.fx.getOrder()[(size_t) dragFrom];
        if (panels[(size_t) f]->isVisible()) view.setViewPosition (0, panels[(size_t) f]->getY());
    }
}

void FxPage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0) return;
    for (int pos : rows)
        if (rowR[(size_t) pos].contains (juce::Point<int> (rowR[(size_t) pos].getCentreX(), e.y))) dragTo = pos;
    repaint (listR);
}

void FxPage::mouseUp (const juce::MouseEvent&)
{
    if (dragFrom >= 0 && dragTo >= 0 && dragFrom != dragTo)
    {
        proc.engine.fx.move (dragFrom, dragTo);
        layoutRack();
    }
    dragFrom = dragTo = -1;
    repaint (listR);
}

// ============================================================================================
GlobalPage::GlobalPage (PlanetsProcessor& p) : Page (p)
{
    addAndMakeVisible (arpH);
    addAndMakeVisible (voiceH);
    addAndMakeVisible (masterH);
    addSwitch (arpH, "arp_on", "ARP");          // 0
    addChoice (arpH, "arp_mode");               // 1
    addChoice (arpH, "arp_rate");               // 2
    addChoice (arpH, "arp_vel");                // 3
    addSwitch (arpH, "arp_hold", "HOLD");       // 4
    addKnob (arpH, "arp_oct", "Octaves");       // 5
    addKnob (arpH, "arp_gate", "Gate");         // 6
    addKnob (arpH, "arp_swing", "Swing");       // 7

    addKnob (voiceH, "poly", "Voices");         // 0
    addSwitch (voiceH, "mono", "MONO");         // 1
    addSwitch (voiceH, "legato", "LEGATO");     // 2
    addKnob (voiceH, "glide", "Glide");         // 3
    addChoice (voiceH, "glide_mode");           // 4
    addKnob (voiceH, "pb_up", "Bend Up");       // 5
    addKnob (voiceH, "pb_down", "Bend Down");   // 6
    addKnob (voiceH, "vel_sens", "Velocity");   // 7
    addKnob (voiceH, "analog", "Analog");       // 8
    addKnob (voiceH, "tune", "Tune");           // 9
    addSwitch (voiceH, "osc_fine", "FULL RANGE"); // 10

    addKnob (masterH, "master", "Master");      // 0
    addSwitch (masterH, "limiter", "LIMITER");  // 1
    for (int i = 0; i < kNumMacros; ++i)
        addKnob (masterH, "macro" + juce::String (i + 1), "Macro " + juce::String (i + 1));  // 2..9

    // the resonant body every voice plays into
    addAndMakeVisible (bodyH);
    addSwitch (bodyH, "body_on", "Body");       // 0
    addChoice (bodyH, "body_type");             // 1
    addChoice (bodyH, "body_tune");             // 2
    addChoice (bodyH, "body_root");             // 3
    addChoice (bodyH, "body_scale");            // 4
    addKnob (bodyH, "body_feed", "Feed");       // 5
    addKnob (bodyH, "body_decay", "Memory");    // 6
    addKnob (bodyH, "body_bright", "Brightness"); // 7
    addKnob (bodyH, "body_bloom", "Bloom");     // 8
    addKnob (bodyH, "body_width", "Width");     // 9
    addKnob (bodyH, "body_mix", "Mix");         // 10
    strings = std::make_unique<BodyStrings> (p);
    bodyH.addAndMakeVisible (*strings);
}

GlobalPage::~GlobalPage() = default;

void GlobalPage::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    auto top = r.removeFromTop (r.getHeight() / 2 - 4);
    r.removeFromTop (8);
    arpR = top.removeFromLeft (top.getWidth() / 2 - 4);
    top.removeFromLeft (8);
    voiceR = top;
    masterR = r.removeFromLeft (r.getWidth() / 2 - 4);
    r.removeFromLeft (8);
    bodyR = r;

    arpH.setBounds (arpR.reduced (10, 6).withTrimmedTop (24));
    {
        auto a = arpH.getLocalBounds();
        auto row = a.removeFromTop (34);
        arpH.getChildComponent (0)->setBounds (row.removeFromLeft (90).reduced (2, 6));
        arpH.getChildComponent (4)->setBounds (row.removeFromLeft (90).reduced (2, 6));
        const int cw = row.getWidth() / 3;
        arpH.getChildComponent (1)->setBounds (row.removeFromLeft (cw).reduced (3, 5));
        arpH.getChildComponent (2)->setBounds (row.removeFromLeft (cw).reduced (3, 5));
        arpH.getChildComponent (3)->setBounds (row.reduced (3, 5));
        layoutRow (a.removeFromTop (90).reduced (60, 0), { arpH.getChildComponent (5), arpH.getChildComponent (6), arpH.getChildComponent (7) }, 10);
        macroR = a.translated (arpH.getX(), arpH.getY());
    }
    voiceH.setBounds (voiceR.reduced (10, 6).withTrimmedTop (24));
    {
        auto a = voiceH.getLocalBounds();
        auto row = a.removeFromTop (34);
        voiceH.getChildComponent (1)->setBounds (row.removeFromLeft (100).reduced (2, 6));
        voiceH.getChildComponent (2)->setBounds (row.removeFromLeft (110).reduced (2, 6));
        voiceH.getChildComponent (10)->setBounds (row.removeFromLeft (130).reduced (2, 6));
        voiceH.getChildComponent (4)->setBounds (row.removeFromRight (130).reduced (3, 5));
        auto k1 = a.removeFromTop (a.getHeight() / 2);
        layoutRow (k1, { voiceH.getChildComponent (0), voiceH.getChildComponent (3), voiceH.getChildComponent (5), voiceH.getChildComponent (6) }, 4);
        layoutRow (a, { voiceH.getChildComponent (7), voiceH.getChildComponent (8), voiceH.getChildComponent (9) }, 4);
    }
    masterH.setBounds (masterR.reduced (10, 6).withTrimmedTop (24));
    {
        auto a = masterH.getLocalBounds();
        auto left = a.removeFromLeft (120);
        masterH.getChildComponent (0)->setBounds (left.removeFromTop (110).reduced (6));
        masterH.getChildComponent (1)->setBounds (left.removeFromTop (30).reduced (6, 4));
        auto k1 = a.removeFromTop (a.getHeight() / 2);
        layoutRow (k1, { masterH.getChildComponent (2), masterH.getChildComponent (3), masterH.getChildComponent (4), masterH.getChildComponent (5) }, 2);
        layoutRow (a, { masterH.getChildComponent (6), masterH.getChildComponent (7), masterH.getChildComponent (8), masterH.getChildComponent (9) }, 2);
    }
    bodyH.setBounds (bodyR.reduced (10, 6).withTrimmedTop (24));
    {
        auto a = bodyH.getLocalBounds();
        auto row = a.removeFromTop (34);
        bodyH.getChildComponent (0)->setBounds (row.removeFromLeft (84).reduced (2, 6));
        const int cw = row.getWidth() / 4;
        for (int i = 1; i <= 4; ++i)
            bodyH.getChildComponent (i)->setBounds ((i < 4 ? row.removeFromLeft (cw) : row).reduced (3, 5));
        auto knobsRow = a.removeFromBottom (80);
        layoutRow (knobsRow, { bodyH.getChildComponent (5), bodyH.getChildComponent (6), bodyH.getChildComponent (7),
                               bodyH.getChildComponent (8), bodyH.getChildComponent (9), bodyH.getChildComponent (10) }, 2);
        strings->setBounds (a.reduced (2, 4));
    }
}

void GlobalPage::paint (juce::Graphics& g)
{
    const auto& t = theme();
    drawPanel (g, arpR.toFloat(), "Arpeggiator");
    drawPanel (g, voiceR.toFloat(), "Voice");
    drawPanel (g, masterR.toFloat(), "Master and macros");
    drawPanel (g, bodyR.toFloat(), "Resonant body");

    // how many voices are sounding (was under the old output scope)
    g.setColour (t.dim);
    g.setFont (Fonts::ui (13.0f));
    g.drawText (juce::String (shownVoices) + (shownVoices == 1 ? " voice playing" : " voices playing"),
                voiceR.reduced (13, 0).removeFromTop (27), juce::Justification::centredRight, false);

    // arp step preview: gate length and swing
    {
        auto a = macroR.toFloat().reduced (8.0f, 10.0f);
        const float gate = value ("arp_gate"), swing = value ("arp_swing");
        const bool on = value ("arp_on") > 0.5f;
        const int steps = 16;
        const float sw = a.getWidth() / (float) steps;
        for (int s = 0; s < steps; ++s)
        {
            const float off = (s % 2 == 1) ? swing * sw * 0.5f : 0.0f;
            const float h = a.getHeight() * (0.45f + 0.5f * (float) ((s * 7) % 5) / 4.0f);
            auto b = juce::Rectangle<float> (a.getX() + (float) s * sw + off, a.getBottom() - h, juce::jmax (2.0f, sw * gate - 2.0f), h);
            g.setColour ((on ? t.text : t.dim).withAlpha (0.18f + 0.6f * (float) ((s * 7) % 5) / 4.0f));
            g.fillRoundedRectangle (b, 2.0f);
        }
    }
}

void GlobalPage::refresh()
{
    Page::refresh();
    strings->refresh();
    repaint (macroR);
    const int nv = proc.engine.display.voices.load();
    if (nv != shownVoices) { shownVoices = nv; repaint (voiceR.withHeight (27)); }
}
} // namespace planets
