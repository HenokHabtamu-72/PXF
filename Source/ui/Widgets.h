#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Theme.h"
#include "../engine/Params.h"

class PlanetsProcessor;

namespace planets
{
// --------------------------------------------------------------------------------------------
class PlanetsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PlanetsLookAndFeel();
    /** Copies the current palette; menus and opaque widgets keep drawing with it. */
    void applyTheme();
    const Theme& palette() const noexcept { return *cur; }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;

private:
    const Theme* cur = nullptr;
};

// --------------------------------------------------------------------------------------------
/** Draws a titled, rounded module panel. */
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool active = true,
                juce::Colour accent = {});

/** Rotary parameter knob with modulation ring, value read-out and drop target for mod sources. */
class Knob : public juce::Slider, public juce::DragAndDropTarget
{
public:
    Knob (PlanetsProcessor& p, const juce::String& paramId, const juce::String& label = {});
    ~Knob() override;

    int paramIndex() const noexcept { return pidx; }
    /** Polls the matrix and the engine's live values; repaints when something changed. */
    void refreshMod();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override  { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    juce::String label;

private:
    void showMenu();
    float normOf (double v) const;

    PlanetsProcessor& proc;
    int pidx = -1;
    std::unique_ptr<juce::SliderParameterAttachment> att;
    float modLo = 0.0f, modHi = 0.0f, live = -1.0f;
    bool modded = false, dropHover = false, bipolarParam = false;
    int editSlot = -1;
    float editStart = 0.0f;
    bool editingMod = false;
    int seenVersion = -1;
};

/** Choice parameter as a combo box. */
class ChoiceBox : public juce::ComboBox
{
public:
    ChoiceBox (PlanetsProcessor& p, const juce::String& paramId);
private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> att;
};

/** Bool parameter as a small pill switch with a caption. */
class Switch : public juce::ToggleButton
{
public:
    Switch (PlanetsProcessor& p, const juce::String& paramId, const juce::String& caption = {});
private:
    std::unique_ptr<juce::ButtonParameterAttachment> att;
};

/** A modulation source you drag onto any knob. Shows the source's live value. */
class ModChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModChip (PlanetsProcessor& p, int source);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    int source() const noexcept { return src; }
    std::function<void (int)> onClick;
    bool selected = false;
private:
    PlanetsProcessor& proc;
    int src;
    float value = 0.0f;
    bool dragging = false;
};

/** Horizontal strip of mod sources. */
class ModStrip : public juce::Component
{
public:
    explicit ModStrip (PlanetsProcessor& p);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    juce::OwnedArray<ModChip> chips;
};

/** Pitch and mod wheels that feed the engine like hardware wheels. */
class Wheel : public juce::Component, public juce::SettableTooltipClient
{
public:
    Wheel (PlanetsProcessor& p, bool isPitch);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();
private:
    void send (float v);
    PlanetsProcessor& proc;
    bool pitch;
    float value, dragStartValue = 0.0f;
};

/** Small stereo output meter. */
class OutMeter : public juce::Component
{
public:
    explicit OutMeter (PlanetsProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void refresh();
private:
    PlanetsProcessor& proc;
    float l = 0.0f, r = 0.0f;
};

/** Lays knobs out in a row inside r. */
void layoutRow (juce::Rectangle<int> r, std::initializer_list<juce::Component*> comps, int gap = 4);
} // namespace planets
