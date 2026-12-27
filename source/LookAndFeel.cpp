// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "LookAndFeel.h"

#include <BinaryData.h>

namespace tw
{
int knobDiameter (int width, int height)
{
    return juce::jmax (16, juce::jmin (width, height - kKnobNameHeight - kKnobValueHeight - kKnobGap, 64));
}

LookAndFeel::LookAndFeel()
    : regular_ (juce::Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize)),
      medium_ (juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize)),
      semiBold_ (juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize))
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, accent);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, accentDim);
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, panelEdge);
    setColour (juce::Slider::trackColourId, accent.withAlpha (0.08f));
    setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accentDim);
    setColour (juce::PopupMenu::highlightedTextColourId, accent);
    setColour (juce::PopupMenu::headerTextColourId, dim);
    setColour (juce::TextButton::buttonColourId, knob);
    setColour (juce::TextButton::buttonOnColourId, accentDim);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, accent);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, panelEdge);
    setColour (juce::TextEditor::backgroundColourId, field);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::highlightColourId, accentDim);
    setColour (juce::TextEditor::outlineColourId, panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::TooltipWindow::backgroundColourId, panel);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, panelEdge);
}

// the design's knob at 64 px: the range a ring of 32 px radius, the rim 26, the face 24, a pointer of 3 x 12 at the top of the rim
void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos, float start,
    float end, juce::Slider& slider)
{
    using namespace colours;
    const auto bounds = juce::Rectangle<float> (float (x), float (y), float (width), float (height));
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float unit = radius / 32.0f;
    const auto centre = bounds.getCentre();
    const float thickness = juce::jmax (2.0f, 3.0f * unit);
    const float arcRadius = radius - thickness * 0.5f;
    const float angle = start + pos * (end - start);
    const bool enabled = slider.isEnabled();

    juce::Path back;
    back.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, start, end, true);
    g.setColour (colours::track);
    g.strokePath (back, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // bipolar ranges (EQ, voicing) start their arc at zero
    const auto& range = slider.getNormalisableRange();
    const bool bipolar = range.start < 0.0 && range.end > 0.0;
    const float from = bipolar ? start + float (slider.valueToProportionOfLength (0.0)) * (end - start) : start;
    if (std::abs (angle - from) > 1e-3f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (enabled ? accent : off);
        g.strokePath (value, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (juce::Colours::black.withAlpha (0.12f)); // a soft shadow below the knob
    g.fillEllipse (juce::Rectangle<float> (52.0f * unit, 52.0f * unit).withCentre (centre.translated (0.0f, 1.5f * unit)));
    g.setColour (rim);
    g.fillEllipse (juce::Rectangle<float> (52.0f * unit, 52.0f * unit).withCentre (centre));
    const auto faceBounds = juce::Rectangle<float> (46.0f * unit, 46.0f * unit).withCentre (centre);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, centre.x, faceBounds.getY(), face.darker (0.06f), centre.x,
        faceBounds.getBottom(), false));
    g.fillEllipse (faceBounds);

    juce::Path needle;
    needle.addRoundedRectangle (-1.5f * unit, -25.0f * unit, 3.0f * unit, 12.0f * unit, unit);
    g.setColour (enabled ? colours::pointer : off);
    g.fillPath (needle, juce::AffineTransform::rotation (angle).translated (centre));
}

// a rotary knob with its value below: the dial on top, the room for the knob's name between (Knob), the value at the bottom
juce::Slider::SliderLayout LookAndFeel::getSliderLayout (juce::Slider& slider)
{
    if (!slider.isRotary() || slider.getTextBoxPosition() != juce::Slider::TextBoxBelow)
        return LookAndFeel_V4::getSliderLayout (slider);
    const auto r = slider.getLocalBounds();
    const int d = knobDiameter (r.getWidth(), r.getHeight());
    juce::Slider::SliderLayout layout;
    layout.sliderBounds = juce::Rectangle<int> (d, d).withCentre ({ r.getCentreX(), r.getY() + d / 2 });
    layout.textBoxBounds = juce::Rectangle<int> (r.getX(), r.getY() + d + kKnobGap + kKnobNameHeight, r.getWidth(), kKnobValueHeight);
    return layout;
}

// a pill: the track light blue when on, the thumb at the right in the accent; the text (if any) to the right
void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    using namespace colours;
    auto bounds = b.getLocalBounds().toFloat();
    const float h = juce::jmin (16.0f, bounds.getHeight());
    const auto pill = juce::Rectangle<float> (h * 1.75f, h).withY (bounds.getCentreY() - h * 0.5f).withX (bounds.getX() + 1.0f);
    const bool on = b.getToggleState();
    const bool enabled = b.isEnabled() && !b.getProperties()[locked]; // grey, its position kept (an effect while the chain is off)
    g.setColour (on && enabled ? toggleTrack : knob.darker (highlighted && enabled ? 0.06f : 0.0f));
    g.fillRoundedRectangle (pill, h * 0.5f);
    const float d = h - 6.0f;
    g.setColour (on && enabled ? accent : off.withAlpha (enabled ? 1.0f : 0.6f));
    g.fillEllipse (on ? pill.getRight() - d - 3.0f : pill.getX() + 3.0f, pill.getY() + 3.0f, d, d);
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (b.isEnabled() ? dim : off);
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (b.getButtonText(), bounds.withLeft (pill.getRight() + 8.0f), juce::Justification::centredLeft);
    }
}

// a flat button; a transparent one (a link such as "Reset to calibrated") draws nothing behind its text
void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& background, bool highlighted,
    bool down)
{
    if (background.isTransparent())
        return;
    auto c = background;
    if (down)
        c = colours::accentDim;
    else if (highlighted)
        c = c.darker (0.05f);
    g.setColour (c);
    g.fillRoundedRectangle (b.getLocalBounds().toFloat(), 6.0f);
}

// no frame: the field behind it is drawn by the panel; a chevron at the right
void LookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, float (width), float (height));
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 6.0f);
    if (box.hasKeyboardFocus (true))
    {
        g.setColour (colours::accent.withAlpha (0.5f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);
    }
    const float s = 8.0f, ax = float (width) - s - 6.0f, ay = float (height) * 0.5f - s * 0.25f;
    juce::Path chevron;
    chevron.startNewSubPath (ax, ay);
    chevron.lineTo (ax + s * 0.5f, ay + s * 0.5f);
    chevron.lineTo (ax + s, ay);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (0, 0, box.getWidth() - 20, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    if (box.getProperties()[big])
        return juce::FontOptions (19.0f);
    return juce::FontOptions (juce::jmin (14.0f, float (box.getHeight()) * 0.6f));
}

juce::Font LookAndFeel::getPopupMenuFont() { return juce::FontOptions (15.0f); }

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::FontOptions (juce::jmin (32.0f, float (buttonHeight) * 0.55f)).withStyle ("Medium");
}

// the about box: a white panel with a soft shadow and a thin edge
void LookAndFeel::drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics& g, const juce::Path& path, juce::Image&)
{
    juce::DropShadow (juce::Colours::black.withAlpha (0.25f), 14, { 0, 3 }).drawForPath (g, path);
    g.setColour (colours::panel);
    g.fillPath (path);
    g.setColour (colours::panelEdge);
    g.strokePath (path, juce::PathStrokeType (1.0f));
}

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& font)
{
    if (font.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
    {
        if (font.isBold())
            return semiBold_;
        if (font.getTypefaceStyle() == "Medium")
            return medium_;
        return regular_;
    }
    return LookAndFeel_V4::getTypefaceForFont (font);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (juce::FontOptions (readable (12.0f)).withStyle ("Medium"));
    l->setColour (juce::Label::textColourId, colours::accent);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}
} // namespace tw
