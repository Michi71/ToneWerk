// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// LookAndFeel.h - the ToneWerk look: light panels on a warm ground, a blue accent, rotary knobs with a value arc, pill switches
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace tw
{
namespace colours
{
    inline const juce::Colour background { 0xfff1f0eb }; // the window
    inline const juce::Colour header { 0xfffaf9f6 };     // the preset bar
    inline const juce::Colour panel { 0xffffffff };
    inline const juce::Colour panelEdge { 0xffccd3df }; // rules
    inline const juce::Colour track { 0xffa9b4c6 };     // the range of a knob
    inline const juce::Colour text { 0xff182941 };
    inline const juce::Colour dim { 0xff47546a };
    inline const juce::Colour off { 0xff6c7a8f }; // a switch that is off
    inline const juce::Colour accent { 0xff2453cd };
    inline const juce::Colour accentDim { 0xffdce5fc }; // the selection behind text
    inline const juce::Colour knob { 0xffe4e8f0 };      // buttons
    inline const juce::Colour field { 0xffe9edf4 };     // the preset field
    inline const juce::Colour browser { 0xffe7e9e8 };
    inline const juce::Colour module { 0xffe8ecf3 };   // an effect of the chain
    inline const juce::Colour moduleOn { 0xffe4ebfc }; // the effect whose details are open
    inline const juce::Colour rim { 0xff8798b3 };
    inline const juce::Colour face { 0xffeef2f8 };
    inline const juce::Colour pointer { 0xff183c91 };
    inline const juce::Colour badge { 0xffe0e8f9 };
    inline const juce::Colour badgeText { 0xff24498e };
    inline const juce::Colour toggleTrack { 0xffc8d7fb };
    inline const juce::Colour meterOff { 0xffd1d7e1 };
    inline const juce::Colour keyboardBack { 0xffdce1e8 };
    inline const juce::Colour whiteKey { 0xfffcfbf7 };
    inline const juce::Colour blackKey { 0xff24334a };
    inline const juce::Colour hot { 0xffe0523a }; // over the limiter's threshold
} // namespace colours

// the design's small type made larger for reading at a reduced window size, keeping the order of the sizes: up to 9 px -> 11.5 px,
// 9 to 14 px rising evenly to 14.5 px, above that half a pixel more
inline float readable (float size)
{
    return size <= 9.0f ? 11.5f : size <= 14.0f ? 11.5f + (size - 9.0f) * 0.6f : size + 0.5f;
}

// a knob's layout in a box of w x h: the dial on top, its name, then its value (LookAndFeel::getSliderLayout, Knob)
int knobDiameter (int width, int height);
inline constexpr int kKnobNameHeight = 19, kKnobValueHeight = 18, kKnobGap = 3;

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float startAngle,
        float endAngle, juce::Slider&) override;
    juce::Slider::SliderLayout getSliderLayout (juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& background, bool highlighted,
        bool down) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool down, int bx, int by, int bw, int bh,
        juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
    // Inter for the default sans-serif font: bold is drawn SemiBold, the style "Medium" Medium, the rest Regular
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    // properties of a control that change its look
    static constexpr const char* big = "twBig";       // a large value (the performance row)
    static constexpr const char* locked = "twLocked"; // a switch out of force (an effect while the chain is off)

private:
    juce::Typeface::Ptr regular_, medium_, semiBold_;
};
} // namespace tw
