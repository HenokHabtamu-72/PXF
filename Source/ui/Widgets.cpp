#include "Widgets.h"
#include "KnobRenderer.h"
#include "../PluginProcessor.h"

namespace planets
{
namespace
{
constexpr float kStartAngle = juce::MathConstants<float>::pi * 1.25f;
constexpr float kEndAngle   = juce::MathConstants<float>::pi * 2.75f;
constexpr float kSweep      = kEndAngle - kStartAngle;

const juce::Identifier kStyleId ("planetsButtonStyle");

ButtonStyle styleOf (const juce::Button& b)
{
    const auto& v = b.getProperties()[kStyleId];
    return v.isVoid() ? ButtonStyle::key : (ButtonStyle) (int) v;
}

float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

/** Tileable grain: black and white specks at low alpha, laid over the panel colour. */
juce::Image& grainStore() { static juce::Image img; return img; }

const juce::Image& grainTile()
{
    auto& img = grainStore();
    if (! img.isValid()) img = []
    {
        constexpr int n = 192;
        juce::Image im (juce::Image::ARGB, n, n, true);
        juce::Random rng (0x91a7e5);
        juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
            {
                const float v = (rng.nextFloat() + rng.nextFloat() + rng.nextFloat()) / 1.5f - 1.0f;
                const float a = juce::jmin (1.0f, std::abs (v) * 0.16f);
                bd.setPixelColour (x, y, (v > 0.0f ? juce::Colours::white : juce::Colours::black).withAlpha (a));
            }
        return im;
    }();
    return img;
}

/** Inset field colour (combos, text fields): a step below the panel. */
juce::Colour fieldColour()
{
    const auto& t = theme();
    return t.light ? t.panel.darker (0.06f) : t.panel.interpolatedWith (t.bg, 0.5f);
}

/** A recessed field drawn from a path (so segmented controls can square their inner corners). */
void drawFieldPath (juce::Graphics& g, const juce::Path& p, juce::Rectangle<float> r, bool hover, bool focus)
{
    const auto& t = theme();
    // lit lower lip of the cut-out
    g.setColour (juce::Colours::white.withAlpha (t.light ? 0.55f : 0.045f));
    g.fillPath (p, juce::AffineTransform::translation (0.0f, 1.0f));
    auto base = fieldColour();
    if (hover) base = t.light ? base.darker (0.025f) : base.brighter (0.07f);
    g.setColour (base);
    g.fillPath (p);
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (p);
    g.setColour (juce::Colours::black.withAlpha (t.light ? 0.12f : 0.40f));
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.setColour (juce::Colours::black.withAlpha (t.light ? 0.05f : 0.16f));
    g.fillRect (r.getX(), r.getY() + 1.0f, r.getWidth(), 1.0f);
    if (focus)
    {
        g.setColour (t.accent.withAlpha (0.75f));
        g.strokePath (p, juce::PathStrokeType (2.0f));
    }
}

void drawField (juce::Graphics& g, juce::Rectangle<float> r, bool hover, bool focus, float radius = 5.0f)
{
    juce::Path p;
    p.addRoundedRectangle (r, radius);
    drawFieldPath (g, p, r, hover, focus);
}

/** A raised key cap. */
void drawKey (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool down, float radius)
{
    const auto& t = theme();
    g.setColour (juce::Colours::black.withAlpha (t.light ? 0.16f : 0.50f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), radius);
    auto k = r.withTrimmedBottom (down ? 0.0f : 1.0f).translated (0.0f, down ? 1.0f : 0.0f);
    auto top = t.light ? t.panel.brighter (0.30f) : t.panel.brighter (0.20f);
    auto bot = t.light ? t.panel.brighter (0.04f) : t.panel.brighter (0.05f);
    if (over) { top = top.brighter (0.06f); bot = bot.brighter (0.06f); }
    if (down) std::swap (top, bot);
    juce::ColourGradient cg (top, 0.0f, k.getY(), bot, 0.0f, k.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRoundedRectangle (k, radius);
    g.setColour (juce::Colours::white.withAlpha (t.light ? 0.65f : (down ? 0.03f : 0.09f)));
    g.fillRect (k.getX() + radius, k.getY() + 0.5f, k.getWidth() - radius * 2.0f, 1.0f);
    g.setColour (t.light ? t.outline.darker (0.15f) : juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (k.reduced (0.5f), radius, 1.0f);
}

void drawIcon (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name, juce::Colour c)
{
    const auto m = r.getCentre();
    juce::Path p;
    if (name == "<" || name == ">")
    {
        const float s = name == "<" ? -1.0f : 1.0f;
        p.startNewSubPath (m.x - 2.0f * s, m.y - 4.5f);
        p.lineTo (m.x + 2.5f * s, m.y);
        p.lineTo (m.x - 2.0f * s, m.y + 4.5f);
    }
    else if (name == "x")
    {
        p.startNewSubPath (m.x - 3.5f, m.y - 3.5f); p.lineTo (m.x + 3.5f, m.y + 3.5f);
        p.startNewSubPath (m.x + 3.5f, m.y - 3.5f); p.lineTo (m.x - 3.5f, m.y + 3.5f);
    }
    else if (name == "menu")
    {
        for (int i = -1; i <= 1; ++i)
        {
            p.startNewSubPath (m.x - 6.0f, m.y + (float) i * 4.5f);
            p.lineTo (m.x + 6.0f, m.y + (float) i * 4.5f);
        }
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** A small read-out pill (the value under a knob, tooltips). */
void drawPill (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& s, juce::Colour fill, juce::Colour ink)
{
    const auto f = Fonts::mono (13.0f);
    const float h = juce::jmin (area.getHeight(), 15.0f);
    const float w = juce::jmin (area.getWidth(), textWidth (f, s) + 12.0f);
    const auto r = juce::Rectangle<float> (w, h).withCentre (area.getCentre());
    g.setColour (fill);
    g.fillRoundedRectangle (r, h * 0.5f);
    g.setColour (ink);
    g.setFont (f);
    g.drawFittedText (s, r.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
}

/** A patch socket: nickel nut, dark hole that lights up with the source's value. */
void drawJack (juce::Graphics& g, juce::Rectangle<float> r, float level, bool hover)
{
    const auto& t = theme();
    const auto c = r.getCentre();
    const float R = r.getWidth() * 0.5f;
    g.setColour (juce::Colours::black.withAlpha (t.light ? 0.22f : 0.5f));
    g.fillEllipse (r.translated (0.0f, 1.0f));
    juce::ColourGradient nut (juce::Colour (hover ? 0xfff2f2f0 : 0xffdcdcd8), c.x - R * 0.7f, c.y - R * 0.8f,
                              juce::Colour (0xff6c6d70), c.x + R * 0.7f, c.y + R * 0.9f, false);
    g.setGradientFill (nut);
    g.fillEllipse (r);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (r.reduced (0.5f), 0.8f);
    const float hr = R * 0.52f;
    const auto hole = juce::Rectangle<float> (hr * 2.0f, hr * 2.0f).withCentre (c);
    g.setColour (juce::Colour (0xff0b0b0c));
    g.fillEllipse (hole);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (hole, 0.8f);
    // the source's value lights a ring deep inside the socket
    const float lv = juce::jlimit (0.0f, 1.0f, level);
    if (lv > 0.02f)
    {
        const float rw = juce::jmax (1.2f, hr * 0.30f);
        g.setColour (t.accent.withAlpha (0.12f * lv));
        g.drawEllipse (hole.reduced (hr * 0.18f), rw * 2.2f);
        g.setColour (t.accent.withAlpha (0.25f + 0.75f * lv));
        g.drawEllipse (hole.reduced (hr * 0.30f), rw);
    }
}
} // namespace

void releaseGrain() { grainStore() = {}; }

void setButtonStyle (juce::Button& b, ButtonStyle s)
{
    b.getProperties().set (kStyleId, (int) s);
    b.repaint();
}

// --------------------------------------------------------------------------------------------
void fillPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour base)
{
    const auto& t = theme();
    if (base.isTransparent()) base = t.panel;
    g.setColour (base);
    if (radius > 0.0f) g.fillRoundedRectangle (r, radius);
    else g.fillRect (r);
    if (t.grain > 0.0f)
    {
        g.setTiledImageFill (grainTile(), 0, 0, juce::jmin (1.0f, t.grain));
        if (radius > 0.0f) g.fillRoundedRectangle (r, radius);
        else g.fillRect (r);
    }
}

void drawWell (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    const auto& t = theme();
    g.setColour (juce::Colours::white.withAlpha (t.light ? 0.6f : 0.055f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), radius);
    g.setColour (t.bg);
    g.fillRoundedRectangle (r, radius);
    juce::Path clip;
    clip.addRoundedRectangle (r, radius);
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (clip);
    const float sh = juce::jmin (12.0f, r.getHeight() * 0.3f);
    juce::ColourGradient top (juce::Colours::black.withAlpha (0.5f), 0.0f, r.getY(),
                              juce::Colours::black.withAlpha (0.0f), 0.0f, r.getY() + sh, false);
    g.setGradientFill (top);
    g.fillRect (r.withHeight (sh));
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

juce::Colour wellText()
{
    const auto& t = theme();
    return t.light ? t.panel.brighter (0.5f) : t.text;
}

juce::Colour wellDim()
{
    const auto& t = theme();
    return t.light ? wellText().withAlpha (0.73f) : t.dim;
}

juce::Colour wellGrid() { return wellText().withAlpha (0.08f); }

void drawLed (juce::Graphics& g, juce::Point<float> c, float rad, float level)
{
    const auto& t = theme();
    level = juce::jlimit (0.0f, 1.0f, level);
    g.setColour (juce::Colours::black.withAlpha (t.light ? 0.30f : 0.55f));
    g.fillEllipse (c.x - rad - 1.0f, c.y - rad - 1.0f, (rad + 1.0f) * 2.0f, (rad + 1.0f) * 2.0f);
    const auto off = t.accent.withMultipliedBrightness (0.28f).withMultipliedSaturation (0.55f);
    if (level > 0.02f)
    {
        g.setColour (t.accent.withAlpha (0.16f * level));
        g.fillEllipse (c.x - rad * 2.3f, c.y - rad * 2.3f, rad * 4.6f, rad * 4.6f);
    }
    g.setColour (off.interpolatedWith (t.accent.brighter (0.15f), level));
    g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f + 0.5f * level));
    g.fillEllipse (c.x - rad * 0.5f, c.y - rad * 0.62f, rad * 0.55f, rad * 0.42f);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool active, juce::Colour)
{
    const auto& t = theme();
    g.setColour (t.outline);
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (active ? t.text : t.dim);
        g.setFont (Fonts::ui (14.0f, true));
        g.drawText (sentenceCase (title), r.reduced (13.0f, 0.0f).removeFromTop (27.0f), juce::Justification::centredLeft, false);
    }
}

void drawGroove (juce::Graphics& g, float x0, float x1, float y)
{
    const auto& t = theme();
    g.setColour (juce::Colours::black.withAlpha (t.light ? 0.16f : 0.5f));
    g.fillRect (x0, y, x1 - x0, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (t.light ? 0.55f : 0.05f));
    g.fillRect (x0, y + 1.0f, x1 - x0, 1.0f);
}

juce::String sourceLabel (int src)
{
    const auto& names = ParamRegistry::modSourceShortNames();
    if (src < 0 || src >= names.size()) return {};
    auto s = names[src];
    int i = s.length();
    while (i > 0 && juce::CharacterFunctions::isDigit (s[i - 1])) --i;
    if (i > 1 && i < s.length()) s = s.substring (0, i) + " " + s.substring (i);
    return sentenceCase (s);
}

// --------------------------------------------------------------------------------------------
PlanetsLookAndFeel::PlanetsLookAndFeel() { applyTheme(); }

void PlanetsLookAndFeel::applyTheme()
{
    cur = &theme();
    const auto& t = *cur;
    using namespace juce;
    auto scheme = t.light ? getLightColourScheme() : getDarkColourScheme();
    scheme.setUIColour (ColourScheme::windowBackground, t.panel);
    scheme.setUIColour (ColourScheme::widgetBackground, fieldColour());
    scheme.setUIColour (ColourScheme::menuBackground, t.panel);
    scheme.setUIColour (ColourScheme::outline, t.outline);
    scheme.setUIColour (ColourScheme::defaultText, t.text);
    scheme.setUIColour (ColourScheme::defaultFill, t.accent);
    scheme.setUIColour (ColourScheme::highlightedText, t.text);
    scheme.setUIColour (ColourScheme::highlightedFill, t.text.withAlpha (0.08f));
    scheme.setUIColour (ColourScheme::menuText, t.text);
    setColourScheme (scheme);
    setColour (ResizableWindow::backgroundColourId, t.panel);
    setColour (PopupMenu::backgroundColourId, t.panel);
    setColour (PopupMenu::textColourId, t.text);
    setColour (PopupMenu::headerTextColourId, t.dim);
    setColour (PopupMenu::highlightedBackgroundColourId, t.text.withAlpha (0.08f));
    setColour (PopupMenu::highlightedTextColourId, t.text);
    setColour (ComboBox::backgroundColourId, fieldColour());
    setColour (ComboBox::textColourId, t.text);
    setColour (ComboBox::outlineColourId, t.outline);
    setColour (ComboBox::arrowColourId, t.dim);
    setColour (ComboBox::buttonColourId, t.panel);
    setColour (ComboBox::focusedOutlineColourId, t.accent);
    setColour (TextButton::buttonColourId, t.panel);
    setColour (TextButton::buttonOnColourId, t.panel);
    setColour (TextButton::textColourOffId, t.text);
    setColour (TextButton::textColourOnId, t.text);
    setColour (Label::textColourId, t.text);
    setColour (Label::textWhenEditingColourId, t.text);
    setColour (Label::backgroundWhenEditingColourId, fieldColour());
    setColour (Label::outlineWhenEditingColourId, t.accent.withAlpha (0.7f));
    setColour (TextEditor::backgroundColourId, fieldColour());
    setColour (TextEditor::textColourId, t.text);
    setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    setColour (TextEditor::focusedOutlineColourId, t.accent.withAlpha (0.75f));
    setColour (TextEditor::highlightColourId, t.accent.withAlpha (0.3f));
    setColour (TextEditor::highlightedTextColourId, t.text);
    setColour (CaretComponent::caretColourId, t.accent);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    setColour (ListBox::outlineColourId, Colours::transparentBlack);
    setColour (ListBox::textColourId, t.text);
    setColour (ScrollBar::thumbColourId, t.text.withAlpha (0.25f));
    setColour (ScrollBar::trackColourId, Colours::transparentBlack);
    setColour (Slider::thumbColourId, t.text);
    setColour (Slider::trackColourId, t.outline);
    setColour (Slider::backgroundColourId, fieldColour());
    setColour (Slider::textBoxTextColourId, t.text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, t.accent.withAlpha (0.3f));
    setColour (ToggleButton::textColourId, t.text);
    setColour (ToggleButton::tickColourId, t.accent);
    setColour (ToggleButton::tickDisabledColourId, t.dim);
    setColour (AlertWindow::backgroundColourId, t.panel);
    setColour (AlertWindow::textColourId, t.text);
    setColour (AlertWindow::outlineColourId, t.outline);
    setColour (TooltipWindow::backgroundColourId, t.text);
    setColour (TooltipWindow::textColourId, t.panel);
    setColour (TooltipWindow::outlineColourId, Colours::transparentBlack);
    setColour (DirectoryContentsDisplayComponent::highlightColourId, t.text.withAlpha (0.1f));
    setColour (DirectoryContentsDisplayComponent::textColourId, t.text);
    setColour (FileChooserDialogBox::titleTextColourId, t.text);
}

juce::Typeface::Ptr PlanetsLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return Fonts::ui (f.getHeight(), f.isBold()).getTypefacePtr();
    return LookAndFeel_V4::getTypefaceForFont (f);
}

juce::Font PlanetsLookAndFeel::getComboBoxFont (juce::ComboBox& b) { return Fonts::ui (juce::jmin (15.0f, (float) b.getHeight() * 0.66f)); }
juce::Font PlanetsLookAndFeel::getPopupMenuFont() { return Fonts::ui (15.0f); }
juce::Font PlanetsLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return Fonts::ui (juce::jmin (15.0f, (float) h * 0.56f)); }
juce::Font PlanetsLookAndFeel::getLabelFont (juce::Label& l) { return l.getFont(); }

juce::Label* PlanetsLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (Fonts::mono (13.0f));
    l->setJustificationType (juce::Justification::centredRight);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::textColourId, palette().text);
    return l;
}

void PlanetsLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto& t = palette();
    const bool over = box.isMouseOver (true) && box.isEnabled();
    drawField (g, { 0.0f, 0.0f, (float) w, (float) h - 1.0f }, over, box.hasKeyboardFocus (false), juce::jmin (5.0f, (float) h * 0.25f));
    const float cx = (float) w - 11.0f, cy = (float) h * 0.5f - 0.5f;
    juce::Path p;
    p.startNewSubPath (cx - 3.5f, cy - 1.75f);
    p.lineTo (cx, cy + 1.75f);
    p.lineTo (cx + 3.5f, cy - 1.75f);
    g.setColour ((over ? t.text : t.dim).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.5f));
    g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void PlanetsLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (3, 0, box.getWidth() - 21, box.getHeight() - 1);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
    label.setColour (juce::Label::textColourId, box.isEnabled() ? palette().text : palette().dim);
}

void PlanetsLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    over = over && b.isEnabled();
    if (b.getButtonText() == "<" || b.getButtonText() == ">")
    {
        if (over || down)
        {
            g.setColour (palette().text.withAlpha (down ? 0.15f : 0.075f));
            g.fillEllipse (r.withSizeKeepingCentre (26, 26));
        }
        return;
    }
    switch (styleOf (b))
    {
        case ButtonStyle::overlay:
        {
            const bool on = b.getToggleState();
            auto frame = r.reduced (1.5f);
            g.setColour (juce::Colour (0xff070910).withAlpha (down || on ? 0.95f : 0.70f));
            g.fillRoundedRectangle (frame, 5);
            g.setColour (wellText().withAlpha (b.hasKeyboardFocus (false) || on ? 0.86f : over ? 0.65f : 0.26f));
            g.drawRoundedRectangle (frame, 5, 1);
            return;
        }
        case ButtonStyle::tab:
            return;
        case ButtonStyle::segment:
        {
            const bool l = b.isConnectedOnLeft(), rr = b.isConnectedOnRight();
            const auto f = r.withTrimmedBottom (1.0f);
            juce::Path p;
            p.addRoundedRectangle (f.getX(), f.getY(), f.getWidth(), f.getHeight(), 6.0f, 6.0f, ! l, ! rr, ! l, ! rr);
            drawFieldPath (g, p, f, false, false);
            if (b.getToggleState())
                drawKey (g, f.reduced (3.0f).withTrimmedLeft (l ? -1.0f : 0.0f).withTrimmedRight (rr ? -1.0f : 0.0f), over, down, 4.0f);
            return;
        }
        case ButtonStyle::icon:
        case ButtonStyle::led:
        case ButtonStyle::key:
        default:
            drawKey (g, r.reduced (0.5f, 0.0f).withTrimmedBottom (0.5f), over, down || b.getToggleState(), 5.0f);
            return;
    }
}

void PlanetsLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const auto& t = palette();
    const auto style = styleOf (b);
    const auto raw = b.getButtonText();
    const auto text = b.getProperties().contains ("asWritten") ? raw : sentenceCase (raw);
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    over = over && b.isEnabled();

    if (style == ButtonStyle::icon || raw == "<" || raw == ">" || raw == "x" || raw == "menu")
    {
        drawIcon (g, r.withTrimmedBottom (1.0f), raw, (over ? t.text : t.text.withAlpha (0.78f)).withMultipliedAlpha (alpha));
        return;
    }
    switch (style)
    {
        case ButtonStyle::overlay:
            g.setFont (Fonts::ui (15.5f, on));
            g.setColour (wellText().withAlpha (over || on ? 1.0f : 0.9f));
            g.drawText (text, r, juce::Justification::centred);
            return;
        case ButtonStyle::tab:
        {
            g.setFont (on ? Fonts::title (16.5f) : Fonts::ui (16.5f));
            g.setColour ((on || over ? t.text : t.dim).withMultipliedAlpha (alpha));
            g.drawText (text, r, juce::Justification::centred, false);
            if (on)
            {
                const float tw = textWidth (g.getCurrentFont(), text);
                g.setColour (t.accent);
                g.fillEllipse (r.getCentreX() - tw * 0.5f - 9.0f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
            }
            if (b.hasKeyboardFocus (false))
            {
                g.setColour (t.text.withAlpha (0.66f));
                g.drawRoundedRectangle (r.reduced (2), 4.0f, 1.0f);
            }
            return;
        }
        case ButtonStyle::segment:
            g.setFont (Fonts::ui (juce::jmin (15.0f, r.getHeight() * 0.5f)));
            g.setColour ((on ? t.text : (over ? t.text.withAlpha (0.85f) : t.dim)).withMultipliedAlpha (alpha));
            g.drawText (text, r.withTrimmedBottom (1.0f), juce::Justification::centred, false);
            return;
        case ButtonStyle::led:
        {
            const float lr = juce::jlimit (2.2f, 3.2f, r.getHeight() * 0.12f);
            drawLed (g, { r.getX() + 9.0f + lr, r.getCentreY() - 0.5f }, lr, on ? 1.0f : 0.0f);
            g.setFont (getTextButtonFont (b, b.getHeight()));
            g.setColour ((on ? t.text : t.text.withAlpha (0.72f)).withMultipliedAlpha (alpha));
            g.drawFittedText (text, r.withTrimmedLeft (14.0f + lr * 2.0f).withTrimmedRight (5.0f).withTrimmedBottom (1.0f).toNearestInt(),
                              juce::Justification::centred, 1, 0.8f);
            return;
        }
        case ButtonStyle::icon:
        case ButtonStyle::key:
        default:
            g.setFont (getTextButtonFont (b, b.getHeight()));
            g.setColour ((on ? t.accent : (over ? t.text : t.text.withAlpha (0.86f))).withMultipliedAlpha (alpha));
            g.drawFittedText (text, r.reduced (6.0f, 0.0f).withTrimmedBottom (1.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
            return;
    }
}

void PlanetsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool down)
{
    const auto& t = palette();
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    over = over && b.isEnabled();
    const auto text = sentenceCase (b.getButtonText());
    const float kh = juce::jmin (20.0f, r.getHeight());
    const float lr = juce::jlimit (2.2f, 3.0f, kh * 0.14f);
    if (text.isEmpty())
    {
        const float kw = juce::jmin (r.getWidth(), kh + 6.0f);
        const juce::Rectangle<float> k (r.getX(), r.getCentreY() - kh * 0.5f, kw, kh);
        drawKey (g, k, over, down, 4.0f);
        drawLed (g, k.getCentre().translated (0.0f, -0.5f), lr, on ? 1.0f : 0.0f);
        return;
    }
    const auto f = Fonts::ui (juce::jmin (14.5f, kh * 0.74f));
    const float kw = juce::jmin (r.getWidth(), textWidth (f, text) + lr * 2.0f + 25.0f);
    const juce::Rectangle<float> k (r.getX(), r.getCentreY() - kh * 0.5f, kw, kh);
    drawKey (g, k, over, down, 4.0f);
    drawLed (g, { k.getX() + 8.0f + lr, k.getCentreY() - 0.5f }, lr, on ? 1.0f : 0.0f);
    g.setFont (f);
    g.setColour ((on ? t.text : t.text.withAlpha (0.72f)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (text, k.withTrimmedLeft (13.0f + lr * 2.0f).withTrimmedRight (6.0f).withTrimmedBottom (1.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.8f);
}

void PlanetsLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    // a tick ruler: ticks between zero and the value are printed solid, the ones near the needle stand taller
    const auto& t = palette();
    const float cy = (float) y + (float) h * 0.5f;
    const float x0 = (float) x + 3.0f, x1 = (float) (x + w) - 3.0f;
    const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zero = bip ? (float) x + (float) s.valueToProportionOfLength (0.0) * (float) w : x0;
    const int n = juce::jmax (8, (int) ((x1 - x0) / 5.0f));
    const float base = juce::jmin (7.0f, (float) h * 0.36f);
    const float a = juce::jmin (zero, pos) - 0.5f, b = juce::jmax (zero, pos) + 0.5f;
    const float alpha = s.isEnabled() ? 1.0f : 0.45f;
    for (int i = 0; i <= n; ++i)
    {
        const float tx = x0 + (x1 - x0) * (float) i / (float) n;
        const float d = (tx - pos) / 8.0f;
        const float bump = std::exp (-d * d);
        const bool major = (i * 4) % n < 4;
        const float len = base * (major ? 1.0f : 0.7f) * (1.0f + 0.8f * bump);
        const bool lit = tx >= a && tx <= b;
        g.setColour (t.text.withAlpha ((lit ? 0.85f : 0.24f) * alpha));
        g.fillRect (std::round (tx) - 0.5f, cy - len * 0.5f, 1.0f, len);
    }
    g.setColour (t.text.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (pos - 1.0f, cy - (float) h * 0.42f, 2.0f, (float) h * 0.84f, 1.0f);
}

void PlanetsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto& t = palette();
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    auto look = KnobLook::fromTheme (t);
    if (size < 34.0f) look.knurl = false;
    KnobRenderer::draw (g, r.withSizeKeepingCentre (size, size), start + pos * (end - start), look, t.pointer,
                        s.isEnabled() ? 1.0f : 0.5f);
}

void PlanetsLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    const auto& t = palette();
    g.fillAll (t.light ? t.panel.brighter (0.12f) : t.panel.brighter (0.05f));
    g.setColour (t.light ? t.outline.darker (0.1f) : juce::Colours::black.withAlpha (0.6f));
    g.drawRect (0, 0, w, h);
}

void PlanetsLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                            const juce::String& shortcutKeyText, const juce::Drawable*, const juce::Colour* textColour)
{
    const auto& t = palette();
    if (isSeparator)
    {
        g.setColour (t.outline);
        g.fillRect (area.getX() + 10, area.getCentreY(), area.getWidth() - 20, 1);
        return;
    }
    auto r = area.toFloat().reduced (3.0f, 1.0f);
    if (isHighlighted && isActive)
    {
        g.setColour (t.text.withAlpha (t.light ? 0.09f : 0.08f));
        g.fillRoundedRectangle (r, 5.0f);
    }
    auto tr = r.reduced (8.0f, 0.0f);
    auto tick = tr.removeFromLeft (14.0f);
    if (isTicked)
    {
        g.setColour (t.accent);
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (tick.getCentre()));
    }
    const auto ink = (textColour != nullptr ? *textColour : t.text).withMultipliedAlpha (isActive ? 1.0f : 0.4f);
    if (hasSubMenu)
    {
        auto ar = tr.removeFromRight (12.0f);
        drawIcon (g, ar, ">", ink.withMultipliedAlpha (0.7f));
    }
    g.setColour (ink);
    g.setFont (getPopupMenuFont());
    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour (t.dim);
        g.drawText (shortcutKeyText, tr, juce::Justification::centredRight, false);
        g.setColour (ink);
    }
    g.drawFittedText (text, tr.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void PlanetsLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    g.setColour (palette().dim);
    g.setFont (Fonts::ui (13.0f));
    g.drawFittedText (name, area.reduced (11, 0).withTrimmedTop (4), juce::Justification::centredLeft, 1, 0.8f);
}

void PlanetsLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                        int thumbStart, int thumbSize, bool over, bool down)
{
    const auto& t = palette();
    juce::Rectangle<float> th;
    if (vertical) th = { (float) x + 2.5f, (float) thumbStart + 2.0f, (float) w - 5.0f, (float) thumbSize - 4.0f };
    else          th = { (float) thumbStart + 2.0f, (float) y + 2.5f, (float) thumbSize - 4.0f, (float) h - 5.0f };
    g.setColour (t.text.withAlpha (down ? 0.45f : (over ? 0.35f : 0.2f)));
    g.fillRoundedRectangle (th, juce::jmin (th.getWidth(), th.getHeight()) * 0.5f);
}

void PlanetsLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    drawField (g, { 0.0f, 0.0f, (float) w, (float) h - 1.0f }, false, false, 5.0f);
    juce::ignoreUnused (e);
}

void PlanetsLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    if (e.hasKeyboardFocus (true) && ! e.isReadOnly())
    {
        g.setColour (palette().accent.withAlpha (0.75f));
        g.drawRoundedRectangle (1.0f, 1.0f, (float) w - 2.0f, (float) h - 3.0f, 5.0f, 1.5f);
    }
}

void PlanetsLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    const auto& t = palette();
    g.fillAll (juce::Colours::transparentBlack);
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (t.text);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (t.panel);
    g.setFont (Fonts::ui (14.0f));
    g.drawFittedText (text, r.reduced (10.0f, 4.0f).toNearestInt(), juce::Justification::centredLeft, 4, 0.9f);
}

juce::Rectangle<int> PlanetsLookAndFeel::getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    const auto f = Fonts::ui (14.0f);
    juce::AttributedString s;
    s.append (tip, f);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, 320.0f);
    const int w = (int) std::ceil (tl.getWidth()) + 22, h = (int) std::ceil (tl.getHeight()) + 10;
    return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 14,
                                 pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 18, w, h)
        .constrainedWithin (parent);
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
    setTooltip (d.name + (d.modulatable ? ". Drop a mod source here; Alt-drag sets its depth." : ""));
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
    const bool enabled = isEnabled();
    const bool hot = isMouseOverOrDragging() || editingMod;
    auto b = getLocalBounds().toFloat();
    auto caption = b.removeFromBottom (captionHeight);
    const float size = juce::jmin (b.getWidth(), b.getHeight());
    const auto sq = b.withSizeKeepingCentre (size, size);
    const auto c = sq.getCentre();
    const float outer = size * 0.5f - 1.0f;
    const float track = outer - 2.6f;
    const float inner = track - 1.5f;
    const float bodyR = track - juce::jlimit (3.0f, 5.5f, size * 0.067f);

    const float n = normOf (getValue());
    const float ang = kStartAngle + n * kSweep;
    const float zeroN = bipolarParam ? ParamRegistry::get().def (pidx).toNorm (0.0f) : 0.0f;
    const float lo = juce::jmin (zeroN, n) - 1.0e-4f, hi = juce::jmax (zeroN, n) + 1.0e-4f;
    const float mlo = modded ? juce::jlimit (0.0f, 1.0f, n + modLo) - 1.0e-4f : 2.0f;
    const float mhi = modded ? juce::jlimit (0.0f, 1.0f, n + modHi) + 1.0e-4f : -1.0f;
    const float alpha = enabled ? 1.0f : 0.45f;

    // The outer arc shows the modulation range independently of the base value.
    auto arc = [&] (float radius, float from, float to, juce::Colour colour, float width)
    {
        if (to - from < 0.001f) return;
        juce::Path path;
        path.addCentredArc (c.x, c.y, radius, radius, 0, kStartAngle + from * kSweep, kStartAngle + to * kSweep, true);
        g.setColour (colour.withMultipliedAlpha (alpha));
        g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const float stroke = juce::jlimit (1.45f, 2.6f, size * 0.034f);
    arc (track, 0, 1, t.text.withAlpha (t.light ? 0.24f : 0.16f), stroke);
    const auto colour = t.accent.interpolatedWith (t.text, hot ? 0.35f : 0.03f);
    if (dropHover) arc (track, 0, 1, t.accent, stroke + 0.65f);
    else arc (track, lo, hi, colour, stroke);
    if (modded) arc (outer, mlo, mhi, t.text.withAlpha (0.8f), 1.15f);
    if (bipolarParam)
    {
        g.setColour (t.text.withAlpha (0.65f * alpha));
        const float a = kStartAngle + zeroN * kSweep;
        g.drawLine ({ c.getPointOnCircumference (track - 1.6f, a), c.getPointOnCircumference (track + 1.6f, a) }, 1.0f);
    }

    if (numerals)
    {
        // printed end marks, tucked into the square's lower corners below the scale ends
        g.setFont (Fonts::mono (11.0f));
        g.setColour (t.dim.withMultipliedAlpha (alpha));
        const auto p0 = c.getPointOnCircumference (outer, kStartAngle);
        const auto p1 = c.getPointOnCircumference (outer, kStartAngle + kSweep);
        g.drawText ("0", juce::Rectangle<float> (14.0f, 12.0f).withCentre (p0.translated (-2.0f, 7.0f)), juce::Justification::centred, false);
        g.drawText ("10", juce::Rectangle<float> (18.0f, 12.0f).withCentre (p1.translated (3.0f, 7.0f)), juce::Justification::centred, false);
    }

    // the cap
    auto look = KnobLook::fromTheme (t);
    if (bodyR * 2.0f < 34.0f) look.knurl = false;
    const auto bodyRect = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (c);
    KnobRenderer::draw (g, bodyRect, ang, look, t.pointer, enabled ? 1.0f : 0.55f);

    // live modulated position: an accent needle across the scale
    if (modded && live >= 0.0f && ! dropHover)
    {
        const float a = kStartAngle + juce::jlimit (0.0f, 1.0f, live) * kSweep;
        g.setColour (t.accent.withMultipliedAlpha (alpha));
        g.drawLine ({ c.getPointOnCircumference (inner - 1.0f, a), c.getPointOnCircumference (outer + 1.0f, a) }, 2.0f);
    }

    // caption, or the value in a pill while the knob is touched
    juce::String pill;
    auto pillFill = t.text, pillInk = t.panel;
    if (editingMod && editSlot >= 0)
    {
        const float amt = proc.engine.matrix.get (editSlot).amount;
        pill = (amt > 0.0f ? "+" : "") + juce::String (juce::roundToInt (amt * 100.0f)) + "%";
        pillFill = t.accent;
        pillInk = juce::Colour (0xff141414);
    }
    else if (hot)
        pill = getTextFromValue (getValue());

    if (captionHeight > 0.0f)
    {
        if (pill.isNotEmpty())
            drawPill (g, caption, pill, pillFill, pillInk);
        else if (label.isNotEmpty())
        {
            g.setColour (t.dim.withMultipliedAlpha (alpha));
            g.setFont (Fonts::ui (13.5f));
            g.drawFittedText (sentenceCase (label), caption.toNearestInt(), juce::Justification::centred, 1, 0.75f);
        }
    }
    else if (pill.isNotEmpty())
        drawPill (g, juce::Rectangle<float> (b.getWidth(), 15.0f).withCentre ({ c.x, sq.getBottom() - 7.5f }), pill, pillFill, pillInk);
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
    setTooltip (ParamRegistry::modSourceNames()[src] + ": drag onto any knob to modulate it");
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
    auto r = getLocalBounds().toFloat();
    const bool over = isMouseOver();
    if (selected)
    {
        g.setColour (t.text.withAlpha (0.08f));
        g.fillRoundedRectangle (r.reduced (1.0f), 5.0f);
    }
    const float jd = juce::jmin (r.getHeight() - 7.0f, 16.0f);
    const float jx = socketOnly ? r.getCentreX() : r.getX() + 4.0f + jd * 0.5f;
    const auto jr = juce::Rectangle<float> (jd, jd).withCentre ({ jx, r.getCentreY() });
    drawJack (g, jr, value, over);
    if (! socketOnly)
    {
        g.setColour (over || selected ? t.text : t.text.withAlpha (0.8f));
        g.setFont (Fonts::ui (13.5f));
        g.drawFittedText (sourceLabel (src), r.withTrimmedLeft (jr.getRight() - r.getX() + 5.0f).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.75f);
    }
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
        if (s >= msMacro1 && s <= msMacro8) continue;   // macros are dragged from their own sockets
        auto* c = chips.add (new ModChip (p, s));
        addAndMakeVisible (c);
    }
}

void ModStrip::resized()
{
    auto r = getLocalBounds();
    const int n = chips.size();
    const float w = (float) r.getWidth() / (float) juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
        chips[i]->setBounds (r.getX() + juce::roundToInt ((float) i * w), r.getY(), juce::roundToInt (w), r.getHeight());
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
    auto r = getLocalBounds().toFloat();
    auto caption = r.removeFromBottom (15.0f);
    const auto slot = r.reduced (1.0f, 1.0f);
    drawWell (g, slot, 5.0f);
    const auto wheel = slot.reduced (4.0f, 5.0f);
    const auto rubber = juce::Colour (0xff232325);
    juce::ColourGradient cg (rubber.darker (0.7f), 0.0f, wheel.getY(), rubber.darker (0.7f), 0.0f, wheel.getBottom(), false);
    cg.addColour (0.32, rubber.brighter (0.45f));
    cg.addColour (0.55, rubber.brighter (0.2f));
    g.setGradientFill (cg);
    g.fillRoundedRectangle (wheel, 3.0f);

    // ribs on a turning cylinder: they bunch up toward the top and bottom
    const float rot = (value - 0.5f) * 1.9f;
    const float halfH = wheel.getHeight() * 0.5f, cy = wheel.getCentreY();
    constexpr float step = 0.13f;
    const float first = rot - std::floor ((rot + 1.5f) / step) * step;
    for (float th = first; th < 1.5f; th += step)
    {
        const float y = cy + std::sin (th) * halfH;
        const float face = std::cos (th);
        g.setColour (juce::Colours::black.withAlpha (0.55f * face));
        g.fillRect (wheel.getX() + 1.0f, y, wheel.getWidth() - 2.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.09f * face));
        g.fillRect (wheel.getX() + 1.0f, y + 1.0f, wheel.getWidth() - 2.0f, 1.0f);
    }
    // index mark
    const float ym = cy - std::sin (rot) * (halfH - 3.0f);
    g.setColour (juce::Colour (0xffefede8).withAlpha (0.35f + 0.6f * std::cos (rot)));
    g.fillRoundedRectangle (wheel.getX() + 2.0f, ym - 1.5f, wheel.getWidth() - 4.0f, 3.0f, 1.5f);

    g.setColour (t.dim);
    g.setFont (Fonts::ui (13.0f));
    g.drawText (pitch ? "Pitch" : "Mod", caption, juce::Justification::centred, false);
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
    auto b = getLocalBounds().toFloat();
    drawWell (g, b, 3.0f);
    auto in = b.reduced (3.0f, 4.0f);
    const int segs = juce::jmax (6, (int) (in.getHeight() / 4.0f));
    const float sh = in.getHeight() / (float) segs;
    const auto ink = wellText();
    const auto ladder = [&] (juce::Rectangle<float> col, float v)
    {
        const float db = juce::Decibels::gainToDecibels (v, -60.0f);
        const int lit = juce::roundToInt (juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f) * (float) segs);
        for (int i = 0; i < segs; ++i)
        {
            const juce::Rectangle<float> s (col.getX(), col.getBottom() - (float) (i + 1) * sh + 0.5f, col.getWidth(), sh - 1.0f);
            const auto on = i >= segs - 2 ? t.accent : ink.withAlpha (0.85f);
            g.setColour (i < lit ? on : ink.withAlpha (0.07f));
            g.fillRect (s);
        }
    };
    auto left = in.removeFromLeft (in.getWidth() * 0.5f);
    ladder (left.withTrimmedRight (1.0f), l);
    ladder (in.withTrimmedLeft (1.0f), r);
}

// --------------------------------------------------------------------------------------------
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
} // namespace planets
