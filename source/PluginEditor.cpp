// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "PluginEditor.h"

#include "Parameters.h"

#include <BinaryData.h>

namespace ids = tw::ids;
using juce::String;
using Family = tw::engines::Family;

namespace
{
String utf8 (const char* s) { return String::fromUTF8 (s); }
const String minus = String::fromUTF8 ("\xe2\x88\x92");

void drawText (juce::Graphics& g, const String& text, float x, float y, float size, juce::Colour colour, bool bold = false,
    float width = 400.0f, juce::Justification j = juce::Justification::topLeft)
{
    g.setColour (colour);
    g.setFont (juce::FontOptions (tw::readable (size), bold ? juce::Font::bold : juce::Font::plain));
    g.drawText (text, juce::Rectangle<float> (x, y, width, size * 1.4f), j, false);
}

// the design's medium weight (names, large values)
void drawMedium (juce::Graphics& g, const String& text, float x, float y, float size, juce::Colour colour, float width = 400.0f,
    juce::Justification j = juce::Justification::topLeft)
{
    g.setColour (colour);
    g.setFont (juce::FontOptions (tw::readable (size)).withStyle ("Medium"));
    g.drawText (text, juce::Rectangle<float> (x, y, width, size * 1.4f), j, false);
}

// a choice parameter in a ComboBox, attached; with a name above it (the effect details) or alone with a large value (the
// performance row)
class ChoiceBox : public juce::Component
{
public:
    ChoiceBox (juce::AudioProcessorValueTreeState& state, const char* id, const String& name, bool big = false) : big_ (big)
    {
        label_.setText (name, juce::dontSendNotification);
        label_.setJustificationType (juce::Justification::centred);
        label_.setFont (juce::FontOptions (tw::readable (12.0f)).withStyle ("Medium"));
        if (!big_)
            addAndMakeVisible (label_);
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id)))
            box_.addItemList (p->choices, 1);
        box_.getProperties().set (tw::LookAndFeel::big, big_);
        box_.setColour (juce::ComboBox::backgroundColourId, tw::colours::field);
        box_.attachMidiLearn (tw::learnui::of (state), id, tw::learnui::describe (name, id, Family::Tines));
        addAndMakeVisible (box_);
        attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, box_);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        if (big_)
        {
            box_.setBounds (r.withWidth (juce::jmin (r.getWidth(), 160)));
            return;
        }
        label_.setBounds (r.removeFromTop (18));
        box_.setBounds (r.withSizeKeepingCentre (r.getWidth() - 4, juce::jmin (26, r.getHeight())));
    }

private:
    bool big_;
    juce::Label label_;
    tw::Learnable<juce::ComboBox> box_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment_;
};

// a number parameter as a bar with its value inside, as in 0.4.0: filled up to the value (from zero for a range across zero),
// dragged sideways, reset by a double-click (the header, the performance row)
class NumberBar : public juce::Component
{
public:
    NumberBar (juce::AudioProcessorValueTreeState& state, const char* id, const String& tooltip, bool big = false)
        : parameter_ (state.getParameter (id)), size_ (big ? 16.0f : 14.0f)
    {
        bar_.setSliderStyle (juce::Slider::LinearBar);
        bar_.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        bar_.setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
        bar_.setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        bar_.attachMidiLearn (tw::learnui::of (state), id, tooltip);
        bar_.onValueChange = [this] { repaint(); };
        addAndMakeVisible (bar_);
        attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, bar_);
        if (parameter_ != nullptr)
            bar_.setDoubleClickReturnValue (true, double (parameter_->convertFrom0to1 (parameter_->getDefaultValue())));
    }
    void resized() override { bar_.setBounds (getLocalBounds()); }
    void paint (juce::Graphics& g) override
    {
        using namespace tw::colours;
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (field);
        g.fillRoundedRectangle (r, 5.0f);
        if (parameter_ != nullptr)
        {
            const auto& range = parameter_->getNormalisableRange();
            const float zero = range.start < 0.0f && range.end > 0.0f ? range.convertTo0to1 (0.0f) : 0.0f;
            const float value = parameter_->getValue();
            const float x0 = r.getX() + r.getWidth() * juce::jmin (zero, value), x1 = r.getX() + r.getWidth() * juce::jmax (zero, value);
            g.saveState();
            g.reduceClipRegion (getLocalBounds());
            juce::Path clip;
            clip.addRoundedRectangle (r, 5.0f);
            g.reduceClipRegion (clip);
            g.setColour (accent.withAlpha (0.28f));
            g.fillRect (juce::Rectangle<float> (x0, r.getY(), juce::jmax (1.0f, x1 - x0), r.getHeight()));
            g.restoreState();
        }
        g.setColour (panelEdge);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (parameter_ == nullptr)
            return;
        g.setColour (tw::colours::text);
        g.setFont (juce::FontOptions (size_).withStyle ("Medium"));
        g.drawText (parameter_->getCurrentValueAsText().replace ("-", minus), getLocalBounds(), juce::Justification::centred, true);
    }

private:
    juce::RangedAudioParameter* parameter_;
    float size_;
    tw::Learnable<juce::Slider> bar_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment_;
};

// the output level as in the design: its peak in dB, a row of segments per channel from -48 to 0 dBFS (peak, falling back
// slowly; red over the limiter's threshold) and LIM, lit while the limiter holds a peak back
class LevelMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LevelMeter (PluginProcessor& p) : processor_ (p)
    {
        setTooltip ("Output level, -48 to 0 dBFS. Red is over the limiter's threshold; LIM lights while it holds a peak back.");
        startTimerHz (30);
    }
    void paint (juce::Graphics& g) override
    {
        using namespace tw::colours;
        drawText (g, "OUTPUT", 0.0f, 6.0f, 9.0f, dim, true);
        const float peak = juce::jmax (level_[0], level_[1]);
        const auto db = peak > 0.0001f ? String (juce::Decibels::gainToDecibels (peak), 1).replace ("-", minus) + " dB"
                                       : minus + utf8 ("\xe2\x88\x9e dB");
        drawText (g, db, 110.0f, 2.0f, 15.0f, text, false, 100.0f, juce::Justification::topRight);
        const float mark = position (tw::Limiter::kThreshold);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float y = ch == 0 ? 34.0f : 50.0f;
            drawText (g, ch == 0 ? "L" : "R", 0.0f, y - 3.0f, 9.0f, dim);
            const int lit = juce::roundToInt (position (level_[ch]) * float (kSegments));
            for (int i = 0; i < kSegments; ++i)
            {
                const float at = (float (i) + 0.5f) / float (kSegments);
                g.setColour (i < lit ? (at > mark ? hot : accent) : meterOff);
                g.fillRoundedRectangle (16.0f + 6.8f * float (i), y, 4.8f, 8.0f, 1.0f);
            }
        }
        drawText (g, minus + "48", 16.0f, 69.0f, 9.0f, dim);
        drawText (g, minus + "12", 16.0f + 6.8f * 0.75f * float (kSegments) - 6.0f, 69.0f, 9.0f, dim);
        drawText (g, "0", 16.0f + 6.8f * float (kSegments) - 6.0f, 69.0f, 9.0f, dim);
        drawText (g, "LIM", 208.0f, 36.0f, 9.0f, limiting_ > 0 ? hot : dim, limiting_ > 0);
    }

private:
    static constexpr int kSegments = 27;
    static float position (float gain) // 0..1 along the row
    {
        return juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (gain, -48.0f) / 48.0f);
    }
    void timerCallback() override
    {
        const auto now = processor_.takeOutputLevel();
        const float fall = 0.89f; // -1 dB a frame: 30 dB/s
        const float before[] { level_[0], level_[1] };
        level_[0] = juce::jmax (now.left, level_[0] * fall);
        level_[1] = juce::jmax (now.right, level_[1] * fall);
        const int was = limiting_;
        limiting_ = now.limiterGain < 0.999f ? 9 : juce::jmax (0, limiting_ - 1); // stays lit for 0.3 s
        const bool moved = std::abs (position (level_[0]) - position (before[0])) > 1e-4f
                           || std::abs (position (level_[1]) - position (before[1])) > 1e-4f;
        if (moved || (was > 0) != (limiting_ > 0))
            repaint();
    }

    PluginProcessor& processor_;
    float level_[2] { 0.0f, 0.0f };
    int limiting_ = 0;
};

// CPU load bar: 0–100 % of the audio block budget, with an overload indicator above 100 %
class CpuMeter : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit CpuMeter (PluginProcessor& p) : processor_ (p)
    {
        setTooltip ("Audio thread CPU load: time spent in processBlock as a percentage of the block's real-time budget. "
                    "Over 100 % means the block took longer than it had — expect crackles.");
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace tw::colours;
        const bool over = load_ > 1.0f;
        const float w = float (getWidth()), h = float (getHeight());

        // CPU chip icon: a small square with pins on the sides, left of the bar
        const float iconSize = h - 4.0f;
        const float ix = 0.0f, iy = (h - iconSize) * 0.5f;
        const float pinLen = 3.0f, pinGap = iconSize / 4.0f;
        const juce::Colour iconCol = over ? hot : dim;
        g.setColour (iconCol);
        g.drawRoundedRectangle (ix + pinLen, iy, iconSize - pinLen * 2.0f, iconSize, 1.5f, 1.0f);
        // top/bottom pins
        for (int i = 1; i <= 2; ++i)
        {
            const float px = ix + pinLen + pinGap * float (i) - pinGap * 0.5f;
            g.fillRect (px, iy, 1.0f, pinLen);
            g.fillRect (px, iy + iconSize - pinLen, 1.0f, pinLen);
        }
        // left/right pins
        for (int i = 1; i <= 2; ++i)
        {
            const float py = iy + pinGap * float (i) - pinGap * 0.5f;
            g.fillRect (ix, py, pinLen, 1.0f);
            g.fillRect (ix + iconSize - pinLen, py, pinLen, 1.0f);
        }

        // bar: fills the remaining width to the right of the icon
        const float gap = 4.0f;
        const float bx = iconSize + gap, bw = w - bx, bh = h - 4.0f, by = (h - bh) * 0.5f;
        g.setColour (meterOff);
        g.fillRoundedRectangle (bx, by, bw, bh, 2.0f);
        const float fill = juce::jmin (load_, 1.0f) * bw;
        if (fill > 0.0f)
        {
            g.setColour (over ? hot : (load_ > 0.75f ? juce::Colour (0xffddaa00) : accent));
            g.fillRoundedRectangle (bx, by, fill, bh, 2.0f);
        }
        if (over)
        {
            g.setColour (hot);
            g.fillRoundedRectangle (bx + bw - 4.0f, by, 4.0f, bh, 2.0f);
        }
    }

private:
    void timerCallback() override
    {
        const float now = processor_.takeCpuLoad();
        const float prev = load_;
        load_ = now > load_ ? now : load_ * 0.89f; // fast attack, slow fall (~1 s)
        if (std::abs (load_ - prev) > 0.005f)
            repaint();
    }

    PluginProcessor& processor_;
    float load_ = 0.0f;
};

// a bool parameter as a labelled switch, centred in its cell
class Switch : public juce::Component
{
public:
    Switch (juce::AudioProcessorValueTreeState& state, const char* id, const String& name)
    {
        label_.setText (name, juce::dontSendNotification);
        label_.setJustificationType (juce::Justification::centred);
        label_.setFont (juce::FontOptions (tw::readable (12.0f)).withStyle ("Medium"));
        addAndMakeVisible (label_);
        button_.attachMidiLearn (tw::learnui::of (state), id, tw::learnui::describe (name, id, Family::Tines));
        addAndMakeVisible (button_);
        attachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, button_);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label_.setBounds (r.removeFromTop (18));
        button_.setBounds (r.withSizeKeepingCentre (32, 20));
    }

private:
    juce::Label label_;
    tw::Learnable<juce::ToggleButton> button_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment_;
};

String familyGroup (Family f)
{
    if (f == Family::Tines)  return "TINE PIANOS";
    if (f == Family::Reeds)  return "REED PIANOS";
    if (f == Family::Hybrid) return "HYBRID VOICES";
    return "MODAL PIANOS";
}

// the instruments grouped by engine; a click loads one, a right click opens the MIDI learn menu of the instrument parameter
class InstrumentBrowser : public juce::Component, public juce::SettableTooltipClient, private juce::ChangeListener
{
public:
    explicit InstrumentBrowser (juce::AudioProcessorValueTreeState& state) : state_ (state), learn_ (tw::learnui::of (state))
    {
        if (learn_ != nullptr)
            learn_->addChangeListener (this);
        refreshLearn();
        setWantsKeyboardFocus (true); // reached with Tab, the arrow keys choose; a click leaves the focus to the host
        setMouseClickGrabsKeyboardFocus (false);
        setTitle ("Instrument");
    }
    // the rows at the design's spacing, closer together where more instruments would run into the footer
    void resized() override
    {
        const auto& all = tw::instruments();
        int groups = 0;
        for (auto family : { Family::Tines, Family::Reeds, Family::Hybrid, Family::Modal })
            groups += std::any_of (all.begin(), all.end(), [family] (const auto& i) { return i.family == family; }) ? 1 : 0;
        const float top = 54.0f, bottom = float (getHeight()) - 52.0f;
        const float natural = float (groups) * (20.0f + 16.0f) + float (all.size()) * 32.0f - 16.0f;
        const float k = juce::jlimit (0.5f, 1.0f, (bottom - top) / natural);
        rowHeight_ = 31.0f * k;
        headers_.clear();
        rows_.clear();
        float y = top;
        for (auto family : { Family::Tines, Family::Reeds, Family::Hybrid, Family::Modal })
        {
            bool first = true;
            for (int i = 0; i < int (all.size()); ++i)
            {
                if (all[size_t (i)].family != family)
                    continue;
                if (first)
                {
                    headers_.push_back ({ familyGroup (family), y });
                    y += 20.0f * k;
                    first = false;
                }
                rows_.push_back ({ i, y });
                y += 32.0f * k;
            }
            if (!first)
                y += 16.0f * k;
        }
    }
    // up and down step through the instruments in the order shown
    bool keyPressed (const juce::KeyPress& key) override
    {
        const int step = key == juce::KeyPress::upKey ? -1 : key == juce::KeyPress::downKey ? 1 : 0;
        if (step == 0)
            return false;
        const int now = current();
        int k = 0;
        for (size_t i = 0; i < rows_.size(); ++i)
            k = rows_[i].first == now ? int (i) : k;
        choose (juce::jlimit (0, int (rows_.size()) - 1, k + step));
        return true;
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    // for a screen reader: a list whose value is the loaded instrument; set by name
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Value : public juce::AccessibilityTextValueInterface
        {
            explicit Value (InstrumentBrowser& b) : browser (b) {}
            bool isReadOnly() const override { return false; }
            juce::String getCurrentValueAsString() const override { return tw::instrument (browser.current()).name; }
            void setValueAsString (const juce::String& name) override
            {
                for (size_t k = 0; k < browser.rows_.size(); ++k)
                    if (name.equalsIgnoreCase (tw::instrument (browser.rows_[k].first).name))
                        browser.choose (int (k));
            }
            InstrumentBrowser& browser;
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::list, juce::AccessibilityActions(),
            juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }
    void paint (juce::Graphics& g) override
    {
        using namespace tw::colours;
        const auto r = getLocalBounds().toFloat();
        g.setColour (browser.withAlpha (0.8f));
        g.fillRoundedRectangle (r, 8.0f);
        drawText (g, "INSTRUMENTS", 16.0f, 18.0f, 11.0f, dim, true);
        drawText (g, String (tw::instruments().size()), r.getWidth() - 116.0f, 18.0f, 11.0f, dim, false, 100.0f,
            juce::Justification::topRight);
        for (const auto& [name, y] : headers_) // the engine's heading: accent, bold, a rule to the right
        {
            g.setColour (accent);
            g.setFont (juce::FontOptions (tw::readable (9.0f), juce::Font::bold));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name);
            g.drawText (name, juce::Rectangle<float> (16.0f, y, w + 2.0f, 16.0f), juce::Justification::centredLeft, false);
            g.setColour (accent.withAlpha (0.3f));
            g.fillRect (24.0f + w, y + 8.0f, r.getWidth() - 40.0f - w, 1.0f);
        }
        const int selected = current();
        const auto& all = tw::instruments();
        for (size_t k = 0; k < rows_.size(); ++k)
        {
            const auto [index, y] = rows_[k];
            const auto row = juce::Rectangle<float> (8.0f, y, r.getWidth() - 16.0f, rowHeight_);
            const bool on = index == selected;
            if (on || int (k) == hover_)
            {
                g.setColour (on ? accentDim : panel.withAlpha (0.6f));
                g.fillRoundedRectangle (row, 4.0f);
            }
            if (on)
            {
                g.setColour (accent);
                g.fillRoundedRectangle (8.0f, y + 6.0f, 2.0f, 19.0f, 1.0f);
            }
            g.setColour (on ? accent : text);
            g.setFont (juce::FontOptions (juce::jmin (tw::readable (12.0f), rowHeight_ * 0.5f), on ? juce::Font::bold : juce::Font::plain));
            g.drawText (all[size_t (index)].name, row.withTrimmedLeft (12.0f), juce::Justification::centredLeft, true);
        }
        g.setColour (panelEdge);
        g.fillRect (16.0f, r.getHeight() - 43.0f, r.getWidth() - 32.0f, 1.0f);
        drawText (g, "3 engines. One instrument.", 16.0f, r.getHeight() - 28.0f, 11.0f, dim);
    }
    void mouseMove (const juce::MouseEvent& e) override { setHover (rowAt (e.position.y)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (auto* learn = tw::learnui::of (state_))
                tw::learnui::showMenu (*learn, ids::instrument, *this);
            return;
        }
        const int k = rowAt (e.position.y);
        if (k >= 0)
            choose (k);
    }

private:
    void choose (int k) // the instrument of row k
    {
        if (auto* p = state_.getParameter (ids::instrument))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (float (rows_[size_t (k)].first)));
            p->endChangeGesture();
        }
        repaint();
        if (auto* h = getAccessibilityHandler())
            h->notifyAccessibilityEvent (juce::AccessibilityEvent::valueChanged);
    }
    int current() const { return int (std::lround (state_.getRawParameterValue (ids::instrument)->load())); }
    int rowAt (float y) const
    {
        for (size_t k = 0; k < rows_.size(); ++k)
            if (y >= rows_[k].second && y < rows_[k].second + rowHeight_)
                return int (k);
        return -1;
    }
    void setHover (int k)
    {
        if (k != hover_)
        {
            hover_ = k;
            repaint();
        }
    }

    // the learned CC in the tooltip and as a tag beside the count, LEARN while it learns (tw::Learnable)
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshLearn(); }
    void refreshLearn()
    {
        cc_ = learn_ != nullptr ? learn_->ccFor (ids::instrument) : -1;
        learning_ = learn_ != nullptr && learn_->learning() == ids::instrument;
        setTooltip (tw::learnui::tooltip (tw::learnui::describe ("Instrument", ids::instrument, Family::Tines), cc_, learning_));
        repaint();
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (cc_ >= 0 || learning_)
            tw::learnui::paintHint (g, getLocalBounds().withTrimmedRight (40).withTrimmedTop (16).withHeight (18), cc_, learning_, false);
        if (learning_ || hasKeyboardFocus (false))
        {
            g.setColour (learning_ ? tw::colours::accent : tw::colours::accent.withAlpha (0.5f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 1.5f);
        }
    }

public:
    ~InstrumentBrowser() override
    {
        if (learn_ != nullptr)
            learn_->removeChangeListener (this);
    }

private:
    juce::AudioProcessorValueTreeState& state_;
    tw::MidiLearn* learn_;
    int cc_ = -1;
    bool learning_ = false;
    float rowHeight_ = 31.0f;
    std::vector<std::pair<String, float>> headers_;
    std::vector<std::pair<int, float>> rows_; // instrument index, top
    int hover_ = -1;
};

// an effect of the chain: its name, its switch (a small pill), its main value with a bar; a click opens its details. An active
// effect is a white card with an accent edge; one switched off is grey with "Off"; while the chain is off its effects (all but the
// reverb) are grey with "Bypassed", their switches greyed and locked in their position
class FxModule : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    FxModule (juce::AudioProcessorValueTreeState& state, const String& title, const char* valueId, const String& valueName,
        const String& fixedText, const char* switchId, bool underChain, std::function<void()> onClick)
        : title_ (title), valueName_ (valueName), fixedText_ (fixedText), onClick_ (std::move (onClick))
    {
        value_ = valueId != nullptr ? state.getParameter (valueId) : nullptr;
        chain_ = underChain ? state.getRawParameterValue (ids::fxOn) : nullptr;
        if (switchId != nullptr)
        {
            switch_ = std::make_unique<tw::Learnable<juce::ToggleButton>>();
            switch_->attachMidiLearn (tw::learnui::of (state), switchId, tw::learnui::describe (title + " on/off", switchId, Family::Tines));
            addAndMakeVisible (*switch_);
            switchAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, switchId, *switch_);
            switch_->onStateChange = [this] { repaint(); };
        }
        setTooltip (title + ": click for all its controls");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (15);
    }
    void setOpen (bool open)
    {
        open_ = open;
        repaint();
    }
    bool bypassed() const { return chain_ != nullptr && chain_->load() < 0.5f; }
    bool active() const { return (switch_ == nullptr || switch_->getToggleState()) && !bypassed(); }
    void paint (juce::Graphics& g) override
    {
        using namespace tw::colours;
        const auto r = getLocalBounds().toFloat();
        const bool on = active();
        g.setColour (open_ ? moduleOn : on ? panel : module);
        g.fillRoundedRectangle (r, 6.0f);
        if (on)
        {
            g.setColour (accent);
            g.fillRoundedRectangle (r.withWidth (4.0f), 2.0f);
        }
        g.setColour (open_ ? accent : on ? accent.withAlpha (0.35f) : panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        drawMedium (g, title_, 12.0f, 10.0f, 11.0f, on ? text : off);
        if (switch_ == nullptr)
            drawText (g, on ? "ON" : "BYPASS", r.getRight() - 60.0f, 11.0f, 9.0f, on ? accent : off, true, 50.0f,
                juce::Justification::topRight);
        drawText (g, valueName_, 12.0f, 38.0f, 9.0f, on ? dim : off);
        const String shown = value_ != nullptr ? value_->getCurrentValueAsText() : fixedText_;
        drawMedium (g, on ? shown : bypassed() ? String ("Bypassed") : String ("Off"), 12.0f, 56.0f, 14.0f, on ? accent : off, 96.0f);
        if (value_ != nullptr)
        {
            g.setColour (panelEdge);
            g.fillRoundedRectangle (12.0f, 80.0f, 96.0f, 3.0f, 1.5f);
            g.setColour (on ? accent : off.withAlpha (0.5f));
            g.fillRoundedRectangle (12.0f, 80.0f, juce::jmax (3.0f, 96.0f * value_->getValue()), 3.0f, 1.5f);
        }
    }
    void resized() override
    {
        if (switch_ != nullptr)
            switch_->setBounds (getWidth() - 38, 7, 30, 18);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (!e.mods.isPopupMenu() && e.mouseWasClicked() && onClick_)
            onClick_();
    }

private:
    void timerCallback() override
    {
        const float v = value_ != nullptr ? value_->getValue() : 0.0f;
        const bool on = active();
        if (switch_ != nullptr)
            switch_->setLocked (bypassed());
        if (std::abs (v - shownValue_) > 1e-6f || on != shownActive_)
        {
            shownValue_ = v;
            shownActive_ = on;
            repaint();
        }
    }

    String title_, valueName_, fixedText_;
    std::function<void()> onClick_;
    juce::RangedAudioParameter* value_ = nullptr;
    std::atomic<float>* chain_ = nullptr; // the chain's switch; none for the reverb
    std::unique_ptr<tw::Learnable<juce::ToggleButton>> switch_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> switchAttachment_;
    float shownValue_ = -1.0f;
    bool shownActive_ = false, open_ = false;
};

// Performance panel: profile selector + polyphony + CPU meter toggle.
// Quality and polyphony are host/hardware settings; they live here, not in presets.
class PerformancePanel : public juce::Component
{
    struct Profile
    {
        const char* name;
        const char* target;
        int         qualityIndex;
        float       boardFTop;
        float       stringFMax;
        int         oversampling;
        float       farEnd;
        bool        horizontal, longitudinal, duplex;
    };

    static constexpr Profile kProfiles[] = {
        { "ECONOMY", "Pi 4 - high poly",  3, 1200.0f,  4000.0f,  2, 0.0f, false, false, false },
        { "LOW",     "Pi 4 - light",      0, 2000.0f,  6000.0f,  4, 0.0f, true,  false, false },
        { "MEDIUM",  "Pi 5 - default",    1, 3000.0f,  8000.0f,  8, 1.0f, true,  true,  true  },
        { "HIGH",    "Desktop",           2, 5000.0f, 16000.0f,  8, 1.0f, true,  true,  true  },
    };

public:
    PerformancePanel (juce::AudioProcessorValueTreeState& state, bool cpuVisible,
                      std::function<void (bool)> onCpuToggle)
        : state_ (state), onCpuToggle_ (std::move (onCpuToggle))
    {
        auto* qp = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ids::quality));

        for (int i = 0; i < 4; ++i)
        {
            auto& b = profileButtons_[i];
            b.setButtonText (kProfiles[i].name);
            b.setClickingTogglesState (false);
            b.onClick = [this, qp, i]
            {
                if (qp != nullptr)
                    qp->setValueNotifyingHost (qp->convertTo0to1 (float (kProfiles[i].qualityIndex)));
                updateSelection (true);
            };
            addAndMakeVisible (b);
        }

        customButton_.setButtonText ("CUSTOM");
        customButton_.setClickingTogglesState (false);
        customButton_.onClick = [this, qp]
        {
            if (qp != nullptr)
                qp->setValueNotifyingHost (qp->convertTo0to1 (4.0f)); // index 4 = Custom
            updateSelection (false);
        };
        addAndMakeVisible (customButton_);

        // custom parameter controls
        boardFTop_    = std::make_unique<NumberBar> (state, ids::customBoardFTop,    "Board ceiling (Hz)",  true);
        stringFMax_   = std::make_unique<NumberBar> (state, ids::customStringFMax,   "String ceiling (Hz)", true);
        oversampling_ = std::make_unique<NumberBar> (state, ids::customOversampling, "Oversampling",        true);
        farEnd_       = std::make_unique<NumberBar> (state, ids::customFarEnd,       "Far end coupling",    true);
        horizontal_.setButtonText   ("Horizontal");
        longitudinal_.setButtonText ("Longitudinal");
        duplex_.setButtonText       ("Duplex");
        horzAttach_   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ids::customHorizontal,   horizontal_);
        longAttach_   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ids::customLongitudinal, longitudinal_);
        duplexAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ids::customDuplex,       duplex_);
        for (auto* c : { boardFTop_.get(), stringFMax_.get(), oversampling_.get(), farEnd_.get() })
            addAndMakeVisible (*c);
        for (auto* c : { &horizontal_, &longitudinal_, &duplex_ })
            addAndMakeVisible (*c);

        polyphony_ = std::make_unique<ChoiceBox> (state, ids::polyphony, "Voices", true);
        addAndMakeVisible (*polyphony_);

        cpuToggle_.setClickingTogglesState (true);
        cpuToggle_.setToggleState (cpuVisible, juce::dontSendNotification);
        cpuToggle_.setButtonText (cpuVisible ? "Hide CPU meter" : "Show CPU meter");
        cpuToggle_.onClick = [this]
        {
            const bool v = cpuToggle_.getToggleState();
            cpuToggle_.setButtonText (v ? "Hide CPU meter" : "Show CPU meter");
            if (onCpuToggle_) onCpuToggle_ (v);
        };
        addAndMakeVisible (cpuToggle_);

        updateSelection (false);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace tw::colours;
        drawText (g, "PERFORMANCE", 24.0f, 18.0f, 9.0f, accent, true);

        // labels for the controls (always shown)
        const juce::Colour labelCol = selected_ == 4 ? dim : dim.withAlpha (0.5f);
        drawText (g, "Board ceiling",   24.0f,  78.0f, 9.0f, labelCol);
        drawText (g, "String ceiling",  24.0f, 118.0f, 9.0f, labelCol);
        drawText (g, "Oversampling",    24.0f, 158.0f, 9.0f, labelCol);
        drawText (g, "Far end",         24.0f, 198.0f, 9.0f, labelCol);
        drawText (g, "Horizontal",     250.0f,  78.0f, 9.0f, labelCol);
        drawText (g, "Longitudinal",   250.0f, 118.0f, 9.0f, labelCol);
        drawText (g, "Duplex",         250.0f, 158.0f, 9.0f, labelCol);

        // target label for profiles
        if (selected_ >= 0 && selected_ < 4)
            drawText (g, kProfiles[selected_].target, 24.0f, 238.0f, 9.0f, dim);

        drawText (g, "POLYPHONY",  24.0f,  float (getHeight()) - 80.0f, 9.0f, accent, true);
        drawText (g, "DISPLAY",   220.0f,  float (getHeight()) - 80.0f, 9.0f, accent, true);
    }

    void resized() override
    {
        for (int i = 0; i < 4; ++i)
            profileButtons_[i].setBounds (int (24.0f + float (i) * kColW), 36, int (kColW) - 8, 28);
        customButton_.setBounds (int (24.0f + 4.0f * kColW), 36, int (kColW) - 8, 28);

        boardFTop_->setBounds    (130, 72,  100, 28);
        stringFMax_->setBounds   (130, 112, 100, 28);
        oversampling_->setBounds (130, 152, 100, 28);
        farEnd_->setBounds       (130, 192, 100, 28);
        horizontal_.setBounds   (350, 72,  100, 28);
        longitudinal_.setBounds (350, 112, 100, 28);
        duplex_.setBounds       (350, 152, 100, 28);

        const int bottomY = getHeight() - 56;
        polyphony_->setBounds (24, bottomY, 160, 32);
        cpuToggle_.setBounds (220, bottomY + 4, 180, 24);
    }

private:
    void updateSelection (bool copyProfileValues)
    {
        auto* raw = state_.getRawParameterValue (ids::quality);
        const int cur = raw ? int (std::lround (raw->load())) : 1;
        selected_ = -1;
        for (int i = 0; i < 4; ++i)
            if (kProfiles[i].qualityIndex == cur) selected_ = i;
        if (cur == 4) selected_ = 4; // Custom
        for (int i = 0; i < 4; ++i)
            profileButtons_[i].setToggleState (i == selected_, juce::dontSendNotification);
        customButton_.setToggleState (selected_ == 4, juce::dontSendNotification);

        // copy profile values into the custom params only when the user explicitly picks a profile,
        // so opening the panel while Custom is active does not overwrite the user's saved values
        if (copyProfileValues && selected_ >= 0 && selected_ < 4)
        {
            const auto& p = kProfiles[selected_];
            auto setParam = [&] (const char* id, float v)
            {
                if (auto* param = state_.getParameter (id))
                    param->setValueNotifyingHost (param->convertTo0to1 (v));
            };
            auto setBool = [&] (const char* id, bool v)
            {
                if (auto* param = dynamic_cast<juce::AudioParameterBool*> (state_.getParameter (id)))
                    param->setValueNotifyingHost (v ? 1.0f : 0.0f);
            };
            setParam (ids::customBoardFTop,    p.boardFTop);
            setParam (ids::customStringFMax,   p.stringFMax);
            setParam (ids::customOversampling, float (p.oversampling));
            setParam (ids::customFarEnd,       p.farEnd);
            setBool  (ids::customHorizontal,   p.horizontal);
            setBool  (ids::customLongitudinal, p.longitudinal);
            setBool  (ids::customDuplex,       p.duplex);
        }

        const bool custom = (selected_ == 4);
        for (auto* c : { boardFTop_.get(), stringFMax_.get(), oversampling_.get(), farEnd_.get() })
            c->setEnabled (custom);
        for (auto* c : { &horizontal_, &longitudinal_, &duplex_ })
            c->setEnabled (custom);

        resized();
        repaint();
    }

    static constexpr float kColW = 92.0f;

    juce::AudioProcessorValueTreeState& state_;
    std::function<void (bool)>          onCpuToggle_;
    juce::TextButton                    profileButtons_[4];
    juce::TextButton                    customButton_;
    std::unique_ptr<ChoiceBox>          polyphony_;
    juce::TextButton                    cpuToggle_;
    // custom mode controls
    std::unique_ptr<NumberBar>          boardFTop_, stringFMax_, oversampling_, farEnd_;
    juce::ToggleButton                  horizontal_, longitudinal_, duplex_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
                                        horzAttach_, longAttach_, duplexAttach_;
    int                                 selected_ = 1;
};

// the about box: name, version, licence and credits (packaging/CREDITS.md in short), the links as buttons
class AboutPanel : public juce::Component
{
public:
    AboutPanel()
    {
        auto link = [this] (const char* text, const char* url) {
            auto& b = links_.emplace_back (std::make_unique<juce::HyperlinkButton> (text, juce::URL (url)));
            b->setFont (juce::FontOptions (tw::readable (10.0f)), false, juce::Justification::centredLeft);
            b->setColour (juce::HyperlinkButton::textColourId, tw::colours::accent);
            addAndMakeVisible (*b);
        };
        link ("Inter", "https://github.com/rsms/inter");
        link ("OpenPiano", "https://github.com/jackhenrymillar-collab/OpenPianofull");
        link ("openwurli", "https://github.com/hal0zer0/openwurli");
        link ("JUCE", "https://juce.com");

        setSize (420, 400);
    }
    void paint (juce::Graphics& g) override
    {
        using namespace tw::colours;
        drawText (g, "TONEWERK", 24.0f, 20.0f, 24.0f, text, true);
        drawText (g, utf8 ("v") + VERSION, 25.0f, 56.0f, 11.0f, dim);
        paragraph (g, "Rhodes, reed pianos and hybrid voices from three sound engines, with an MK8 effect chain. "
                       "Modal piano engine based on OpenPiano by Michele Perrone and contributors (AGPLv3).", 84.0f, 46.0f);
        heading (g, "LICENCE", 140.0f);
        paragraph (g, utf8 ("GPL-3.0-or-later. Built with JUCE (AGPLv3). \xc2\xa9 2026 Michi71."), 158.0f, 20.0f);
        heading (g, "CREDITS", 192.0f);
        paragraph (g, "Font: Inter by Rasmus Andersson (SIL Open Font License 1.1).", 210.0f, 20.0f);
        paragraph (g, "Background picture: generated with Nano Banana 2.1 in Figma.", 232.0f, 20.0f);
        paragraph (g, "Wurlitzer pickup: the capacitance tables of openwurli (GPL-3.0-or-later).", 254.0f, 20.0f);
        paragraph (g, utf8 ("Hybrid voices, from free recordings: Lith\xe2\x80\x99s Realistic Clavinet by Lithalean/Mike77154 (CC BY 3.0), "
                             "Salamander Grand Piano V3 by Alexander Holm (CC BY 3.0), Splendid Grand Piano (public domain), "
                             "Upright Piano KW by FreePats (CC0)."),
            276.0f, 68.0f);
    }
    void resized() override
    {
        int x = 24;
        for (auto& b : links_)
        {
            b->setSize (10, 22);
            b->changeWidthToFitText();
            b->setTopLeftPosition (x, getHeight() - 28);
            x += b->getWidth() + 14;
        }
    }

private:
    void heading (juce::Graphics& g, const String& t, float y) { drawText (g, t, 24.0f, y, 9.0f, tw::colours::accent, true); }
    void paragraph (juce::Graphics& g, const String& t, float y, float h)
    {
        g.setColour (tw::colours::text);
        g.setFont (juce::FontOptions (tw::readable (10.0f)));
        g.drawFittedText (t, juce::Rectangle<int> (24, int (y), getWidth() - 48, int (h)), juce::Justification::topLeft, 5, 1.0f);
    }

    std::vector<std::unique_ptr<juce::HyperlinkButton>> links_;
};
} // namespace

namespace tw
{
namespace learnui
{
    MidiLearn* of (juce::AudioProcessorValueTreeState& state)
    {
        auto* processor = dynamic_cast<PluginProcessor*> (&state.processor);
        return processor != nullptr ? &processor->midiLearn() : nullptr;
    }

    juce::PopupMenu menu (MidiLearn& learn, const String& parameterId)
    {
        juce::PopupMenu m;
        const int cc = learn.ccFor (parameterId);
        if (learn.learning() == parameterId)
            m.addItem ("Cancel MIDI Learn", [&learn] { learn.cancelLearn(); });
        else
            m.addItem ("MIDI Learn", [&learn, parameterId] { learn.beginLearn (parameterId); });
        if (cc >= 0)
            m.addItem ("Forget CC " + String (cc), [&learn, parameterId] { learn.forget (parameterId); });
        else
            m.addItem ("Forget CC", false, false, nullptr);
        m.addSeparator();
        m.addItem ("Clear all", learn.size() > 0, false, [&learn] {
            learn.cancelLearn();
            learn.clear();
        });
        return m;
    }

    void showMenu (MidiLearn& learn, const String& parameterId, juce::Component& target)
    {
        auto m = menu (learn, parameterId);
        m.setLookAndFeel (&target.getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target).withMousePosition());
    }

    String describe (const String& name, const String& parameterId, engines::Family family)
    {
        const auto help = tw::parameterHelp (parameterId, family);
        return help.isEmpty() ? name : name + ": " + help;
    }

    String tooltip (const String& base, int cc, bool learning)
    {
        if (learning)
            return base + " (MIDI Learn: move a controller)";
        return cc >= 0 ? base + " (CC " + String (cc) + ")" : base;
    }

    // the CC in a small tag in the top right corner (a dot on a switch, the tag would cover it); learning: an outline
    void paintHint (juce::Graphics& g, juce::Rectangle<int> bounds, int cc, bool learning, bool compact)
    {
        const auto r = bounds.toFloat();
        if (learning)
        {
            g.setColour (colours::accent);
            g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 1.5f);
        }
        if (compact)
        {
            g.setColour (colours::accent);
            g.fillEllipse (r.getRight() - 6.0f, r.getY() + 1.0f, 5.0f, 5.0f);
            return;
        }
        const String text = learning ? String ("LEARN") : "CC " + String (cc);
        const juce::Font font (juce::FontOptions (9.5f, juce::Font::bold));
        const float w = juce::GlyphArrangement::getStringWidth (font, text) + 8.0f;
        const auto tag = juce::Rectangle<float> (r.getRight() - w - 1.0f, r.getY() + 1.0f, w, 12.0f);
        g.setColour (learning ? colours::accent : colours::accentDim);
        g.fillRoundedRectangle (tag, 3.0f);
        g.setColour (learning ? juce::Colours::white : colours::accent);
        g.setFont (font);
        g.drawText (text, tag, juce::Justification::centred);
    }
} // namespace learnui

Knob::Knob (juce::AudioProcessorValueTreeState& state, const String& id, const String& name)
    : id_ (id), attachment_ (state, id, slider_)
{
    slider_.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    // set here: the text box is created before the knob has a parent with the plugin's look
    slider_.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider_.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider_.setColour (juce::Slider::textBoxTextColourId, colours::accent);
    slider_.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, kKnobValueHeight);
    slider_.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    if (auto* p = state.getParameter (id))
    {
        slider_.setDoubleClickReturnValue (true, double (p->convertFrom0to1 (p->getDefaultValue())));
        slider_.textFromValueFunction = [p] (double v) { return p->getText (p->convertTo0to1 (float (v)), 16); };
        slider_.updateText();
        parameterName_ = p->getName (64);
        slider_.attachMidiLearn (learnui::of (state), id, learnui::describe (parameterName_, id, engines::Family::Tines));
    }
    label_.setText (name, juce::dontSendNotification);
    label_.setJustificationType (juce::Justification::centred);
    label_.setFont (juce::FontOptions (tw::readable (12.0f)).withStyle ("Medium"));
    label_.setInterceptsMouseClicks (false, false); // lies over the slider, between the dial and the value
    addAndMakeVisible (slider_);
    addAndMakeVisible (label_);
}

void Knob::setTitle (const String& name, engines::Family family)
{
    label_.setText (name, juce::dontSendNotification);
    slider_.setTooltipText (learnui::describe (parameterName_, id_, family));
}

void Knob::resized()
{
    const auto r = getLocalBounds();
    slider_.setBounds (r);
    label_.setBounds (r.getX(), r.getY() + knobDiameter (r.getWidth(), r.getHeight()) + kKnobGap, r.getWidth(), kKnobNameHeight);
}

Section::Section (const String& title, juce::AudioProcessorValueTreeState& state, const char* switchId) : title_ (title)
{
    if (switchId != nullptr)
    {
        switch_ = std::make_unique<Learnable<juce::ToggleButton>>();
        switch_->attachMidiLearn (learnui::of (state), switchId, learnui::describe (title + " on/off", switchId, engines::Family::Tines));
        addAndMakeVisible (*switch_);
        switchAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, switchId, *switch_);
    }
}

void Section::add (std::unique_ptr<juce::Component> c, float weight)
{
    addAndMakeVisible (*c);
    items_.emplace_back (std::move (c), weight);
}

void Section::setBypassed (bool bypassed)
{
    for (auto& item : items_)
        item.first->setAlpha (bypassed ? 0.45f : 1.0f);
    if (switch_ != nullptr)
        switch_->setLocked (bypassed);
}

float Section::weight() const
{
    float w = 0.0f;
    for (const auto& i : items_)
        w += i.second;
    return w;
}

void Section::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    g.setColour (colours::accent.withAlpha (0.5f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
    drawText (g, title_.toUpperCase(), 20.0f, 14.0f, 11.0f, colours::text, true, 130.0f);
    drawText (g, "Esc or a click on the", 20.0f, 74.0f, 9.0f, colours::dim, false, 130.0f);
    drawText (g, "effect closes this", 20.0f, 89.0f, 9.0f, colours::dim, false, 130.0f);
}

void Section::resized()
{
    if (switch_ != nullptr)
        switch_->setBounds (18, 34, 32, 18);
    auto r = getLocalBounds().withTrimmedLeft (150).reduced (8, 4);
    const float total = juce::jmax (1.0f, weight());
    const float unit = juce::jmin (float (r.getWidth()) / total, 130.0f);
    float x = float (r.getX());
    for (auto& [c, w] : items_)
    {
        c->setBounds (juce::Rectangle<int> (int (x), r.getY(), int (unit * w), r.getHeight()).reduced (2, 0));
        x += unit * w;
    }
}
} // namespace tw

// --- the editor ----------------------------------------------------------------------------------------------------------

namespace
{
// the panels of the design (editor coordinates at 1320 x 920)
const juce::Rectangle<int> kHeaderPanel { 268, 104, 1028, 100 }, kVoicingPanel { 268, 220, 1028, 200 },
    kFxPanel { 268, 436, 1028, 150 }, kPerformancePanel { 268, 602, 1028, 112 }, kKeyboardPanel { 24, 738, 1272, 170 };
constexpr int kPerformanceStep = 201;

String familyName (Family f)
{
    if (f == Family::Tines)  return "TINE PIANO";
    if (f == Family::Reeds)  return "REED PIANO";
    if (f == Family::Hybrid) return "HYBRID VOICE";
    return "MODAL PIANO";
}
String familyLine (Family f)
{
    if (f == Family::Tines)  return "Hammer, tine & tonebar. Every note, a physical system.";
    if (f == Family::Reeds)  return "Hammer and reed. Every note, a physical system.";
    if (f == Family::Modal)  return "Modal synthesis: 230 strings, bridge coupling, sympathetic resonance.";
    return "A sampled attack that crossfades into computed modes.";
}
String familyKind (Family f) { return f == Family::Hybrid ? "SAMPLED + MODES" : "PHYSICAL MODEL"; }

// the groups of a family's voicing controls, in the order of tw::voicingIds: a title and the number of controls it spans
std::vector<std::pair<String, int>> voicingGroups (Family f)
{
    if (f == Family::Tines)
        return { { "HAMMER", 2 }, { "TINE", 2 }, { "PICKUP", 2 }, { "RESONANCE", 2 } };
    if (f == Family::Reeds)
        return { { "HAMMER", 2 }, { "REED", 2 }, { "PICKUP", 2 }, { "DAMPER", 1 } };
    if (f == Family::Modal)
        return {};
    return { { "ATTACK", 1 }, { "DECAY", 1 }, { "TUNING", 2 } };
}

String noteName (int note) { return juce::MidiMessage::getMidiNoteName (note, true, true, 4); }

// a transparent hit-area over the demo progress bar; a click seeks to the clicked position
class DemoSeekBar : public juce::Component
{
public:
    std::function<void (float)> onSeek;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (onSeek && getWidth() > 0)
            onSeek (float (e.x) / float (getWidth()));
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (onSeek && getWidth() > 0)
            onSeek (float (juce::jlimit (0, getWidth(), e.x)) / float (getWidth()));
    }
};

} // namespace

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p), processor_ (p),
      keyboard_ (p.keyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard),
      midiPlayer_ (p.keyboardState())
{
    setLookAndFeel (&lnf_);
    auto& state = p.state();
    background_ = juce::ImageCache::getFromMemory (BinaryData::background_jpg, BinaryData::background_jpgSize);
    canvas_.painter = [this] (juce::Graphics& g) { paintCanvas (g); };
    addAndMakeVisible (canvas_);

    // the name opens the about box
    about_.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    about_.setTooltip ("About ToneWerk");
    about_.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    about_.onClick = [this] { showAbout(); };
    canvas_.addAndMakeVisible (about_);

    // options menu: About + Performance
    options_.setButtonText (utf8 ("\xe2\x9a\x99")); // ⚙
    options_.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    options_.setTooltip ("Performance settings");
    options_.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    options_.onClick = [this] { showPerformance(); };
    canvas_.addAndMakeVisible (options_);

    // preset bar
    prevPreset_.setButtonText (utf8 ("\xe2\x80\xb9"));
    nextPreset_.setButtonText (utf8 ("\xe2\x80\xba"));
    prevPreset_.setTooltip ("Previous preset");
    nextPreset_.setTooltip ("Next preset");
    savePreset_.setTooltip ("Save the current settings as a user preset");
    deletePreset_.setTooltip ("Delete the user preset (moves it to the trash)");
    for (auto* b : { &prevPreset_, &nextPreset_, &savePreset_, &deletePreset_ })
        canvas_.addAndMakeVisible (*b);
    prevPreset_.onClick = [this] { processor_.presets().step (-1); };
    nextPreset_.onClick = [this] { processor_.presets().step (1); };
    savePreset_.onClick = [this] { savePresetDialog(); };
    deletePreset_.onClick = [this] { deletePreset(); };
    presetBox_.setTextWhenNothingSelected ("(no preset)");
    presetBox_.onChange = [this] {
        const int index = presetBox_.getSelectedId() - 1;
        if (index >= 0 && index < int (presetEntries_.size()))
            processor_.presets().load (presetEntries_[size_t (index)]);
    };
    canvas_.addAndMakeVisible (presetBox_);
    transpose_ = std::make_unique<NumberBar> (state, ids::transpose, tw::learnui::describe ("Transpose", ids::transpose, Family::Tines));
    tune_ = std::make_unique<NumberBar> (state, ids::tune, tw::learnui::describe ("Tune", ids::tune, Family::Tines));
    canvas_.addAndMakeVisible (*transpose_);
    canvas_.addAndMakeVisible (*tune_);

    // instruments, level
    browser_ = std::make_unique<InstrumentBrowser> (state);
    canvas_.addAndMakeVisible (*browser_);
    meter_ = std::make_unique<LevelMeter> (p);
    canvas_.addAndMakeVisible (*meter_);
    cpuMeter_ = std::make_unique<CpuMeter> (p);
    canvas_.addAndMakeVisible (*cpuMeter_);
    cpuMeter_->setVisible (cpuVisible_);

    // voicing
    for (const auto& id : tw::allVoicingIds())
    {
        auto knob = std::make_unique<tw::Knob> (state, id, tw::voicingLabel (id, Family::Tines));
        canvas_.addChildComponent (*knob);
        voicing_[id] = std::move (knob);
    }
    resetVoicing_.setTooltip ("Reset the voicing to the instrument as calibrated (all controls 0)");
    resetVoicing_.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    resetVoicing_.setColour (juce::TextButton::textColourOffId, tw::colours::accent);
    resetVoicing_.onClick = [this] { resetVoicing(); };
    canvas_.addAndMakeVisible (resetVoicing_);

    // effect chain: the modules, and the details of each (hidden until its module is clicked)
    fxOn_.attachMidiLearn (&p.midiLearn(), ids::fxOn, tw::learnui::describe ("Effect chain on/off", ids::fxOn, Family::Tines));
    canvas_.addAndMakeVisible (fxOn_);
    fxOnAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, ids::fxOn, fxOn_);
    auto module = [&] (const char* title, const char* valueId, const char* valueName, const char* fixed, const char* switchId) {
        const int index = int (fxModules_.size());
        fxModules_.push_back (std::make_unique<FxModule> (state, utf8 (title), valueId, utf8 (valueName), utf8 (fixed), switchId,
            index != int (kReverbSection), [this, index] { openDetails (index); }));
        canvas_.addAndMakeVisible (*fxModules_.back());
    };
    module ("Preamp", ids::fxDrive, "Drive", "", nullptr);
    module ("Equalizer", nullptr, "Tone", "3-band", nullptr);
    module ("Vari-Pan", ids::panRate, "Rate", "", ids::panOn);
    module ("Compressor", ids::compAmount, "Amount", "", ids::compOn);
    module ("Chorus", ids::chorusDepth, "Depth", "", ids::chorusOn);
    module ("Phaser", ids::phaserDepth, "Depth", "", ids::phaserOn);
    module ("Delay", ids::delayTime, "Time", "", ids::delayOn);
    module ("Reverb", ids::reverbMix, "Mix", "", ids::reverbOn);

    auto knob = [&state] (const char* id, const char* name) { return std::make_unique<tw::Knob> (state, id, utf8 (name)); };
    auto section = [&] (const char* title, const char* switchId) {
        fxSections_.push_back (std::make_unique<tw::Section> (utf8 (title), state, switchId));
        canvas_.addChildComponent (*fxSections_.back());
        return fxSections_.back().get();
    };
    auto* pre = section ("Preamp", nullptr);
    pre->add (knob (ids::fxDrive, "Drive"));
    pre->add (knob (ids::fxEnvelope, "Envelope"));
    pre->add (knob (ids::fxVolume, "Level"));
    auto* eq = section ("Equalizer", nullptr);
    eq->add (knob (ids::fxBass, "Bass"));
    eq->add (knob (ids::fxMid, "Mid"));
    eq->add (knob (ids::fxMidFreq, "Mid Freq"));
    eq->add (knob (ids::fxTreble, "Treble"));
    auto* pan = section ("Vari-Pan", ids::panOn);
    pan->add (std::make_unique<ChoiceBox> (state, ids::panWave, "Wave"), 1.3f);
    pan->add (knob (ids::panRate, "Rate"));
    pan->add (knob (ids::panDepth, "Depth"));
    auto* comp = section ("Compressor", ids::compOn);
    comp->add (knob (ids::compAmount, "Amount"));
    comp->add (knob (ids::compMakeup, "Make-up"));
    auto* chorus = section ("Chorus", ids::chorusOn);
    chorus->add (knob (ids::chorusRate, "Rate"));
    chorus->add (knob (ids::chorusDepth, "Depth"));
    auto* phaser = section ("Phaser", ids::phaserOn);
    phaser->add (knob (ids::phaserRate, "Rate"));
    phaser->add (knob (ids::phaserDepth, "Depth"));
    auto* delay = section ("Delay", ids::delayOn);
    delay->add (knob (ids::delayTime, "Time"));
    delay->add (knob (ids::delayFeedback, "Feedback"));
    delay->add (knob (ids::delayMix, "Mix"));
    delay->add (std::make_unique<Switch> (state, ids::delayPingPong, "Ping-Pong"));
    auto* reverb = section ("Reverb", ids::reverbOn); // after the chain, not under the FX switch
    reverb->add (knob (ids::reverbMix, "Mix"));
    reverb->add (knob (ids::reverbSize, "Size"));
    reverb->add (knob (ids::reverbDecay, "Decay"));
    reverb->add (knob (ids::reverbDamping, "Damping"));
    reverb->add (knob (ids::reverbPredelay, "Pre-Delay"));
    reverb->add (knob (ids::reverbWidth, "Width"));

    // performance row
    humanize_ = std::make_unique<NumberBar> (state, ids::humanize, tw::learnui::describe ("Humanize", ids::humanize, Family::Tines), true);
    velocityCurve_ = std::make_unique<NumberBar> (state, ids::velocityCurve,
        tw::learnui::describe ("Velocity", ids::velocityCurve, Family::Tines), true);
    volume_ = std::make_unique<NumberBar> (state, ids::volume, tw::learnui::describe ("Master", ids::volume, Family::Tines), true);
    for (auto* c : { humanize_.get(), velocityCurve_.get(), volume_.get() })
        canvas_.addAndMakeVisible (*c);

    // keyboard: the keys of the instrument (showInstrument)
    keyboard_.setAvailableRange (21, 108);
    keyboard_.setOctaveForMiddleC (4);
    keyboard_.setScrollButtonsVisible (false);
    keyboard_.setVelocity (0.8f, true);
    keyboard_.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, tw::colours::whiteKey);
    keyboard_.setColour (juce::MidiKeyboardComponent::blackNoteColourId, tw::colours::blackKey);
    keyboard_.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, tw::colours::keyboardBack);
    keyboard_.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, tw::colours::accent);
    keyboard_.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, tw::colours::accent.withAlpha (0.18f));
    keyboard_.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard_.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff526179));
    canvas_.addAndMakeVisible (keyboard_);

    // demo player button (left of the keyboard panel)
    demoPlayButton_.setButtonText (utf8 ("\xe2\x96\xb6")); // ▶
    demoPlayButton_.setTooltip ("Play / stop the demo");
    demoPlayButton_.setColour (juce::TextButton::buttonColourId, tw::colours::knob);
    demoPlayButton_.setColour (juce::TextButton::textColourOffId, tw::colours::accent);
    demoPlayButton_.onClick = [this] {
        midiPlayer_.togglePlayback();
        demoPlayButton_.setButtonText (midiPlayer_.isPlaying() ? utf8 ("\xe2\x96\xa0") : utf8 ("\xe2\x96\xb6")); // ■ or ▶
    };
    canvas_.addAndMakeVisible (demoPlayButton_);

    auto* seekBar = new DemoSeekBar();
    seekBar->onSeek = [this] (float pos) { midiPlayer_.seek (pos); };
    seekBar->setMouseCursor (juce::MouseCursor::PointingHandCursor);
    canvas_.addAndMakeVisible (seekBar);
    demoSeekBar_ = seekBar;

    // the design scaled to the window, in its proportions
    setResizable (true, true);
    setResizeLimits (tw::Canvas::kWidth * 3 / 4, tw::Canvas::kHeight * 3 / 4, tw::Canvas::kWidth * 3 / 2, tw::Canvas::kHeight * 3 / 2);
    getConstrainer()->setFixedAspectRatio (double (tw::Canvas::kWidth) / double (tw::Canvas::kHeight));
    canvas_.setBounds (0, 0, tw::Canvas::kWidth, tw::Canvas::kHeight);
    setSize (tw::Canvas::kWidth, tw::Canvas::kHeight);
    refreshPresetList();
    timerCallback();
    startTimerHz (8);
}

PluginEditor::~PluginEditor()
{
    if (aboutBox_ != nullptr)
        aboutBox_->dismiss();
    if (performanceBox_ != nullptr)
        performanceBox_->dismiss();
    setLookAndFeel (nullptr);
}

void PluginEditor::paint (juce::Graphics& g) { g.fillAll (tw::colours::background); }

void PluginEditor::resized()
{
    // the whole design in the window, centred, also where a host does not keep the proportions
    const float scale = juce::jmin (float (getWidth()) / float (tw::Canvas::kWidth), float (getHeight()) / float (tw::Canvas::kHeight));
    canvas_.setTransform (juce::AffineTransform::scale (scale).translated ((float (getWidth()) - float (tw::Canvas::kWidth) * scale) * 0.5f,
        (float (getHeight()) - float (tw::Canvas::kHeight) * scale) * 0.5f));
    layoutCanvas();
}

bool PluginEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && openModule_ >= 0)
    {
        openDetails (-1);
        return true;
    }
    return false;
}

void PluginEditor::paintCanvas (juce::Graphics& g)
{
    using namespace tw::colours;
    g.fillAll (background);
    if (background_.isValid())
        g.drawImage (background_, canvas_.getLocalBounds().toFloat(), juce::RectanglePlacement::fillDestination);

    // preset bar
    g.setColour (header);
    g.fillRect (0, 0, tw::Canvas::kWidth, 80);
    g.setColour (panelEdge);
    g.fillRect (0, 79, tw::Canvas::kWidth, 1);
    g.fillRect (1040, 24, 1, 32);
    drawText (g, "TONEWERK", 24.0f, 16.0f, 27.0f, text, true);
    drawText (g, String ("v") + VERSION, 25.0f, 54.0f, 9.0f, dim); // the version under the name
    g.setColour (field);
    g.fillRoundedRectangle (342.0f, 17.0f, 438.0f, 46.0f, 6.0f);
    drawText (g, "PRESET", 358.0f, 23.0f, 9.0f, dim, true);
    drawText (g, "TRANSPOSE", 1062.0f, 17.0f, 9.0f, dim, true);
    drawText (g, "TUNE", 1182.0f, 17.0f, 9.0f, dim, true);

    // the instrument
    const int index = int (std::lround (processor_.state().getRawParameterValue (ids::instrument)->load()));
    const auto& instrument = tw::instrument (index);
    const auto h = kHeaderPanel.toFloat();
    g.setColour (panel.withAlpha (0.94f));
    g.fillRoundedRectangle (h, 8.0f);
    const float hx = h.getX() + 20.0f, hy = h.getY() + 8.0f; // the content inside the frame
    drawText (g, String (index + 1).paddedLeft ('0', 2) + " / " + familyName (instrument.family), hx, hy, 10.0f, accent, true);
    drawMedium (g, instrument.name, hx, hy + 16.0f, 37.0f, text, 560.0f);
    drawText (g, familyLine (instrument.family), hx + 1.0f, hy + 68.0f, 13.0f, dim, false, 560.0f);
    g.setColour (dim); // the engine's status (loading, the model and its rate) under the badge
    g.setFont (juce::FontOptions (tw::readable (10.0f)));
    g.drawFittedText (shownStatus_, juce::Rectangle<int> (int (h.getX()) + 593, int (hy) + 36, 170, 44), juce::Justification::topLeft, 3, 0.85f);
    g.setColour (badge);
    g.fillRoundedRectangle (h.getX() + 593.0f, hy, 147.0f, 26.0f, 6.0f);
    drawText (g, familyKind (instrument.family), h.getX() + 593.0f, hy + 5.0f, 13.0f, badgeText, false, 147.0f,
        juce::Justification::centredTop);

    // panels
    for (const auto& r : { kVoicingPanel, kFxPanel, kPerformancePanel })
    {
        g.setColour (panel.withAlpha (0.94f));
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
    }
    const auto v = kVoicingPanel.toFloat();
    drawText (g, "VOICING", v.getX() + 20.0f, v.getY() + 18.0f, 11.0f, text, true);
    drawText (g, "The character beneath the keys", v.getX() + 104.0f, v.getY() + 18.0f, 11.0f, dim);
    g.setColour (panelEdge);
    g.fillRect (v.getX() + 20.0f, v.getY() + 49.0f, v.getWidth() - 40.0f, 1.0f);
    // the group titles centred over their controls, a rule to each side
    if (shownFamily_ >= 0)
    {
        int first = 0;
        for (const auto& [title, count] : voicingGroups (Family (shownFamily_)))
        {
            const int last = juce::jmin (first + count, shownVoicing_.size()) - 1;
            if (last < first)
                break;
            const auto a = voicing_[shownVoicing_[first]]->getBounds(), b = voicing_[shownVoicing_[last]]->getBounds();
            const auto span = juce::Rectangle<float> (float (a.getX() + 8), v.getY() + 58.0f, float (b.getRight() - a.getX() - 16), 16.0f);
            g.setFont (juce::FontOptions (tw::readable (9.0f), juce::Font::bold));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), title) + 16.0f;
            g.setColour (panelEdge);
            g.fillRect (span.getX(), span.getCentreY(), (span.getWidth() - w) * 0.5f, 1.0f);
            g.fillRect (span.getCentreX() + w * 0.5f, span.getCentreY(), (span.getWidth() - w) * 0.5f, 1.0f);
            g.setColour (dim);
            g.drawText (title, span, juce::Justification::centred, false);
            first = last + 1;
        }
    }

    const auto f = kFxPanel.toFloat();
    drawText (g, "EFFECT CHAIN", f.getX() + 20.0f, f.getY() + 16.0f, 11.0f, text, true);
    drawText (g, "MK8", f.getX() + 173.0f, f.getY() + 17.0f, 10.0f, dim);
    drawText (g, "Reverb is independent of FX bypass", f.getX() + 600.0f, f.getY() + 17.0f, 11.0f, dim, false, 408.0f,
        juce::Justification::topRight);

    const auto p = kPerformancePanel.toFloat();
    if (openModule_ < 0) // else the details of an effect lie over the row
    {
    const char* labels[] { "HUMANIZE", "VELOCITY", "MIDI LEARN", "MASTER" };
    const char* notes[] { "Per-strike variation", "Velocity curve", "Assign any available CC", "Post-FX output" };
    for (int k = 0; k < 4; ++k)
    {
        const float x = p.getX() + 20.0f + float (k * kPerformanceStep);
        drawText (g, labels[k], x, p.getY() + 16.0f, 9.0f, dim, true);
        drawText (g, notes[k], x, p.getY() + 78.0f, 10.0f, dim);
        if (k > 0)
        {
            g.setColour (panelEdge);
            g.fillRect (x - 21.0f, p.getY() + 18.0f, 1.0f, 76.0f);
        }
    }
    drawText (g, "Right-click a control", p.getX() + 20.0f + float (2 * kPerformanceStep), p.getY() + 44.0f, 13.0f, text);
    }

    // keyboard
    const auto k = kKeyboardPanel.toFloat();
    g.setColour (keyboardBack);
    g.fillRoundedRectangle (k, 8.0f);
    drawText (g, "KEYBOARD", k.getX() + 16.0f, k.getY() + 14.0f, 9.0f, dim, true);
    if (shownKeys_.first <= shownKeys_.second)
        drawText (g, noteName (shownKeys_.first) + utf8 (" \xe2\x80\x94 ") + noteName (shownKeys_.second), k.getX() + 16.0f,
            k.getY() + 34.0f, 12.0f, text);
    drawText (g, String (shownKeys_.second - shownKeys_.first + 1) + " keys", k.getX() + 16.0f, k.getY() + 52.0f, 10.0f, dim);

    // demo player area
    {
        const float px = k.getX() + 16.0f;
        const float py = k.getY();
        drawText (g, "DEMO", px, py + 68.0f, 9.0f, dim, true);

        // progress bar: 98 px wide, 6 px tall, below the button
        const juce::Rectangle<float> barBg (px, py + 122.0f, 98.0f, 6.0f);
        g.setColour (tw::colours::panelEdge);
        g.fillRoundedRectangle (barBg, 3.0f);
        const float progress = midiPlayer_.getProgress();
        if (progress > 0.0f)
        {
            g.setColour (tw::colours::accent);
            g.fillRoundedRectangle (barBg.withWidth (barBg.getWidth() * progress), 3.0f);
        }
    }

}

void PluginEditor::layoutCanvas()
{
    using R = juce::Rectangle<int>;
    about_.setBounds (18, 12, 176, 58);
    options_.setBounds (200, 16, 136, 48);
    presetBox_.setBounds (352, 34, 424, 26);
    prevPreset_.setBounds (790, 20, 36, 40);
    nextPreset_.setBounds (832, 20, 36, 40);
    savePreset_.setBounds (880, 20, 70, 40);
    deletePreset_.setBounds (956, 20, 70, 40);
    transpose_->setBounds (1060, 36, 104, 28);
    tune_->setBounds (1180, 36, 104, 28);

    browser_->setBounds (24, 104, 220, 610);
    meter_->setBounds (kHeaderPanel.getRight() - 258, kHeaderPanel.getY() + 6, 238, 92);
    // bottom of header, x-aligned with the badge, stopping before the Output meter
    cpuMeter_->setBounds (kHeaderPanel.getX() + 593, kHeaderPanel.getBottom() - 22, 155, 14);

    // voicing: the family's controls in a row, 125 wide at most
    resetVoicing_.setBounds (kVoicingPanel.getRight() - 150, kVoicingPanel.getY() + 11, 140, 28);
    const int n = juce::jmax (1, shownVoicing_.size());
    const int w = juce::jmin (125, 1000 / n);
    for (int i = 0; i < shownVoicing_.size(); ++i)
        voicing_[shownVoicing_[i]]->setBounds (kVoicingPanel.getX() + 14 + i * w, kVoicingPanel.getY() + 80, w, 116);

    // effect chain
    fxOn_.setBounds (kFxPanel.getX() + 132, kFxPanel.getY() + 13, 32, 20);
    for (size_t i = 0; i < fxModules_.size(); ++i)
        fxModules_[i]->setBounds (kFxPanel.getX() + 14 + int (i) * 125, kFxPanel.getY() + 46, 118, 92);
    for (auto& s : fxSections_)
        s->setBounds (kPerformancePanel);

    // performance row: humanize, velocity curve, polyphony (from panel), master
    auto cell = [] (int k) { return R (kPerformancePanel.getX() + 16 + k * kPerformanceStep, kPerformancePanel.getY() + 38, 160, 32); };
    humanize_->setBounds (cell (0));
    velocityCurve_->setBounds (cell (1));
    volume_->setBounds (cell (3));

    // keyboard: the keys of the instrument over the width
    const R keys (kKeyboardPanel.getX() + 134, kKeyboardPanel.getY() + 12, kKeyboardPanel.getWidth() - 146, kKeyboardPanel.getHeight() - 24);
    keyboard_.setBounds (keys);
    int whiteKeys = 0;
    for (int note = keyboard_.getRangeStart(); note <= keyboard_.getRangeEnd(); ++note)
        whiteKeys += juce::MidiMessage::isMidiNoteBlack (note) ? 0 : 1;
    keyboard_.setKeyWidth (float (keys.getWidth()) / float (juce::jmax (1, whiteKeys)));
    keyboard_.setBlackNoteLengthProportion (0.6f);

    // demo player: 130 px wide area to the left of the keys
    // "DEMO" label is painted in paintCanvas; play button and progress bar as components
    const int px = kKeyboardPanel.getX() + 16;
    const int py = kKeyboardPanel.getY();
    demoPlayButton_.setBounds (px, py + 86, 50, 28);
    if (demoSeekBar_ != nullptr)
        demoSeekBar_->setBounds (px, py + 122, 98, 14); // slightly taller than the 6 px bar for easier clicking
}

void PluginEditor::openDetails (int module)
{
    openModule_ = module == openModule_ ? -1 : module;
    for (size_t i = 0; i < fxSections_.size(); ++i)
    {
        fxSections_[i]->setVisible (int (i) == openModule_);
        static_cast<FxModule&> (*fxModules_[i]).setOpen (int (i) == openModule_);
    }
    for (auto* c : { humanize_.get(), velocityCurve_.get(), volume_.get() })
        c->setVisible (openModule_ < 0);
    canvas_.repaint(); // the labels of the performance row
    // keyboard focus only while the details are open (Escape closes them); otherwise the host keeps its keys
    setWantsKeyboardFocus (openModule_ >= 0);
    if (openModule_ >= 0)
        grabKeyboardFocus();
    else if (hasKeyboardFocus (false))
        giveAwayKeyboardFocus();
}

void PluginEditor::showAbout()
{
    aboutBox_ = &juce::CallOutBox::launchAsynchronously (
        std::make_unique<AboutPanel>(),
        getLocalArea (&about_, about_.getLocalBounds()), this);
}

void PluginEditor::showPerformance()
{
    performanceBox_ = &juce::CallOutBox::launchAsynchronously (
        std::make_unique<PerformancePanel> (processor_.state(), cpuVisible_, [this] (bool visible) {
            cpuVisible_ = visible;
            cpuMeter_->setVisible (visible);
        }),
        getLocalArea (&options_, options_.getLocalBounds()), this);
}

void PluginEditor::showInstrument()
{
    const int index = int (std::lround (processor_.state().getRawParameterValue (ids::instrument)->load()));
    const auto family = tw::instrument (index).family;
    const auto keys = processor_.instrumentKeys();
    if (index != shownInstrument_)
    {
        shownInstrument_ = index;
        browser_->repaint();
        canvas_.repaint();
    }
    if (int (family) == shownFamily_ && keys == shownKeys_)
        return;
    shownFamily_ = int (family);
    shownKeys_ = keys;
    shownVoicing_ = tw::voicingIds (family);
    for (auto& [id, knob] : voicing_)
    {
        knob->setVisible (shownVoicing_.contains (id));
        knob->setTitle (tw::voicingLabel (id, family), family);
    }
    if (keys.first <= keys.second)
        keyboard_.setAvailableRange (keys.first, keys.second);
    layoutCanvas();
    canvas_.repaint();
}

void PluginEditor::timerCallback()
{
    showInstrument();
    if (const auto status = processor_.instrumentStatus(); status != shownStatus_)
    {
        shownStatus_ = status;
        canvas_.repaint (kHeaderPanel);
    }
    resetVoicing_.setEnabled (!voicingIsNeutral());
    const bool fx = fxOn_.getToggleState();
    for (size_t i = 0; i < fxSections_.size(); ++i)
    {
        fxSections_[i]->setBypassed (!fx && i != kReverbSection);
    }

    // advance demo playback and repaint the keyboard panel when progress changes
    midiPlayer_.tick();
    const float progress = midiPlayer_.getProgress();
    const bool playing = midiPlayer_.isPlaying();
    if (std::abs (progress - shownProgress_) > 0.001f || playing != shownPlaying_)
    {
        shownProgress_ = progress;
        shownPlaying_ = playing;
        canvas_.repaint (kKeyboardPanel);
    }

    auto& presets = processor_.presets();
    if (presets.currentName() != shownPreset_ || presets.currentIsFactory() != shownFactory_)
        refreshPresetList();
}

void PluginEditor::refreshPresetList()
{
    auto& presets = processor_.presets();
    presetEntries_ = presets.entries();
    shownPreset_ = presets.currentName();
    shownFactory_ = presets.currentIsFactory();
    presetBox_.clear (juce::dontSendNotification);
    int selected = 0;
    bool userHeading = false;
    presetBox_.addSectionHeading ("Factory presets");
    for (size_t i = 0; i < presetEntries_.size(); ++i)
    {
        const auto& e = presetEntries_[i];
        if (!e.factory && !userHeading)
        {
            presetBox_.addSectionHeading ("User presets");
            userHeading = true;
        }
        presetBox_.addItem (e.name, int (i) + 1);
        if (e.name == shownPreset_ && e.factory == shownFactory_)
            selected = int (i) + 1;
    }
    presetBox_.setSelectedId (selected, juce::dontSendNotification);
    deletePreset_.setEnabled (!shownFactory_ && shownPreset_.isNotEmpty()); // the factory presets stay
}

void PluginEditor::confirm (const String& title, const String& message, const String& yes, std::function<void()> then)
{
    const auto options = juce::MessageBoxOptions()
                             .withIconType (juce::MessageBoxIconType::QuestionIcon)
                             .withTitle (title)
                             .withMessage (message)
                             .withButton (yes, 1)
                             .withButton ("Cancel", 0)
                             .withAssociatedComponent (this);
    juce::AlertWindow::showAsync (options, [action = std::move (then)] (int result) {
        if (result == 1)
            action();
    });
}

void PluginEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    const auto& presets = processor_.presets();
    w->addTextEditor ("name", presets.currentIsFactory() ? String() : presets.currentName());
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->setLookAndFeel (&lnf_);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result) {
        const auto name = w->getTextEditorContents ("name").trim();
        if (result != 1 || name.isEmpty())
            return;
        auto& pm = processor_.presets();
        auto write = [this, name] {
            if (!processor_.presets().save (name))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset",
                    "The preset could not be saved:\n" + processor_.presets().folder().getFullPathName(), "OK", this);
            refreshPresetList();
        };
        if (!pm.exists (name))
        {
            write();
            return;
        }
        confirm ("Save preset", utf8 ("\xe2\x80\x9c") + name + utf8 ("\xe2\x80\x9d already exists. Overwrite it?"), "Overwrite", write);
    }),
        true);
}

void PluginEditor::deletePreset()
{
    auto& presets = processor_.presets();
    if (presets.currentIsFactory() || presets.currentName().isEmpty())
        return;
    const auto name = presets.currentName();
    confirm ("Delete preset", "Move " + utf8 ("\xe2\x80\x9c") + name + utf8 ("\xe2\x80\x9d to the trash?"), "Delete", [this, name] {
            processor_.presets().remove (name);
            refreshPresetList();
        });
}

bool PluginEditor::voicingIsNeutral() const
{
    for (const auto& id : tw::allVoicingIds())
        if (const auto* p = processor_.state().getParameter (id); p != nullptr && std::abs (p->getValue() - p->getDefaultValue()) > 1e-6f)
            return false;
    return true;
}

// every voicing control back to its default in one go: one rebuild of the instrument (the loader waits for the controls to rest)
void PluginEditor::resetVoicing()
{
    for (const auto& id : tw::allVoicingIds())
        if (auto* p = processor_.state().getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        }
    resetVoicing_.setEnabled (false);
}
