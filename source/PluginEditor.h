// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// PluginEditor.h - preset bar, instrument browser, voicing, the effect chain with its details, performance row, keyboard
#pragma once

#include "LookAndFeel.h"
#include "MidiPlayer.h"
#include "PluginProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <map>
#include <type_traits>

namespace tw
{
// MIDI learn on a control: the right-click menu and the hint of the assigned CC (PluginEditor.cpp)
namespace learnui
{
    // "MIDI Learn" (or "Cancel MIDI Learn"), "Forget CC n", "Clear all"
    juce::PopupMenu menu (MidiLearn& learn, const juce::String& parameterId);
    void showMenu (MidiLearn& learn, const juce::String& parameterId, juce::Component& target);
    juce::String tooltip (const juce::String& base, int cc, bool learning);
    // "Name: what the control does" (tw::parameterHelp), the base of a control's tooltip
    juce::String describe (const juce::String& name, const juce::String& parameterId, engines::Family family);
    // compact: a dot instead of the tag (the switches)
    void paintHint (juce::Graphics& g, juce::Rectangle<int> bounds, int cc, bool learning, bool compact);
    MidiLearn* of (juce::AudioProcessorValueTreeState& state); // the processor's
} // namespace learnui

// a control (Slider, ToggleButton, ComboBox) whose parameter can be learned: a right click opens the MIDI learn menu instead
// of reaching the control, the tooltip and a small hint show the assigned CC
template <class Base>
class Learnable : public Base, private juce::ChangeListener
{
public:
    using Base::Base;
    ~Learnable() override
    {
        if (learn_ != nullptr)
            learn_->removeChangeListener (this);
    }

    // the text before the MIDI hint (the control's name and what it does)
    void setTooltipText (const juce::String& tooltip)
    {
        tooltip_ = tooltip;
        refresh();
    }

    void attachMidiLearn (MidiLearn* learn, const juce::String& parameterId, const juce::String& tooltip)
    {
        if (learn_ != nullptr)
            learn_->removeChangeListener (this);
        learn_ = learn;
        id_ = parameterId;
        tooltip_ = tooltip;
        if (learn_ != nullptr)
            learn_->addChangeListener (this);
        refresh();
    }
    const juce::String& parameterId() const { return id_; }
    // locked: drawn greyed (LookAndFeel::locked) and deaf to left clicks; a right click still opens the MIDI learn menu
    void setLocked (bool locked)
    {
        if (locked == locked_)
            return;
        locked_ = locked;
        this->getProperties().set (LookAndFeel::locked, locked);
        this->repaint();
    }
    void showMidiLearnMenu()
    {
        if (learn_ != nullptr)
            learnui::showMenu (*learn_, id_, *this);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (learn_ != nullptr && e.mods.isPopupMenu())
            showMidiLearnMenu();
        else if (!locked_)
            Base::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if ((learn_ == nullptr || !e.mods.isPopupMenu()) && !locked_)
            Base::mouseDrag (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if ((learn_ == nullptr || !e.mods.isPopupMenu()) && !locked_)
            Base::mouseUp (e);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        Base::paintOverChildren (g);
        if (cc_ >= 0 || learning_)
            learnui::paintHint (g, this->getLocalBounds(), cc_, learning_, std::is_base_of_v<juce::Button, Base>);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void refresh()
    {
        cc_ = learn_ != nullptr ? learn_->ccFor (id_) : -1;
        learning_ = learn_ != nullptr && learn_->learning() == id_;
        this->setTooltip (learnui::tooltip (tooltip_, cc_, learning_));
        this->repaint();
    }

    MidiLearn* learn_ = nullptr;
    juce::String id_, tooltip_;
    int cc_ = -1;
    bool learning_ = false, locked_ = false;
};

// a rotary control: the dial, its name below it and its value at the bottom, attached to a parameter
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& name);
    // the name on the panel and the tooltip, for the family whose instrument is loaded
    void setTitle (const juce::String& name, engines::Family family);
    void resized() override;
    Learnable<juce::Slider>& slider() { return slider_; }

private:
    Learnable<juce::Slider> slider_;
    juce::Label label_;
    juce::String id_, parameterName_;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment_;
};

// the details of an effect: its title and switch at the left, its controls in one row to the right
class Section : public juce::Component
{
public:
    Section (const juce::String& title, juce::AudioProcessorValueTreeState& state, const char* switchId = nullptr);
    void add (std::unique_ptr<juce::Component> c, float weight = 1.0f);
    float weight() const;
    void setBypassed (bool bypassed); // the chain is off: its controls dimmed, its switch greyed and locked, not the panel
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String title_;
    std::unique_ptr<Learnable<juce::ToggleButton>> switch_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> switchAttachment_;
    std::vector<std::pair<std::unique_ptr<juce::Component>, float>> items_;
};

// the editor's content at the size of the design (kWidth x kHeight); the editor scales it to the window
class Canvas : public juce::Component
{
public:
    static constexpr int kWidth = 1320, kHeight = 920;
    std::function<void (juce::Graphics&)> painter;
    void paint (juce::Graphics& g) override
    {
        if (painter)
            painter (g);
    }
};
} // namespace tw

class PluginEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void refreshPresetList();
    void confirm (const juce::String& title, const juce::String& message, const juce::String& yes, std::function<void()> then);
    void savePresetDialog();
    void deletePreset();
    void resetVoicing();
    bool voicingIsNeutral() const;
    void showInstrument(); // the voicing controls of the instrument's family and its keys
    void showAbout();      // a click on the name: version, licence, credits
    void showPerformance(); // quality profiles, polyphony, CPU meter toggle
    void openDetails (int module); // the details of an effect in place of the performance row; -1 closes them
    void layoutCanvas();
    void paintCanvas (juce::Graphics&);

    PluginProcessor& processor_;
    tw::LookAndFeel lnf_;
    juce::TooltipWindow tooltips_ { this, 600 };
    tw::Canvas canvas_;
    juce::Image background_; // the picture behind the panels (assets/background.jpg)

    // preset bar
    juce::TextButton about_; // over the name; opens About
    juce::TextButton options_; // ⋯ menu: About + Performance
    juce::Component::SafePointer<juce::CallOutBox> aboutBox_;
    juce::Component::SafePointer<juce::CallOutBox> performanceBox_;
    juce::TextButton prevPreset_, nextPreset_, savePreset_ { "Save" }, deletePreset_ { "Delete" };
    juce::ComboBox presetBox_;
    std::vector<tw::PresetManager::Entry> presetEntries_;
    std::unique_ptr<juce::Component> transpose_, tune_;
    juce::String shownPreset_;
    bool shownFactory_ = false;

    // the instruments at the left, the loaded one's header and level
    std::unique_ptr<juce::Component> browser_, meter_, cpuMeter_;

    // voicing
    std::map<juce::String, std::unique_ptr<tw::Knob>> voicing_; // every voicing control; the family's are shown
    juce::StringArray shownVoicing_;
    int shownFamily_ = -1, shownInstrument_ = -1;
    std::pair<int, int> shownKeys_ { -1, -1 };
    juce::TextButton resetVoicing_ { "Reset to calibrated" };

    // effect chain: a module per effect, a click opens its details
    tw::Learnable<juce::ToggleButton> fxOn_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fxOnAttachment_;
    std::vector<std::unique_ptr<juce::Component>> fxModules_;
    std::vector<std::unique_ptr<tw::Section>> fxSections_;
    int openModule_ = -1;
    static constexpr size_t kReverbSection = 7; // the last section: not dimmed by the FX switch

    // performance row
    std::unique_ptr<juce::Component> humanize_, velocityCurve_, polyphony_, volume_;

    // CPU meter visibility (UI preference only — not a saved parameter; toggle in the about/settings panel)
    bool cpuVisible_ = false;

    juce::MidiKeyboardComponent keyboard_;
    juce::String shownStatus_; // the instrument's status line, in its header

    // demo player (left side of the keyboard panel)
    MidiPlayer midiPlayer_;
    juce::TextButton demoPlayButton_;
    juce::Component* demoSeekBar_ = nullptr; // owned by canvas_
    float shownProgress_ = 0.0f;
    bool shownPlaying_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
