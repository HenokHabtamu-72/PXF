#include "LabPage.h"
#include "../PluginProcessor.h"
#include "../engine/AudioImport.h"

namespace planets
{
LabPage::LabPage (PlanetsProcessor& processor) : Page (processor)
{
    for (auto* button : { &evolve, &match, &stop, &store, &save })
    {
        addAndMakeVisible (*button);
        setButtonStyle (*button, ButtonStyle::key);
    }
    for (auto* slider : { &amount, &seed, &mix })
    {
        addAndMakeVisible (*slider);
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle (juce::Slider::NoTextBox,false,0,0);
        slider->setRange (0,100,1);
        slider->onValueChange = [this] { repaint(); };
    }
    amount.setValue (32);
    seed.setRange (1,9999,1); seed.setValue (41);
    addAndMakeVisible (target);
    const auto& library = PresetLibrary::factory();
    int item = 1;
    for (const auto& p : library) target.addItem (p.name,item++);
    target.setSelectedId ((int) library.size()-7, juce::dontSendNotification);
    store.onClick = [this] { capture(); };
    mix.onValueChange = [this]
    {
        const int index = target.getSelectedItemIndex();
        const auto& bank = PresetLibrary::factory();
        if (index < 0 || index >= (int) (bank.size()+users.size())) return;
        const auto& b = index < (int) bank.size() ? bank[(size_t) index] : users[(size_t) index-bank.size()];
        apply (lab::morph (anchor,b,(float) mix.getValue() * .01f));
        selected = -1;
        repaint();
    };
    target.onChange = [this] { if (mix.getValue() > 0) mix.onValueChange(); };
    evolve.onClick = [this] { start(); };
    stop.onClick = [this] { if (search) { search->cancel = true; summary = "Cancelling"; } };
    match.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Match a sound",juce::File(),AudioImport::fileFilter);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) start (fc.getResult()); });
    };
    save.onClick = [this]
    {
        auto p = proc.captureState (proc.currentPresetName,proc.currentPresetCategory);
        const auto base = p.name;
        for (int i = 2; PresetLibrary::userPresetFile (p.name).existsAsFile(); ++i)
            p.name = base + " " + juce::String (i);
        juce::String error;
        if (PresetLibrary::saveUserPreset (p,error))
        {
            summary = "Saved " + p.name;
            users.push_back (p);
            target.addItem (p.name,(int) (PresetLibrary::factory().size()+users.size()));
        }
        else summary = error;
        repaint();
    };
    stop.setEnabled (false);
    capture();
}

LabPage::~LabPage()
{
    hover (-1);
    if (search) search->cancel = true;
    if (worker.joinable()) worker.join();
}

void LabPage::capture()
{
    anchor = proc.captureState (proc.currentPresetName,proc.currentPresetCategory);
    mix.setValue (0,juce::dontSendNotification);
    repaint();
}

void LabPage::visibilityChanged()
{
    if (! isVisible()) { dragName.clear(); hover (-1); return; }
    const auto previous = target.getText();
    target.clear (juce::dontSendNotification);
    users = PresetLibrary::loadUserPresets();
    int i = 1;
    for (const auto& p : PresetLibrary::factory()) target.addItem (p.name,i++);
    for (const auto& p : users) target.addItem (p.name,i++);
    target.setText (previous,juce::dontSendNotification);
    if (target.getSelectedId() == 0) target.setSelectedId (1,juce::dontSendNotification);
    if (mix.getValue() == 0 && selected < 0) capture();
}

void LabPage::apply (const Preset& p)
{
    proc.preview.stop();
    proc.applyPreset (p);
    proc.currentFactoryIndex = -1;
}

bool LabPage::isInterestedInFileDrag (const juce::StringArray& files)
{
    return ! busy() && AudioImport::acceptsDrop (files);
}

void LabPage::fileDragEnter (const juce::StringArray& files, int, int)
{
    if (! isInterestedInFileDrag (files)) return;
    hover (-1);
    dragName = juce::File (files[0]).getFileName();
    repaint();
}

void LabPage::fileDragExit (const juce::StringArray&)
{
    dragName.clear();
    repaint();
}

void LabPage::filesDropped (const juce::StringArray& files, int, int)
{
    fileDragExit (files);
    if (isVisible() && isInterestedInFileDrag (files))
        start (juce::File (files[0]));
}

void LabPage::start (juce::File file)
{
    if (search) return;
    dragName.clear();
    hover (-1);
    results.clear(); selected = -1;
    search = std::make_unique<lab::Search>();
    search->anchor = proc.captureState (proc.currentPresetName,proc.currentPresetCategory);
    search->file = file;
    source = file == juce::File() ? search->anchor.name : file.getFileName();
    summary = file == juce::File() ? "Rendering variations" : "Matching audio";
    search->amount = (float) amount.getValue() * .01f;
    search->seed = (uint32_t) seed.getValue();
    stop.setEnabled (true); evolve.setEnabled (false); match.setEnabled (false);
    worker = std::thread ([job = search.get()] { job->run(); });
    repaint();
}

void LabPage::refresh()
{
    if (! search) return;
    if (search->done.load())
    {
        worker.join();
        results = std::move (search->results);
        summary = search->message;
        search.reset();
        stop.setEnabled (false); evolve.setEnabled (true); match.setEnabled (true);
    }
    repaint();
}

void LabPage::resized()
{
    amount.setBounds (115,56,284,32); seed.setBounds (115,100,284,32);
    evolve.setBounds (28,151,282,32); stop.setBounds (320,151,150,32);
    store.setBounds (330,252,140,28); target.setBounds (116,292,354,28);
    mix.setBounds (115,334,284,32);
    match.setBounds (28,498,442,32);
    save.setBounds (getWidth()-176,getHeight()-63,144,30);
}

juce::Rectangle<int> LabPage::row (int i) const { return { 532,100+65*i,getWidth()-574,61 }; }

void LabPage::hover (int i)
{
    if (i == hovered) return;
    hovered = i;
    if (i < 0) proc.preview.stop();
    else proc.preview.play (results[(size_t) i].patch);
    repaint();
}
void LabPage::mouseExit (const juce::MouseEvent&) { hover (-1); }
void LabPage::mouseMove (const juce::MouseEvent& e)
{
    for (int i = 0; i < (int) results.size(); ++i)
        if (row (i).contains (e.getPosition())) { hover (i); return; }
    hover (-1);
}
void LabPage::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < (int) results.size(); ++i)
        if (row (i).contains (e.getPosition()))
        {
            selected = i;
            apply (results[(size_t) i].patch);
            repaint();
            return;
        }
}

void LabPage::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const int w = getWidth(), h = getHeight();
    drawPanel (g,{10,6,478,198},"Evolve");
    drawPanel (g,{10,212,478,179},"Morph");
    drawPanel (g,{10,399,478,(float) h-411},"Match");
    drawPanel (g,{498,6,(float) w-508,(float) h-18},"Audition");
    auto text = [&] (juce::String s, int x, int y, int width, juce::Colour colour, float size = 15)
    {
        g.setFont (Fonts::ui (size)); g.setColour (colour);
        g.drawText (s,x,y,width,24,juce::Justification::centredLeft,true);
    };
    text ("Amount",28,60,85,t.text); text ("Seed",28,104,85,t.text);
    text ("A",28,254,60,t.dim); text (anchor.name,116,254,210,t.text);
    text ("B",28,294,60,t.dim); text ("A / B",28,338,85,t.text);
    text (juce::String ((int) amount.getValue())+"%",416,60,62,t.text);
    text (juce::String ((int) seed.getValue()),416,104,62,t.text);
    text (juce::String ((int) mix.getValue())+"%",416,338,62,t.text);
    text ("Drag a sample from the FL Studio Browser into Lab.",28,439,440,t.text);
    text ("Use a single note. Match listens to the first 750 ms.",28,462,440,t.dim);
    drawWell (g,{514,41,(float) w-540,(float) h-126});
    if (dragName.isNotEmpty())
    {
        g.setColour (t.accent);
        g.drawRoundedRectangle (11,400,476,(float) h-413,6,1.5f);
        g.drawRoundedRectangle (515,42,(float) w-542,(float) h-128,6,1.5f);
        g.setFont (Fonts::title (24));
        g.setColour (wellText());
        g.drawText ("Drop to match",540,h/2-56,w-592,36,juce::Justification::centred);
        g.setFont (Fonts::regular (17));
        g.setColour (wellDim());
        g.drawText (dragName,540,h/2-12,w-592,26,juce::Justification::centred);
        return;
    }
    text (summary,536,56,w-780,wellText(),17);
    text (source,w-250,56,204,wellDim(),14);
    g.setColour (wellGrid()); g.drawHorizontalLine (88,534,(float) w-46);
    if (search)
    {
        const float p = clamp01 (search->progress.load());
        text (juce::String (juce::roundToInt (p*100))+"%",544,226,180,wellText(),23);
        g.setColour (wellGrid()); g.fillRect (544,268,w-604,5);
        g.setColour (t.accent2); g.fillRect (544,268,(int) ((float) (w-604)*p),5);
    }
    else if (results.empty())
    {
        text ("Play a sound, then generate a family.",547,221,w-600,wellText(),22);
        text ("Amount sets the range. Repeat a seed to revisit the same variations.",547,259,w-600,wellDim());
        text ("Capture A to keep your starting point while you explore B.",547,285,w-600,wellDim());
    }
    for (int i = 0; i < (int) results.size(); ++i)
    {
        auto r = row (i);
        const auto& result = results[(size_t) i];
        if (hovered == i || selected == i)
        {
            g.setColour (wellText().withAlpha (.08f)); g.fillRoundedRectangle (r.toFloat(),4);
            g.setColour (t.accent); g.fillRect (r.getX(),r.getY()+7,3,46);
        }
        const int y = r.getY();
        text ("0" + juce::String (i+1),544,y+17,34,wellDim());
        text (result.patch.name,590,y+6,w-970,wellText(),17);
        text (result.patch.description,590,y+30,w-970,wellDim(),13);
        g.setColour (t.accent2);
        for (int k = 0; k < 48; ++k)
        {
            const int ht = (int) (19 * result.envelope[(size_t) k]);
            g.fillRect (w-361+k*4,y+30-ht,2,2*ht+1);
        }
        text (juce::String (juce::roundToInt (100/(1+result.loss)))+"% fit",w-134,y+18,86,wellText());
        g.setColour (wellGrid()); g.drawHorizontalLine (y+62,534,(float) w-46);
    }
    text ("Hover to hear   /   Click to edit",526,h-60,w-715,t.dim);
}
}
