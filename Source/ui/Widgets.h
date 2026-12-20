#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Theme.h"
#include "../engine/Params.h"

class PlanetsProcessor;

namespace planets
{
// --------------------------------------------------------------------------------------------
/** Draws the instrument's controls: knurled knobs, LED keys, recessed fields and wells. */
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
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& sectionName) override;
    int getPopupMenuBorderSize() override { return 4; }
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 9; }
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;

private:
    const Theme* cur = nullptr;
};

/** Button styles, set with setButtonStyle(): plain keys by default. */
enum class ButtonStyle { key, led, tab, segment, icon, overlay };
void setButtonStyle (juce::Button&, ButtonStyle);

// --------------------------------------------------------------------------------------------
/** Panel material (base colour plus grain) inside r. */
void fillPanel (juce::Graphics&, juce::Rectangle<float> r, float radius = 0.0f, juce::Colour base = {});
/** Frees the panel grain tile (the last editor closing). */
void releaseGrain();
/** A recessed window for displays and read-outs. */
void drawWell (juce::Graphics&, juce::Rectangle<float> r, float radius = 6.0f);
/** Print colours inside a well (wells stay dark on light panels). */
juce::Colour wellText();
juce::Colour wellDim();
juce::Colour wellGrid();
/** A small LED; level 0..1 (0 = dark). */
void drawLed (juce::Graphics&, juce::Point<float> centre, float radius, float level);
/** A printed section outline with its title. */
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool active = true,
                juce::Colour accent = {});
/** A horizontal engraved line. */
void drawGroove (juce::Graphics&, float x0, float x1, float y);
/** "LFO1" -> "LFO 1", "ENV1" -> "Env 1": names of mod sources as printed on the panel. */
juce::String sourceLabel (int src);

// --------------------------------------------------------------------------------------------
/** Rotary parameter knob: a physical cap over a printed scale. The scale lights up to the value,
    modulation shows on the scale in the accent colour, and the value appears in a pill under it. */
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
    /** Prints 0, 5 and 10 around the scale (the macro knobs). */
    bool numerals = false;
    /** Height of the caption row under the knob; 0 puts the value pill over the knob's foot. */
    float captionHeight = 15.0f;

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

/** Choice parameter as a recessed field with a drop-down. */
class ChoiceBox : public juce::ComboBox
{
public:
    ChoiceBox (PlanetsProcessor& p, const juce::String& paramId);
private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> att;
};

/** Bool parameter as an LED key with a caption. */
class Switch : public juce::ToggleButton
{
public:
    Switch (PlanetsProcessor& p, const juce::String& paramId, const juce::String& caption = {});
private:
    std::unique_ptr<juce::ButtonParameterAttachment> att;
};

/** A modulation source as a patch point: drag it onto any knob. The LED shows its live value. */
class ModChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModChip (PlanetsProcessor& p, int source);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void refresh();
    int source() const noexcept { return src; }
    std::function<void (int)> onClick;
    bool selected = false;
    /** Draws only the socket (the macro strip prints the name itself). */
    bool socketOnly = false;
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

/** Small stereo output meter: two LED ladders. */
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
