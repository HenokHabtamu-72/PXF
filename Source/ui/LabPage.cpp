#include "LabPage.h"
#include "../PluginProcessor.h"
#include "../engine/AudioImport.h"

namespace planets
{
namespace
{
constexpr int leftX = 10, leftW = 478;
const juce::Rectangle<int> evolveArea { leftX, 6, leftW, 146 }, morphArea { leftX, 160, leftW, 262 };
constexpr int matchY = 430;

juce::String letter (int slot) { return juce::String::charToString ((juce::juce_wchar) ('A' + slot)); }

juce::Array<juce::File> audioFiles (const juce::StringArray& paths)
{
    juce::Array<juce::File> files;
    for (auto& p : paths)
        if (AudioImport::acceptsDrop ({ p })) files.add (juce::File (p));
    return files;
}
}

LabPage::LabPage (PlanetsProcessor& processor) : Page (processor), session (processor.lab)
{
    for (auto* button : { &evolve, &match, &stop, &save, &clearList })
    {
        addAndMakeVisible (*button);
        setButtonStyle (*button, ButtonStyle::key);
    }
    for (int i = 0; i < numSlots; ++i)
    {
        auto* cap = captures.add (new juce::TextButton ("Capture"));
        auto* pick = chooses.add (new juce::TextButton ("Choose"));
        auto* wipe = clears.add (new juce::TextButton ("x"));
        cap->setTooltip ("Keep the sound you hear now in " + letter (i));
        pick->setTooltip ("Pick a preset or audio files for " + letter (i));
        wipe->setTooltip ("Clear " + letter (i));
        wipe->setTitle ("Clear " + letter (i));
        cap->onClick = [this, i] { capture (i); };
        pick->onClick = [this, i] { choose (i); };
        wipe->onClick = [this, i] { hoverSlot (-1); notice.clear(); session.clearSlot (i); updateControls(); };
        for (auto* b : { cap, pick }) setButtonStyle (*b, ButtonStyle::key);
        setButtonStyle (*wipe, ButtonStyle::icon);
        for (auto* b : { cap, pick, wipe }) addAndMakeVisible (b);
    }
    addAndMakeVisible (matchClear);
    setButtonStyle (matchClear, ButtonStyle::icon);
    matchClear.setTitle ("Clear the matched sound");
    matchClear.setTooltip ("Clear this sound and its results");
    matchClear.onClick = [this] { hoverResult (-1); session.clearResults(); updateControls(); };
    clearList.setTooltip ("Empty the list. The sound you hear stays.");
    clearList.onClick = matchClear.onClick;

    for (auto* slider : { &amount, &seed, &mix })
    {
        addAndMakeVisible (*slider);
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider->setRange (0, 100, 1);
        slider->onValueChange = [this] { repaint(); };
    }
    amount.setValue (32);
    seed.setRange (1, 9999, 1);
    seed.setValue (41);
    mix.setRange (0, 1, .005);
    mix.setTooltip ("Blend from one filled slot to the next");
    mix.onValueChange = [this]
    {
        session.mix = (float) mix.getValue();
        if (session.filledSlots().size() > 1) apply (session.blend());
        session.selected = -1;
        repaint();
    };
    evolve.onClick = [this] { evolveCurrent(); };
    stop.onClick = [this] { session.cancelAll(); updateControls(); };
    match.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Match a sound", juce::File(), AudioImport::fileFilter);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                if (fc.getResult().existsAsFile()) { session.match (fc.getResult(), current()); updateControls(); }
            });
    };
    save.onClick = [this]
    {
        auto p = current();
        const auto base = p.name;
        for (int i = 2; PresetLibrary::userPresetFile (p.name).existsAsFile(); ++i)
            p.name = base + " " + juce::String (i);
        juce::String error;
        notice = PresetLibrary::saveUserPreset (p, error) ? "Saved " + p.name : error;
        repaint();
    };
    session.poll();
    updateControls();
}

LabPage::~LabPage() { hoverResult (-1); }

// --------------------------------------------------------------------------------------------
Preset LabPage::current() const { return proc.captureState (proc.currentPresetName, proc.currentPresetCategory); }

void LabPage::apply (const Preset& p)
{
    proc.preview.stop();
    proc.applyPreset (p);
    proc.currentFactoryIndex = -1;
}

void LabPage::capture (int slot)
{
    notice.clear();
    session.put (slot, current());
    if (const float at = session.positionOf (slot); at >= 0) session.mix = at;
    updateControls();
}

/** Plays a slot again: the way back to a captured sound. */
void LabPage::load (int slot)
{
    if (! session.slot (slot).filled) { choose (slot); return; }
    session.mix = session.positionOf (slot);
    session.selected = -1;
    apply (session.slot (slot).sound);
    updateControls();
}

void LabPage::choose (int slot)
{
    hoverSlot (-1);
    struct Library
    {
        SoundPacks packs;
        std::vector<Preset> user;
        std::vector<const Preset*> sounds;
    };
    auto library = std::make_shared<Library>();
    library->packs = PresetLibrary::packs (PresetLibrary::packFolder());
    library->user = PresetLibrary::loadUserPresets();
    juce::PopupMenu menu;
    static constexpr int firstSound = 10;
    const auto addBank = [&] (const juce::String& name, const std::vector<Preset>& sounds)
    {
        if (sounds.empty()) return;
        juce::PopupMenu bank;
        for (auto& category : PresetLibrary::categories())
        {
            juce::PopupMenu list;
            for (auto& p : sounds)
                if (p.category == category)
                {
                    library->sounds.push_back (&p);
                    list.addItem (firstSound + (int) library->sounds.size() - 1, p.name);
                }
            if (list.getNumItems() > 0) bank.addSubMenu (category, list);
        }
        menu.addSubMenu (name, bank);
    };
    menu.addItem (1, "Audio files...");
    menu.addSeparator();
    addBank ("Planets", PresetLibrary::factory());
    for (auto& pack : library->packs) addBank (pack->label(), pack->sounds);
    addBank ("User", library->user);
    juce::Component::SafePointer<LabPage> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (chooses[slot]), [safe, library, slot] (int result)
    {
        if (safe == nullptr || result == 0) return;
        safe->notice.clear();
        if (result == 1)
        {
            safe->chooser = std::make_unique<juce::FileChooser> ("Sounds to morph", juce::File(), AudioImport::fileFilter);
            safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                            | juce::FileBrowserComponent::canSelectMultipleItems,
                [safe, slot] (const juce::FileChooser& fc)
                {
                    if (safe == nullptr || fc.getResults().isEmpty()) return;
                    safe->session.fillFrom (fc.getResults(), slot, safe->current());
                    safe->updateControls();
                });
            return;
        }
        if (const auto index = (size_t) (result - firstSound); index < library->sounds.size())
        {
            safe->session.put (slot, *library->sounds[index]);
            safe->updateControls();
        }
    });
}

void LabPage::evolveCurrent()
{
    hoverResult (-1);
    session.evolve (current(), (float) amount.getValue() * .01f, (uint32_t) seed.getValue());
    updateControls();
}

/** Brings the buttons and the slider in line with the session. */
void LabPage::updateControls()
{
    seenVersion = session.version;
    for (int i = 0; i < numSlots; ++i)
    {
        const auto& s = session.slot (i);
        clears[i]->setEnabled (s.filled || s.waiting.isNotEmpty());
    }
    mix.setValue (session.mix, juce::dontSendNotification);
    mix.setEnabled (session.filledSlots().size() > 1);
    stop.setEnabled (session.busy());
    evolve.setEnabled (! session.listBusy());
    const bool listed = session.listBusy() || ! session.results.empty() || session.source.isNotEmpty();
    matchClear.setEnabled (listed);
    clearList.setEnabled (listed);
    if (hovered >= (int) session.results.size()) hovered = -1;
    repaint();
}

void LabPage::refresh()
{
    session.poll();
    if (seenVersion != session.version) updateControls();
    else if (session.busy()) repaint();
}

void LabPage::visibilityChanged()
{
    if (isVisible()) { updateControls(); return; }
    dragged.clear();
    drop = Drop::none;
    hoverResult (-1);
    hoverSlot (-1);
}

// -------------------------------------------------------------------------------------- dragging
bool LabPage::isInterestedInFileDrag (const juce::StringArray& paths) { return ! audioFiles (paths).isEmpty(); }

/** One sound goes to Match unless it is held over Morph; several sounds always go to Morph. */
void LabPage::updateDrag (const juce::StringArray& paths, juce::Point<int> at)
{
    const auto files = audioFiles (paths);
    const auto next = files.isEmpty() ? Drop::none : files.size() > 1 || morphArea.contains (at) ? Drop::morph : Drop::match;
    const int nextSlot = next == Drop::morph ? slotAt (at) : -1;
    if (next == drop && nextSlot == dropSlot && dragged == paths) return;
    drop = next;
    dropSlot = nextSlot;
    dragged = paths;
    repaint();
}

void LabPage::fileDragEnter (const juce::StringArray& paths, int x, int y)
{
    hoverResult (-1);
    hoverSlot (-1);
    updateDrag (paths, { x, y });
}

void LabPage::fileDragMove (const juce::StringArray& paths, int x, int y) { updateDrag (paths, { x, y }); }

void LabPage::fileDragExit (const juce::StringArray&)
{
    dragged.clear();
    drop = Drop::none;
    dropSlot = -1;
    repaint();
}

void LabPage::filesDropped (const juce::StringArray& paths, int x, int y)
{
    updateDrag (paths, { x, y });
    const auto target = drop;
    const int slot = dropSlot;
    fileDragExit (paths);
    if (! isVisible() || target == Drop::none) return;
    const auto files = audioFiles (paths);
    notice.clear();
    if (target == Drop::match) session.match (files[0], current());
    else if (const int n = session.fillFrom (files, slot, current()); n < files.size())
        notice = n == 0 ? "All four slots are in use. Clear one first."
                        : "Four slots: " + juce::String (n) + " of " + juce::String (files.size()) + " sounds used. Clear a slot for more.";
    updateControls();
}

// ----------------------------------------------------------------------------------------- mouse
void LabPage::resized()
{
    const int w = getWidth(), h = getHeight();
    amount.setBounds (115, 36, 284, 32);
    seed.setBounds (115, 72, 284, 32);
    evolve.setBounds (28, 110, 282, 32);
    stop.setBounds (320, 110, 150, 32);
    for (int i = 0; i < numSlots; ++i)
    {
        const auto r = slotRow (i);
        captures[i]->setBounds (r.getRight() + 6, r.getY() + 1, 78, r.getHeight() - 2);
        chooses[i]->setBounds (r.getRight() + 89, r.getY() + 1, 78, r.getHeight() - 2);
        clears[i]->setBounds (r.getRight() + 171, r.getY() + 1, 30, r.getHeight() - 2);
    }
    mix.setBounds (50, 352, 296, 32);
    match.setBounds (28, matchY + 86, 442, 32);
    matchClear.setBounds (440, matchY + 47, 30, 30);
    clearList.setBounds (w - 306, h - 63, 122, 30);
    save.setBounds (w - 176, h - 63, 144, 30);
}

juce::Rectangle<int> LabPage::row (int i) const { return { 532, 100 + 65 * i, getWidth() - 574, 61 }; }
juce::Rectangle<int> LabPage::slotRow (int i) const { return { 50, 194 + 38 * i, 220, 33 }; }

int LabPage::slotAt (juce::Point<int> p) const
{
    for (int i = 0; i < numSlots; ++i)
        if (slotRow (i).withX (leftX).withWidth (leftW).contains (p)) return i;
    return -1;
}

void LabPage::hoverResult (int i)
{
    if (i == hovered) return;
    hovered = i;
    if (i < 0) proc.preview.stop();
    else proc.preview.play (session.results[(size_t) i].patch);
    repaint();
}

void LabPage::hoverSlot (int i)
{
    if (i == hoveredSlot) return;
    const bool played = hoveredSlot >= 0 && session.slot (hoveredSlot).filled;
    hoveredSlot = i;
    if (i >= 0 && session.slot (i).filled) proc.preview.play (session.slot (i).sound);
    else if (played) proc.preview.stop();
    repaint();
}

void LabPage::mouseExit (const juce::MouseEvent&) { hoverResult (-1); hoverSlot (-1); }

void LabPage::mouseMove (const juce::MouseEvent& e)
{
    int overSlot = -1, overResult = -1;
    for (int i = 0; i < numSlots; ++i)
        if (slotRow (i).contains (e.getPosition())) overSlot = i;
    for (int i = 0; i < (int) session.results.size(); ++i)
        if (row (i).contains (e.getPosition())) overResult = i;
    if (overResult < 0) hoverResult (-1);
    hoverSlot (overSlot);
    if (overResult >= 0) hoverResult (overResult);
    setMouseCursor (overSlot >= 0 || overResult >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void LabPage::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < numSlots; ++i)
        if (slotRow (i).contains (e.getPosition())) { notice.clear(); load (i); return; }
    for (int i = 0; i < (int) session.results.size(); ++i)
        if (row (i).contains (e.getPosition()))
        {
            session.selected = i;
            apply (session.results[(size_t) i].patch);
            repaint();
            return;
        }
}

// ----------------------------------------------------------------------------------------- paint
void LabPage::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const int w = getWidth(), h = getHeight();
    const juce::Rectangle<int> matchArea (leftX, matchY, leftW, h - matchY - 12);
    drawPanel (g, evolveArea.toFloat(), "Evolve");
    drawPanel (g, morphArea.toFloat(), "Morph");
    drawPanel (g, matchArea.toFloat(), "Match");
    drawPanel (g, { 498, 6, (float) w - 508, (float) h - 18 }, "Audition");
    const auto text = [&] (const juce::String& s, int x, int y, int width, juce::Colour colour, float size = 15,
                           juce::Justification where = juce::Justification::centredLeft)
    {
        g.setFont (Fonts::ui (size));
        g.setColour (colour);
        g.drawText (s, x, y, width, 24, where, true);
    };
    text ("Amount", 28, 40, 85, t.text);
    text ("Seed", 28, 76, 85, t.text);
    text (juce::String ((int) amount.getValue()) + "%", 416, 40, 62, t.text);
    text (juce::String ((int) seed.getValue()), 416, 76, 62, t.text);

    // morph slots
    const auto filled = session.filledSlots();
    const float at = clamp01 (session.mix) * (float) juce::jmax (0, (int) filled.size() - 1);
    for (int i = 0; i < numSlots; ++i)
    {
        const auto& s = session.slot (i);
        const auto r = slotRow (i);
        text (letter (i), 28, r.getY() + 5, 18, s.filled ? t.text : t.dim, 16);
        drawWell (g, r.toFloat(), 4);
        if (s.waiting.isNotEmpty())
        {
            const float p = session.slotProgress (i);
            if (p > 0)
            {
                g.setColour (t.accent2.withAlpha (.30f));
                g.fillRect (r.reduced (3).withWidth ((int) ((float) (r.getWidth() - 6) * p)));
            }
            text (s.waiting, r.getX() + 11, r.getY() + 5, r.getWidth() - 62, wellText(), 14.5f);
            text (p < 0 ? "Waiting" : juce::String (juce::roundToInt (p * 100)) + "%", r.getRight() - 62, r.getY() + 5, 52, wellDim(), 13,
                  juce::Justification::centredRight);
            continue;
        }
        if (hoveredSlot == i)
        {
            g.setColour (wellText().withAlpha (.08f));
            g.fillRoundedRectangle (r.reduced (2).toFloat(), 3);
        }
        // a mark for the sounds that are heard at the mix position
        for (size_t k = 0; k < filled.size(); ++k)
            if (filled[k] == i)
                if (const float share = 1 - std::abs (at - (float) k); share > .01f)
                {
                    g.setColour (t.accent.withAlpha (.25f + .75f * share));
                    g.fillRect (r.getX() + 2, r.getY() + 7, 3, r.getHeight() - 14);
                }
        text (s.filled ? s.sound.name : "Empty", r.getX() + 11, r.getY() + 5, r.getWidth() - 20, s.filled ? wellText() : wellDim(), 15);
    }
    text (session.mixLabel(), 356, 356, 118, t.text);
    text (notice.isNotEmpty() ? notice : filled.size() > 1 ? "Click a slot to go back to that sound."
                                       : "Fill two or more slots, or drop several sounds here.", 28, 388, 442, notice.isNotEmpty() ? t.text : t.dim, 14);

    // match
    const juce::Rectangle<int> chosen (28, matchY + 46, 406, 32);
    const bool matched = session.fromFile;
    drawWell (g, chosen.toFloat(), 4);
    text (matched ? session.source : "Drop one note or a short sound", chosen.getX() + 11, chosen.getY() + 4, chosen.getWidth() - 20,
          matched ? wellText() : wellDim(), 15);

    // the list
    drawWell (g, { 514, 41, (float) w - 540, (float) h - 126 });
    if (drop != Drop::none)
    {
        const auto files = audioFiles (dragged);
        g.setColour (t.accent);
        const auto area = drop == Drop::morph ? morphArea : matchArea;
        g.drawRoundedRectangle (area.toFloat().reduced (1), 6, 1.5f);
        if (dropSlot >= 0) g.drawRoundedRectangle (slotRow (dropSlot).toFloat(), 4, 1.5f);
        g.setFont (Fonts::title (24));
        g.setColour (wellText());
        g.drawText (drop == Drop::match ? juce::String ("Drop to match")
                    : files.size() > 1 ? "Drop to morph " + juce::String (files.size()) + " sounds"
                    : dropSlot >= 0 ? "Drop into " + letter (dropSlot) : juce::String ("Drop to morph"),
                    540, h / 2 - 56, w - 592, 36, juce::Justification::centred);
        juce::StringArray names;
        for (auto& f : files) names.add (f.getFileName());
        g.setFont (Fonts::regular (17));
        g.setColour (wellDim());
        g.drawFittedText (names.joinIntoString (", "), 540, h / 2 - 12, w - 592, 52, juce::Justification::centredTop, 2);
        return;
    }
    const auto& results = session.results;
    text (session.summary.isNotEmpty() ? session.summary : "Hover to listen. Click to load a sound.", 536, 56, w - 800, wellText(), 17);
    text (session.source, w - 300, 56, 254, wellDim(), 14, juce::Justification::centredRight);
    g.setColour (wellGrid());
    g.drawHorizontalLine (88, 534, (float) w - 46);
    if (session.listBusy())
    {
        const float p = session.listProgress();
        text (juce::String (juce::roundToInt (p * 100)) + "%", 544, 226, 180, wellText(), 23);
        g.setColour (wellGrid());
        g.fillRect (544, 268, w - 604, 5);
        g.setColour (t.accent2);
        g.fillRect (544, 268, (int) ((float) (w - 604) * p), 5);
    }
    else if (results.empty())
    {
        text ("Evolve makes a family of variations of the sound you hear.", 547, 205, w - 600, wellText(), 17);
        text ("Morph blends up to four sounds. Capture, choose or drop them into the slots.", 547, 235, w - 600, wellText(), 17);
        text ("Match rebuilds a sound you drop. It listens to the first 750 ms.", 547, 265, w - 600, wellText(), 17);
    }
    for (int i = 0; i < (int) results.size(); ++i)
    {
        const auto r = row (i);
        const auto& result = results[(size_t) i];
        if (hovered == i || session.selected == i)
        {
            g.setColour (wellText().withAlpha (.08f));
            g.fillRoundedRectangle (r.toFloat(), 4);
            g.setColour (t.accent);
            g.fillRect (r.getX(), r.getY() + 7, 3, 46);
        }
        const int y = r.getY();
        text ("0" + juce::String (i + 1), 544, y + 17, 34, wellDim());
        text (result.patch.name, 590, y + 6, w - 970, wellText(), 17);
        text (result.patch.description, 590, y + 30, w - 970, wellDim(), 13);
        g.setColour (t.accent2);
        for (int k = 0; k < 48; ++k)
        {
            const int ht = (int) (19 * result.envelope[(size_t) k]);
            g.fillRect (w - 361 + k * 4, y + 30 - ht, 2, 2 * ht + 1);
        }
        text (juce::String (juce::roundToInt (100 / (1 + result.loss))) + "% fit", w - 134, y + 18, 86, wellText());
        g.setColour (wellGrid());
        if (r.getBottom() < h - 90) g.drawHorizontalLine (y + 62, 534, (float) w - 46);
    }
    text ("Hover to hear   /   Click to edit", 526, h - 60, w - 850, t.dim);
}
}
