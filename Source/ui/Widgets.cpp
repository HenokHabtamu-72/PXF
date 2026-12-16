#include "Widgets.h"
#include "../PluginProcessor.h"

namespace planets
{
namespace
{
constexpr float kStartAngle = juce::MathConstants<float>::pi * 1.25f;
constexpr float kEndAngle   = juce::MathConstants<float>::pi * 2.75f;

juce::Colour srcColour (int s)
{
    const auto& t = theme();
    if (s >= msEnv1 && s <= msEnv4)   return t.accent;
    if (s >= msLfo1 && s <= msLfo8)   return t.mod;
    if (s >= msOrb1 && s <= msOrb4)   return t.accent2;
    if (s >= msMacro1 && s <= msMacro8) return t.text;
    return t.dim;
}
} // namespace

// --------------------------------------------------------------------------------------------
PlanetsLookAndFeel::PlanetsLookAndFeel() { applyTheme(); }

void PlanetsLookAndFeel::applyTheme()
{
    cur = &theme();
    const auto& t = *cur;
    using namespace juce;
    auto scheme = getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, t.panel);
    scheme.setUIColour (ColourScheme::widgetBackground, t.bg);
    scheme.setUIColour (ColourScheme::menuBackground, t.panel);
    scheme.setUIColour (ColourScheme::outline, t.outline);
    scheme.setUIColour (ColourScheme::defaultText, t.text);
    scheme.setUIColour (ColourScheme::defaultFill, t.accent);
    scheme.setUIColour (ColourScheme::highlightedText, t.text);
    scheme.setUIColour (ColourScheme::highlightedFill, t.accent.withAlpha (0.3f));
    scheme.setUIColour (ColourScheme::menuText, t.text);
    setColourScheme (scheme);
    setColour (ResizableWindow::backgroundColourId, t.bg);
    setColour (PopupMenu::backgroundColourId, t.panel.brighter (0.05f));
    setColour (PopupMenu::textColourId, t.text);
    setColour (PopupMenu::headerTextColourId, t.accent);
    setColour (PopupMenu::highlightedBackgroundColourId, t.accent.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, t.text);
    setColour (ComboBox::backgroundColourId, t.bg.brighter (0.04f));
    setColour (ComboBox::textColourId, t.text);
    setColour (ComboBox::outlineColourId, t.outline);
    setColour (ComboBox::arrowColourId, t.accent);
    setColour (ComboBox::buttonColourId, t.panel);
    setColour (ComboBox::focusedOutlineColourId, t.accent);
    setColour (TextButton::buttonColourId, t.panel.brighter (0.06f));
    setColour (TextButton::buttonOnColourId, t.accent.withAlpha (0.85f));
    setColour (TextButton::textColourOffId, t.text);
    setColour (TextButton::textColourOnId, t.bg);
    setColour (Label::textColourId, t.text);
    setColour (Label::textWhenEditingColourId, t.text);
    setColour (Label::backgroundWhenEditingColourId, t.bg);
    setColour (Label::outlineWhenEditingColourId, t.accent);
    setColour (TextEditor::backgroundColourId, t.bg.brighter (0.03f));
    setColour (TextEditor::textColourId, t.text);
    setColour (TextEditor::outlineColourId, t.outline);
    setColour (TextEditor::focusedOutlineColourId, t.accent);
    setColour (TextEditor::highlightColourId, t.accent.withAlpha (0.35f));
    setColour (TextEditor::highlightedTextColourId, t.text);
    setColour (CaretComponent::caretColourId, t.accent);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    setColour (ListBox::outlineColourId, t.outline);
    setColour (ListBox::textColourId, t.text);
    setColour (ScrollBar::thumbColourId, t.accent.withAlpha (0.5f));
    setColour (ScrollBar::trackColourId, t.panel);
    setColour (Slider::thumbColourId, t.accent);
    setColour (Slider::trackColourId, t.outline);
    setColour (Slider::backgroundColourId, t.bg);
    setColour (Slider::textBoxTextColourId, t.text);
    setColour (Slider::textBoxOutlineColourId, t.outline);
    setColour (Slider::textBoxBackgroundColourId, t.bg);
    setColour (ToggleButton::textColourId, t.text);
    setColour (ToggleButton::tickColourId, t.accent);
    setColour (ToggleButton::tickDisabledColourId, t.dim);
    setColour (AlertWindow::backgroundColourId, t.panel);
    setColour (AlertWindow::textColourId, t.text);
    setColour (AlertWindow::outlineColourId, t.accent);
    setColour (TooltipWindow::backgroundColourId, t.panel.brighter (0.1f));
    setColour (TooltipWindow::textColourId, t.text);
    setColour (TooltipWindow::outlineColourId, t.outline);
    setColour (DirectoryContentsDisplayComponent::highlightColourId, t.accent.withAlpha (0.3f));
    setColour (DirectoryContentsDisplayComponent::textColourId, t.text);
    setColour (FileChooserDialogBox::titleTextColourId, t.text);
}

juce::Typeface::Ptr PlanetsLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return Fonts::ui (f.getHeight(), f.isBold()).getTypefacePtr();
    return LookAndFeel_V4::getTypefaceForFont (f);
}

juce::Font PlanetsLookAndFeel::getComboBoxFont (juce::ComboBox& b) { return Fonts::ui (juce::jmin (16.0f, (float) b.getHeight() * 0.72f)); }
juce::Font PlanetsLookAndFeel::getPopupMenuFont() { return Fonts::ui (16.0f); }
juce::Font PlanetsLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return Fonts::ui (juce::jmin (16.0f, (float) h * 0.62f), true); }
juce::Font PlanetsLookAndFeel::getLabelFont (juce::Label& l) { return Fonts::ui (juce::jmin (16.0f, (float) l.getHeight() * 0.8f)); }

void PlanetsLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto& t = palette();
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (t.bg.brighter (box.isMouseOver (true) ? 0.08f : 0.03f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (false) ? t.accent : t.outline);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    const float ax = (float) w - 11.0f, ay = (float) h * 0.5f;
    juce::Path p;
    p.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.isEnabled() ? t.accent : t.dim);
    g.fillPath (p);
}

void PlanetsLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 0, box.getWidth() - 20, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

void PlanetsLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto& t = palette();
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto fill = on ? t.accent : t.panel.brighter (0.07f);
    if (over) fill = fill.brighter (0.12f);
    if (down) fill = fill.darker (0.1f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? t.accent.brighter (0.3f) : t.outline);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void PlanetsLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto& t = palette();
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? t.bg : (b.isEnabled() ? t.text : t.dim));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
}

void PlanetsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const auto& t = palette();
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    auto pill = r.removeFromLeft (juce::jmin (30.0f, r.getHeight() * 1.9f)).withSizeKeepingCentre (juce::jmin (30.0f, r.getHeight() * 1.9f), juce::jmin (16.0f, r.getHeight()));
    g.setColour (on ? t.accent.withAlpha (over ? 1.0f : 0.9f) : t.bg.brighter (over ? 0.12f : 0.06f));
    g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
    g.setColour (on ? t.accent.brighter (0.4f) : t.outline);
    g.drawRoundedRectangle (pill, pill.getHeight() * 0.5f, 1.0f);
    const float d = pill.getHeight() - 4.0f;
    const float x = on ? pill.getRight() - d - 2.0f : pill.getX() + 2.0f;
    g.setColour (on ? t.bg : t.dim);
    g.fillEllipse (x, pill.getY() + 2.0f, d, d);
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (on ? t.text : t.dim);
        g.setFont (Fonts::ui (juce::jmin (15.0f, (float) b.getHeight() * 0.8f), true));
        g.drawFittedText (b.getButtonText(), r.toNearestInt().withTrimmedLeft (5), juce::Justification::centredLeft, 1, 0.8f);
    }
}

void PlanetsLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           juce::Slider::SliderStyle style, juce::Slider& s)
{
    const auto& t = palette();
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.0f, (float) h * 0.25f);
    g.setColour (t.bg.brighter (0.05f));
    g.fillRoundedRectangle (r, 3.0f);
    const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zero = bip ? (float) s.valueToProportionOfLength (0.0) * (float) w + (float) x : (float) x;
    const float a = juce::jmin (zero, pos), b = juce::jmax (zero, pos);
    g.setColour (s.findColour (juce::Slider::thumbColourId));
    g.fillRoundedRectangle (juce::Rectangle<float> (a, r.getY(), juce::jmax (2.0f, b - a), r.getHeight()), 3.0f);
    g.setColour (t.text.withAlpha (0.9f));
    g.fillRect (juce::Rectangle<float> (pos - 1.0f, r.getY() - 2.0f, 2.0f, r.getHeight() + 4.0f));
}

void PlanetsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto& t = palette();
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (size, size);
    const float ang = start + pos * (end - start);
    juce::Path tr;
    tr.addCentredArc (r.getCentreX(), r.getCentreY(), size * 0.45f, size * 0.45f, 0, start, end, true);
    g.setColour (t.outline);
    g.strokePath (tr, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path v;
    v.addCentredArc (r.getCentreX(), r.getCentreY(), size * 0.45f, size * 0.45f, 0, start, ang, true);
    g.setColour (t.accent);
    g.strokePath (v, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void PlanetsLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    const auto& t = palette();
    g.fillAll (t.panel.brighter (0.05f));
    g.setColour (t.outline);
    g.drawRect (0, 0, w, h);
}

void PlanetsLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                        int thumbStart, int thumbSize, bool over, bool)
{
    const auto& t = palette();
    juce::Rectangle<float> th;
    if (vertical) th = { (float) x + 2.0f, (float) thumbStart, (float) w - 4.0f, (float) thumbSize };
    else          th = { (float) thumbStart, (float) y + 2.0f, (float) thumbSize, (float) h - 4.0f };
    g.setColour (t.accent.withAlpha (over ? 0.6f : 0.35f));
    g.fillRoundedRectangle (th, 3.0f);
}

void PlanetsLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (palette().bg.brighter (0.03f));
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 4.0f);
}

void PlanetsLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? palette().accent : palette().outline);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f, 4.0f, 1.0f);
}

// --------------------------------------------------------------------------------------------
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool active, juce::Colour accent)
{
    const auto& t = theme();
    if (accent.isTransparent()) accent = t.accent;
    g.setColour (t.panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (t.outline);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    if (title.isNotEmpty())
    {
        auto bar = r.removeFromTop (24.0f).reduced (10.0f, 0.0f);
        g.setColour (active ? accent : t.dim);
        g.fillEllipse (bar.getX(), bar.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setFont (Fonts::title (11.0f));
        g.setColour (active ? t.text : t.dim);
        g.drawText (title, bar.withTrimmedLeft (12.0f), juce::Justification::centredLeft, false);
    }
}

void layoutRow (juce::Rectangle<int> r, std::initializer_list<juce::Component*> comps, int gap)
{
    const int n = (int) comps.size();
    if (n == 0) return;
    const int w = (r.getWidth() - gap * (n - 1)) / n;
    int i = 0;
    for (auto* c : comps)
    {
        if (c != nullptr) c->setBounds (r.getX() + i * (w + gap), r.getY(), w, r.getHeight());
        ++i;
    }
}

// --------------------------------------------------------------------------------------------
Knob::Knob (PlanetsProcessor& p, const juce::String& paramId, const juce::String& lbl)
    : proc (p)
{
    pidx = ParamRegistry::get().find (paramId);
    jassert (pidx >= 0);
    const auto& d = ParamRegistry::get().def (juce::jmax (0, pidx));
    label = lbl.isNotEmpty() ? lbl : d.name;
    bipolarParam = d.minV < 0.0f && d.maxV > 0.0f && d.kind != PKind::Choice;
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (kStartAngle, kEndAngle, true);
    setMouseDragSensitivity (220);
    setScrollWheelEnabled (true);
    if (auto* param = p.apvts.getParameter (paramId))
    {
        att = std::make_unique<juce::SliderParameterAttachment> (*param, *this, nullptr);
        setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }
    setTooltip (d.name + (d.modulatable ? "  (drop a mod source here, Alt+drag to set depth)" : ""));
}

Knob::~Knob() = default;

float Knob::normOf (double v) const
{
    if (pidx < 0) return 0.0f;
    return ParamRegistry::get().def (pidx).toNorm ((float) v);
}

void Knob::refreshMod()
{
    if (pidx < 0) return;
    auto& m = proc.engine.matrix;
    bool changed = false;
    const int ver = m.version.load();
    if (ver != seenVersion)
    {
        seenVersion = ver;
        float lo = 0.0f, hi = 0.0f;
        bool any = false;
        for (int i = 0; i < kNumSlots; ++i)
        {
            if (! m.isUsed (i)) continue;
            const auto s = m.get (i);
            if (s.dest != pidx) continue;
            any = true;
            if (s.bipolar) { lo -= std::abs (s.amount); hi += std::abs (s.amount); }
            else if (s.amount >= 0.0f) hi += s.amount;
            else lo += s.amount;
        }
        if (any != modded || lo != modLo || hi != modHi) changed = true;
        modded = any; modLo = lo; modHi = hi;
    }
    const float lv = modded ? proc.engine.display.modNorm[(size_t) pidx].load (std::memory_order_relaxed) : -1.0f;
    if (std::abs (lv - live) > 0.004f) { live = lv; changed = true; }
    if (changed) repaint();
}

void Knob::paint (juce::Graphics& g)
{
    const auto& t = theme();
    auto b = getLocalBounds().toFloat();
    auto text = b.removeFromBottom (15.0f);
    const float size = juce::jmin (b.getWidth(), b.getHeight());
    auto r = b.withSizeKeepingCentre (size, size).reduced (4.0f);
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;
    const float n = normOf (getValue());
    const float ang = kStartAngle + n * (kEndAngle - kStartAngle);
    const bool enabled = isEnabled();

    if (dropHover)
    {
        g.setColour (t.mod.withAlpha (0.25f));
        g.fillEllipse (r.expanded (3.0f));
    }

    // track + value arc
    juce::Path track;
    track.addCentredArc (c.x, c.y, rad, rad, 0, kStartAngle, kEndAngle, true);
    g.setColour (t.outline.brighter (0.15f));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zeroN = bipolarParam ? ParamRegistry::get().def (pidx).toNorm (0.0f) : 0.0f;
    const float a0 = kStartAngle + zeroN * (kEndAngle - kStartAngle);
    juce::Path val;
    val.addCentredArc (c.x, c.y, rad, rad, 0, juce::jmin (a0, ang), juce::jmax (a0, ang) + 0.001f, true);
    g.setColour (enabled ? t.accent : t.dim);
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // modulation range ring + live position
    if (modded)
    {
        const float lo = juce::jlimit (0.0f, 1.0f, n + modLo), hi = juce::jlimit (0.0f, 1.0f, n + modHi);
        juce::Path mr;
        mr.addCentredArc (c.x, c.y, rad + 4.0f, rad + 4.0f, 0, kStartAngle + lo * (kEndAngle - kStartAngle),
                          kStartAngle + hi * (kEndAngle - kStartAngle) + 0.001f, true);
        g.setColour (t.mod.withAlpha (0.85f));
        g.strokePath (mr, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (live >= 0.0f)
        {
            const float la = kStartAngle + live * (kEndAngle - kStartAngle);
            const auto pnt = c.getPointOnCircumference (rad + 4.0f, la);
            g.setColour (t.mod);
            g.fillEllipse (pnt.x - 2.5f, pnt.y - 2.5f, 5.0f, 5.0f);
        }
    }

    // body
    const float br = rad - 5.0f;
    juce::ColourGradient grad (t.panel.brighter (0.22f), c.x - br * 0.5f, c.y - br * 0.7f, t.bg, c.x + br * 0.4f, c.y + br, true);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (t.outline.brighter (0.2f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);
    const auto p1 = c.getPointOnCircumference (br * 0.25f, ang);
    const auto p2 = c.getPointOnCircumference (br * 0.92f, ang);
    g.setColour (enabled ? t.text : t.dim);
    g.drawLine (p1.x, p1.y, p2.x, p2.y, 2.0f);

    // label / value
    const bool showValue = isMouseOverOrDragging() || editingMod;
    juce::String s = label;
    if (editingMod && editSlot >= 0)
        s = juce::String (juce::roundToInt (proc.engine.matrix.get (editSlot).amount * 100.0f)) + "%";
    else if (showValue)
        s = getTextFromValue (getValue());
    g.setColour (showValue ? t.text : t.dim);
    g.setFont (Fonts::ui (13.5f, showValue));
    g.drawFittedText (s, text.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }
    if (e.mods.isAltDown() && modded)
    {
        auto& m = proc.engine.matrix;
        if (editSlot < 0 || ! m.isUsed (editSlot) || m.get (editSlot).dest != pidx)
        {
            editSlot = -1;
            for (int i = 0; i < kNumSlots && editSlot < 0; ++i)
                if (m.isUsed (i) && m.get (i).dest == pidx) editSlot = i;
        }
        if (editSlot >= 0)
        {
            editingMod = true;
            editStart = m.get (editSlot).amount;
            repaint();
            return;
        }
    }
    setMouseDragSensitivity (e.mods.isShiftDown() ? 1100 : 220);
    juce::Slider::mouseDown (e);
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (editingMod)
    {
        const float amt = juce::jlimit (-1.0f, 1.0f, editStart - (float) e.getDistanceFromDragStartY() / 160.0f
                                                       + (float) e.getDistanceFromDragStartX() / 400.0f);
        proc.engine.matrix.setAmount (editSlot, amt);
        refreshMod();
        repaint();
        return;
    }
    juce::Slider::mouseDrag (e);
}

void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (editingMod)
    {
        editingMod = false;
        repaint();
        return;
    }
    juce::Slider::mouseUp (e);
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return pidx >= 0 && ParamRegistry::get().def (pidx).modulatable && d.description.toString().startsWith ("mod:");
}

void Knob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    const int src = d.description.toString().fromFirstOccurrenceOf ("mod:", false, false).getIntValue();
    if (src <= msNone || src >= kNumModSrc) return;
    const bool bi = (src >= msLfo1 && src <= msLfo8) || src == msPitchBend || src == msRandom;
    const int slot = proc.engine.matrix.connect (src, pidx, bi ? 0.25f : 0.35f, bi);
    if (slot >= 0) editSlot = slot;
    refreshMod();
    repaint();
}

void Knob::showMenu()
{
    juce::PopupMenu menu;
    auto& m = proc.engine.matrix;
    const auto& names = ParamRegistry::modSourceNames();
    menu.addSectionHeader (ParamRegistry::get().def (pidx).name);
    menu.addItem ("Reset to default", [this] { setValue (getDoubleClickReturnValue(), juce::sendNotificationSync); });
    bool any = false;
    for (int i = 0; i < kNumSlots; ++i)
    {
        if (! m.isUsed (i)) continue;
        const auto s = m.get (i);
        if (s.dest != pidx) continue;
        if (! any) { menu.addSeparator(); menu.addSectionHeader ("Modulation"); any = true; }
        juce::PopupMenu sub;
        sub.addItem ("Invert", [this, i] { auto x = proc.engine.matrix.get (i); x.amount = -x.amount; proc.engine.matrix.set (i, x); refreshMod(); });
        sub.addItem ("Bipolar", true, s.bipolar, [this, i] { auto x = proc.engine.matrix.get (i); x.bipolar = ! x.bipolar; proc.engine.matrix.set (i, x); refreshMod(); });
        for (int a : { 10, 25, 50, 100 })
            sub.addItem ("Depth " + juce::String (a) + "%", [this, i, a] { proc.engine.matrix.setAmount (i, (float) a / 100.0f); refreshMod(); });
        sub.addItem ("Remove", [this, i] { proc.engine.matrix.remove (i); refreshMod(); });
        menu.addSubMenu (names[s.src] + "  " + juce::String (juce::roundToInt (s.amount * 100.0f)) + "%", sub);
    }
    if (any)
        menu.addItem ("Remove all modulation", [this]
        {
            for (int i = 0; i < kNumSlots; ++i)
                if (proc.engine.matrix.isUsed (i) && proc.engine.matrix.get (i).dest == pidx) proc.engine.matrix.remove (i);
            refreshMod();
        });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

// --------------------------------------------------------------------------------------------
ChoiceBox::ChoiceBox (PlanetsProcessor& p, const juce::String& paramId)
{
    const int idx = ParamRegistry::get().find (paramId);
    jassert (idx >= 0);
    if (idx >= 0)
    {
        const auto& d = ParamRegistry::get().def (idx);
        addItemList (d.choices, 1);
        setTooltip (d.name);
    }
    if (auto* param = p.apvts.getParameter (paramId))
        att = std::make_unique<juce::ComboBoxParameterAttachment> (*param, *this, nullptr);
}

Switch::Switch (PlanetsProcessor& p, const juce::String& paramId, const juce::String& caption)
{
    setButtonText (caption);
    if (auto* param = p.apvts.getParameter (paramId))
    {
        att = std::make_unique<juce::ButtonParameterAttachment> (*param, *this, nullptr);
        setTooltip (param->getName (64));
    }
}

// --------------------------------------------------------------------------------------------
ModChip::ModChip (PlanetsProcessor& p, int source) : proc (p), src (source)
{
    setTooltip ("Drag " + ParamRegistry::modSourceNames()[src] + " onto any knob to modulate it");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void ModChip::refresh()
{
    const auto& d = proc.engine.display;
    float v = 0.0f;
    if (src >= msEnv1 && src <= msEnv4) v = d.envValue[(size_t) (src - msEnv1)].load();
    else if (src >= msLfo1 && src <= msLfo8) v = d.lfoValue[(size_t) (src - msLfo1)].load();
    else if (src >= msOrb1 && src <= msOrb4) v = d.orbOut[(size_t) (src - msOrb1)].load();
    else if (src >= msMacro1 && src <= msMacro8)
    {
        if (auto* prm = proc.apvts.getParameter ("macro" + juce::String (src - msMacro1 + 1))) v = prm->getValue();
    }
    else if (src == msModWheel) v = d.modWheel.load();
    else if (src == msPitchBend) v = 0.5f + 0.5f * d.pitchBend.load();
    if (std::abs (v - value) > 0.01f) { value = v; repaint(); }
}

void ModChip::paint (juce::Graphics& g)
{
    const auto& t = theme();
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    const auto c = srcColour (src);
    g.setColour (selected ? c.withAlpha (0.3f) : t.bg.brighter (0.04f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (c.withAlpha (selected ? 1.0f : 0.55f));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    auto bar = r.removeFromBottom (3.0f).reduced (3.0f, 0.0f);
    g.setColour (c.withAlpha (0.25f));
    g.fillRect (bar);
    g.setColour (c);
    g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, value)));
    g.setColour (t.text);
    g.setFont (Fonts::ui (13.0f, true));
    g.drawFittedText (ParamRegistry::modSourceShortNames()[src], r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void ModChip::mouseDown (const juce::MouseEvent&)
{
    dragging = false;
    if (onClick) onClick (src);
}

void ModChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4) return;
    if (auto* dc = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragging = true;
        juce::Image img (juce::Image::ARGB, getWidth(), getHeight(), true);
        {
            juce::Graphics g (img);
            paint (g);
        }
        dc->startDragging ("mod:" + juce::String (src), this, juce::ScaledImage (img));
    }
}

ModStrip::ModStrip (PlanetsProcessor& p)
{
    for (int s = msEnv1; s <= msGate; ++s)
    {
        if (s >= msMacro1 && s <= msMacro8) continue;   // macros are dragged from their knobs' badges
        auto* c = chips.add (new ModChip (p, s));
        addAndMakeVisible (c);
    }
}

void ModStrip::resized()
{
    auto r = getLocalBounds();
    const int n = chips.size();
    const int w = r.getWidth() / juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
        chips[i]->setBounds (r.getX() + i * w, r.getY(), w, r.getHeight());
}

void ModStrip::paint (juce::Graphics&) {}

void ModStrip::refresh()
{
    for (auto* c : chips) c->refresh();
}

// --------------------------------------------------------------------------------------------
Wheel::Wheel (PlanetsProcessor& p, bool isPitch) : proc (p), pitch (isPitch), value (isPitch ? 0.5f : 0.0f)
{
    setTooltip (isPitch ? "Pitch wheel" : "Mod wheel");
}

void Wheel::send (float v)
{
    value = juce::jlimit (0.0f, 1.0f, v);
    if (pitch) proc.uiBend.store (juce::jlimit (0, 16383, juce::roundToInt (value * 16383.0f)));
    else       proc.uiModWheel.store (juce::jlimit (0, 127, juce::roundToInt (value * 127.0f)));
    repaint();
}

void Wheel::mouseDown (const juce::MouseEvent&) { dragStartValue = value; }

void Wheel::mouseDrag (const juce::MouseEvent& e)
{
    send (dragStartValue - (float) e.getDistanceFromDragStartY() / (float) juce::jmax (40, getHeight() - 10));
}

void Wheel::mouseUp (const juce::MouseEvent&)
{
    if (pitch) send (0.5f);
}

void Wheel::refresh()
{
    if (isMouseButtonDown()) return;
    const auto& d = proc.engine.display;
    const float v = pitch ? 0.5f + 0.5f * d.pitchBend.load() : d.modWheel.load();
    if (std::abs (v - value) > 0.005f) { value = v; repaint(); }
}

void Wheel::paint (juce::Graphics& g)
{
    const auto& t = theme();
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    auto cap = r.removeFromBottom (14.0f);
    g.setColour (t.bg);
    g.fillRoundedRectangle (r, 6.0f);
    juce::ColourGradient gr (t.panel.brighter (0.25f), r.getCentreX(), r.getY(), t.panel.darker (0.4f), r.getCentreX(), r.getBottom(), false);
    gr.addColour (0.5, t.panel.brighter (0.4f));
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r.reduced (3.0f), 4.0f);
    // ridges
    g.setColour (t.bg.withAlpha (0.35f));
    const float off = (1.0f - value) * 30.0f;
    for (float y = r.getY() + 4.0f + std::fmod (off, 6.0f); y < r.getBottom() - 4.0f; y += 6.0f)
        g.drawHorizontalLine ((int) y, r.getX() + 5.0f, r.getRight() - 5.0f);
    const float y = r.getBottom() - 6.0f - value * (r.getHeight() - 12.0f);
    g.setColour (pitch ? t.accent : t.mod);
    g.fillRoundedRectangle (r.getX() + 3.0f, y - 3.0f, r.getWidth() - 6.0f, 6.0f, 2.0f);
    g.setColour (t.outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (t.dim);
    g.setFont (Fonts::ui (12.0f, true));
    g.drawText (pitch ? "PITCH" : "MOD", cap, juce::Justification::centred, false);
}

// --------------------------------------------------------------------------------------------
void OutMeter::refresh()
{
    const float nl = proc.engine.display.peakL.load(), nr = proc.engine.display.peakR.load();
    const float dl = juce::jmax (nl, l * 0.86f), dr = juce::jmax (nr, r * 0.86f);
    if (std::abs (dl - l) > 0.002f || std::abs (dr - r) > 0.002f) { l = dl; r = dr; repaint(); }
}

void OutMeter::paint (juce::Graphics& g)
{
    const auto& t = theme();
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (t.bg);
    g.fillRoundedRectangle (b, 3.0f);
    const auto bar = [&] (juce::Rectangle<float> rr, float v)
    {
        const float db = juce::Decibels::gainToDecibels (v, -60.0f);
        const float n = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f);
        auto f = rr.removeFromBottom (rr.getHeight() * n);
        juce::ColourGradient cg (t.accent, 0, rr.getBottom() + f.getHeight(), t.mod, 0, b.getY(), false);
        g.setGradientFill (cg);
        g.fillRect (f);
    };
    auto left = b.reduced (2.0f);
    auto right = left.removeFromRight (left.getWidth() * 0.5f);
    bar (left.withTrimmedRight (1.0f), l);
    bar (right.withTrimmedLeft (1.0f), r);
}
} // namespace planets
