// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "helpers/allocation_counter.h"
#include "helpers/test_helpers.h"

#include <InstrumentVoice.h>
#include <Parameters.h>
#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <PresetManager.h>
#include <VelocityCurve.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <sound_engine.h>

#include <algorithm>

namespace
{
int instrumentCount() { return int (tw::instruments().size()); }

// processes empty blocks until the voice for the current parameters plays (the loader builds it on its thread)
bool waitForInstrument (PluginProcessor& p, int blockSize, double seconds = 30.0)
{
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    const auto until = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    while (juce::Time::getMillisecondCounterHiRes() < until)
    {
        p.processBlock (buffer, midi);
        if (p.instrumentReady())
            return true;
        juce::Thread::sleep (5);
    }
    return false;
}

// waits for the voice of the current parameters and then for the one before it: after a voicing change that one rings out
// next to the new voice, which a measurement must not include (release the keys first)
bool waitForInstrumentAlone (PluginProcessor& p, int blockSize)
{
    if (!waitForInstrument (p, blockSize))
        return false;
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    for (int b = 0; b < int (90.0 * 48000.0 / blockSize) && p.ringingOut(); ++b)
        p.processBlock (buffer, midi);
    return !p.ringingOut();
}

// plays one note for `seconds` and returns the RMS of the left and right channel
std::pair<double, double> playNote (PluginProcessor& p, double rate, int blockSize, int note, double seconds)
{
    juce::AudioBuffer<float> buffer (2, blockSize);
    double sumL = 0.0, sumR = 0.0;
    long frames = 0;
    const int blocks = int (seconds * rate / blockSize);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 7);
        buffer.clear();
        p.processBlock (buffer, midi);
        for (int i = 0; i < blockSize; ++i)
        {
            sumL += double (buffer.getSample (0, i)) * buffer.getSample (0, i);
            sumR += double (buffer.getSample (1, i)) * buffer.getSample (1, i);
        }
        frames += blockSize;
    }
    return { std::sqrt (sumL / double (frames)), std::sqrt (sumR / double (frames)) };
}

void setParam (PluginProcessor& p, const char* id, float value)
{
    auto* param = dynamic_cast<juce::RangedAudioParameter*> (p.state().getParameter (id));
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}
} // namespace

TEST_CASE ("Plugin instance", "[instance]")
{
    PluginProcessor plugin;
    CHECK_THAT (plugin.getName().toStdString(), Catch::Matchers::Equals ("ToneWerk"));
    CHECK (plugin.getProgramName (0).isNotEmpty());
    CHECK (plugin.acceptsMidi());
}

TEST_CASE ("The instruments are the presets of the engines", "[parameters]")
{
    using tw::engines::Family;
    CHECK (tw::instrumentNames().size() == instrumentCount());
    // every preset of every engine is an instrument, and every instrument a preset of its engine
    int presets = 0;
    for (const auto family : { Family::Tines, Family::Reeds, Family::Hybrid, Family::Modal, Family::LA })
        for (int k = 0; k < tw::engines::presetCount (family); ++k, ++presets)
        {
            const auto id = tw::engines::presetId (family, k);
            INFO (id);
            const int index = tw::instrumentIndex (id);
            REQUIRE (index >= 0);
            CHECK (tw::instrument (index).family == family);
        }
    CHECK (presets == instrumentCount());

    PluginProcessor plugin;
    for (const auto& id : tw::allParameterIds())
        CHECK (plugin.state().getParameter (id) != nullptr);
    CHECK (int (plugin.getParameters().size()) == tw::allParameterIds().size());
}

// the index is saved in projects
TEST_CASE ("New instruments do not move the old ones", "[parameters]")
{
    const juce::StringArray saved { "mark1", "mark2", "mark5", "mark7", "mark8", "sparkletop", "wurli", "pianet", "clavinet",
        "splendid_hybrid", "salamander", "upright", "concert-grand", "soft-felt", "bright-hammers", "gentle-touch", "quick-dampers" };
    for (int i = 0; i < saved.size(); ++i)
        CHECK (tw::instrumentId (i) == saved[i]);
    CHECK (tw::instrumentIndex ("la_piano") == saved.size());
}

TEST_CASE ("A note sounds at every host rate", "[audio]")
{
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
    {
        DYNAMIC_SECTION ("host rate " << rate)
        {
            PluginProcessor plugin;
            plugin.setRateAndBufferSizeDetails (rate, 256);
            plugin.prepareToPlay (rate, 256);
            setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
            REQUIRE (waitForInstrument (plugin, 256));
            INFO (plugin.instrumentStatus());
            const auto [l, r] = playNote (plugin, rate, 256, 60, 1.0);
            CHECK (l > 1e-3);
            CHECK (r > 1e-3);
            CHECK (std::isfinite (l));
        }
    }
}

TEST_CASE ("Every instrument builds and plays", "[audio][instruments]")
{
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
    for (int i = 0; i < instrumentCount(); ++i)
    {
        INFO ("instrument " << tw::instrumentId (i));
        setParam (plugin, tw::ids::instrument, float (i));
        REQUIRE (waitForInstrument (plugin, 512));
        INFO (plugin.instrumentStatus());
        const auto [l, r] = playNote (plugin, 48000.0, 512, 64, 0.6);
        CHECK (l > 1e-4);
        CHECK (l < 1.0);
    }
}

TEST_CASE ("The effect chain changes the sound and stays bounded", "[audio][fx]")
{
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
    REQUIRE (waitForInstrument (plugin, 512));
    const auto dry = playNote (plugin, 48000.0, 512, 55, 0.8);
    setParam (plugin, tw::ids::fxOn, 1.0f);
    setParam (plugin, tw::ids::fxDrive, 100.0f);
    const auto wet = playNote (plugin, 48000.0, 512, 55, 0.8);
    CHECK (std::abs (wet.first - dry.first) > 1e-4);
    CHECK (wet.first < 1.0);
}

TEST_CASE ("The reverb lengthens the release", "[audio][reverb]")
{
    // energy from 0.2 to 1.2 s after the note-off, with the reverb off and on
    auto tail = [] (bool reverb) {
        PluginProcessor plugin;
        plugin.setRateAndBufferSizeDetails (48000.0, 512);
        plugin.prepareToPlay (48000.0, 512);
        setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
        REQUIRE (waitForInstrument (plugin, 512));
        setParam (plugin, tw::ids::reverbOn, reverb ? 1.0f : 0.0f);
        setParam (plugin, tw::ids::reverbDecay, 3.0f);
        juce::AudioBuffer<float> buffer (2, 512);
        double energy = 0.0;
        for (int b = 0; b < int (2.0 * 48000.0 / 512); ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            if (b == int (0.3 * 48000.0 / 512))
                midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            buffer.clear();
            plugin.processBlock (buffer, midi);
            const double t = double (b) * 512.0 / 48000.0 - 0.3;
            if (t >= 0.2 && t < 1.2)
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 512; ++i)
                        energy += double (buffer.getSample (ch, i)) * buffer.getSample (ch, i);
        }
        return energy;
    };
    const double dry = tail (false), wet = tail (true);
    WARN ("release tail: reverb off " << 10.0 * std::log10 (dry + 1e-30) << " dB, on " << 10.0 * std::log10 (wet + 1e-30) << " dB");
    CHECK (wet > 2.0 * dry);
}

// A switch flipped while a chord sounds: the largest sample-to-sample step within 5 ms of the switch against the largest one in the
// half second before it. A hard cut between the dry and the processed signal shows up as a step far above the signal's own.
static double switchClick (const char* switchId, bool on)
{
    PluginProcessor plugin;
    constexpr double rate = 48000.0;
    constexpr int block = 256;
    plugin.setRateAndBufferSizeDetails (rate, block);
    plugin.prepareToPlay (rate, block);
    setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
    REQUIRE (waitForInstrument (plugin, block));
    setParam (plugin, switchId, on ? 0.0f : 1.0f);
    juce::AudioBuffer<float> buffer (2, block);
    std::vector<float> outL;
    const int switchBlock = int (1.0 * rate / block);
    for (int b = 0; b < switchBlock + int (0.2 * rate / block); ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            for (const int note : { 48, 55, 60, 64 })
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 110), 0);
        if (b == switchBlock)
            setParam (plugin, switchId, on ? 1.0f : 0.0f);
        buffer.clear();
        plugin.processBlock (buffer, midi);
        outL.insert (outL.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + block);
    }
    const size_t at = size_t (switchBlock * block), win = size_t (0.005 * rate);
    double before = 0.0, around = 0.0;
    for (size_t i = at - size_t (0.5 * rate); i < at; ++i)
        before = std::max (before, double (std::abs (outL[i] - outL[i - 1])));
    for (size_t i = at; i < at + win; ++i)
        around = std::max (around, double (std::abs (outL[i] - outL[i - 1])));
    return around / before;
}

TEST_CASE ("Switching the effects while playing does not click", "[audio][fx]")
{
    for (const char* id : { tw::ids::fxOn, tw::ids::reverbOn })
        for (const bool on : { true, false })
        {
            const double ratio = switchClick (id, on);
            WARN (id << (on ? " on" : " off") << ": largest step at the switch / before = " << ratio);
            CHECK (ratio < 1.5);
        }
}

// A program change while a pedalled chord still sounds: a loud preset with effects and reverb gives way to a plain one of
// another instrument. The level must not rise above what sounded before the switch (peaks of 5 ms windows, both channels).
TEST_CASE ("Loading a factory preset while notes sound does not burst", "[audio][presets]")
{
    PluginProcessor plugin;
    constexpr double rate = 48000.0;
    constexpr int block = 256;
    plugin.setRateAndBufferSizeDetails (rate, block);
    plugin.prepareToPlay (rate, block);
    const auto names = plugin.presets().factoryNames();
    const int from = names.indexOf ("Just The 2 Of Us"), to = names.indexOf ("Wurlitzer 200A");
    REQUIRE (from >= 0);
    REQUIRE (to >= 0);
    REQUIRE (plugin.presets().loadFactory (from));
    setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
    REQUIRE (waitForInstrumentAlone (plugin, block));

    juce::AudioBuffer<float> buffer (2, block);
    std::vector<float> out; // the larger magnitude of the two channels
    auto run = [&] (juce::MidiBuffer& midi) {
        buffer.clear();
        plugin.processBlock (buffer, midi);
        for (int i = 0; i < block; ++i)
            out.push_back (std::max (std::abs (buffer.getSample (0, i)), std::abs (buffer.getSample (1, i))));
    };
    const int releaseBlock = int (1.0 * rate / block), switchBlock = int (1.2 * rate / block);
    for (int b = 0; b <= switchBlock; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
        {
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
            for (const int note : { 48, 55, 60, 64 })
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        }
        if (b == releaseBlock)
            for (const int note : { 48, 55, 60, 64 })
                midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
        if (b == switchBlock)
            midi.addEvent (juce::MidiMessage::programChange (1, to), block - 1);
        run (midi);
    }
    const size_t at = out.size();
    plugin.dispatchMidi(); // the plugin's timer: loads the factory preset
    CHECK (plugin.presets().currentName() == "Wurlitzer 200A");
    // on through the build of the new instrument (the loader's thread, in real time) and the fade of the old one
    const auto until = juce::Time::getMillisecondCounterHiRes() + 30000.0;
    juce::MidiBuffer none;
    for (int b = 0; b < int (0.3 * rate / block) || !plugin.instrumentReady(); ++b)
    {
        REQUIRE (juce::Time::getMillisecondCounterHiRes() < until);
        run (none);
        if (!plugin.instrumentReady())
            juce::Thread::sleep (1);
    }
    for (int b = 0; b < int (0.2 * rate / block); ++b)
        run (none);

    const size_t win = size_t (0.005 * rate);
    auto peak = [&] (size_t begin) { return double (*std::max_element (out.begin() + long (begin), out.begin() + long (begin + win))); };
    double before = 0.0, after = 0.0;
    size_t worst = at;
    for (size_t i = at - 40 * win; i < at; i += win) // the 200 ms since the keys went up
        before = std::max (before, peak (i));
    for (size_t i = at; i + win <= out.size(); i += win)
        if (const double p = peak (i); p > after)
        {
            after = p;
            worst = i;
        }
    REQUIRE (before > 0.01);
    const double riseDb = juce::Decibels::gainToDecibels (after / before);
    WARN ("peak before the switch " << juce::Decibels::gainToDecibels (before) << " dBFS, largest after it "
                                    << juce::Decibels::gainToDecibels (after) << " dBFS (" << riseDb << " dB) at "
                                    << double (worst - at) * 1000.0 / rate << " ms");
    // what remains is the old instrument at the new preset's settings (here without its effects, 2 dB up) until the new one
    // is built; the burst was 10 dB
    CHECK (riseDb < 3.0);
}

TEST_CASE ("User presets round-trip", "[presets]")
{
    PluginProcessor plugin;
    auto& presets = plugin.presets();
    const auto dir = juce::File::createTempFile ("tonewerk-presets");
    presets.setFolder (dir);

    setParam (plugin, tw::ids::instrument, 3.0f);
    setParam (plugin, tw::ids::fxOn, 1.0f);
    setParam (plugin, tw::ids::delayTime, 1.25f);
    REQUIRE (presets.save ("Test Preset"));
    CHECK (presets.userNames().contains ("Test Preset"));
    CHECK (presets.currentName() == "Test Preset");

    REQUIRE (presets.loadFactory (0));
    CHECK (presets.currentIsFactory());
    CHECK (plugin.state().getRawParameterValue (tw::ids::delayTime)->load() != 1.25f);

    REQUIRE (presets.loadUser ("Test Preset"));
    CHECK (int (plugin.state().getRawParameterValue (tw::ids::instrument)->load()) == 3);
    CHECK (plugin.state().getRawParameterValue (tw::ids::fxOn)->load() > 0.5f);
    CHECK (std::abs (plugin.state().getRawParameterValue (tw::ids::delayTime)->load() - 1.25f) < 0.01f);

    // the plugin state carries the preset name
    juce::MemoryBlock block;
    plugin.getStateInformation (block);
    PluginProcessor other;
    other.setStateInformation (block.getData(), int (block.getSize()));
    CHECK (other.presets().currentName() == "Test Preset");
    CHECK (int (other.state().getRawParameterValue (tw::ids::instrument)->load()) == 3);

    REQUIRE (presets.remove ("Test Preset"));
    CHECK (!presets.userNames().contains ("Test Preset"));
    dir.deleteRecursively();
}

TEST_CASE ("Every factory preset loads", "[presets]")
{
    PluginProcessor plugin;
    const auto names = plugin.presets().factoryNames();
    REQUIRE (!names.isEmpty());
    for (int i = 0; i < names.size(); ++i)
    {
        INFO (names[i]);
        CHECK (plugin.presets().loadFactory (i));
        CHECK (plugin.presets().currentName() == names[i]);
    }
}

TEST_CASE ("The LA piano preset is the last program", "[presets]")
{
    PluginProcessor plugin;
    const auto names = plugin.presets().factoryNames();
    CHECK (names[names.size() - 1] == "LA Piano 80s");
    REQUIRE (plugin.presets().loadFactory (names.size() - 1));
    CHECK (int (plugin.state().getRawParameterValue (tw::ids::instrument)->load()) == tw::instrumentIndex ("la_piano"));
    CHECK (plugin.state().getRawParameterValue (tw::ids::fxOn)->load() > 0.5f);
    CHECK (plugin.state().getRawParameterValue (tw::ids::chorusOn)->load() > 0.5f);
    CHECK (plugin.state().getRawParameterValue (tw::ids::reverbOn)->load() > 0.5f);
}

TEST_CASE ("The editor opens", "[editor]")
{
    runWithinPluginEditor ([] (PluginProcessor& plugin) {
        auto* editor = plugin.getActiveEditor();
        REQUIRE (editor != nullptr);
        CHECK (editor->getWidth() > 0);
    });
}

TEST_CASE ("Closing the editor with the about box open does not crash", "[editor]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditor());
    REQUIRE (editor != nullptr);
    juce::Button* about = nullptr;
    std::function<void (juce::Component&)> findAbout = [&] (juce::Component& c) {
        if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTooltip() == "About ToneWerk")
            about = b;
        for (auto* child : c.getChildren())
            findAbout (*child);
    };
    findAbout (*editor);
    REQUIRE (about != nullptr);
    const int before = editor->getNumChildComponents();
    about->onClick();
    CHECK (editor->getNumChildComponents() == before + 1); // the box is open, inside the editor
    editor.reset();                                         // ... and goes with it
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    SUCCEED();
}

// writes a PNG of the editor to $TONEWERK_SNAPSHOT, with the instrument $TONEWERK_SNAPSHOT_INSTRUMENT (an engine preset id;
// default the first); with $TONEWERK_SNAPSHOT_MIDI set, a few learned CCs, one control learning and the MIDI learn menu of the
// drive knob drawn in; with $TONEWERK_SNAPSHOT_DETAILS the details of an effect open, with $TONEWERK_SNAPSHOT_ABOUT the about
// box (hidden: ./Tests "[.snapshot]")
TEST_CASE ("Editor snapshot", "[.snapshot]")
{
    const auto path = juce::SystemStats::getEnvironmentVariable ("TONEWERK_SNAPSHOT", {});
    if (!juce::File::isAbsolutePath (path))
        SKIP ("TONEWERK_SNAPSHOT not set");
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);
    if (const auto id = juce::SystemStats::getEnvironmentVariable ("TONEWERK_SNAPSHOT_INSTRUMENT", {}); id.isNotEmpty())
    {
        REQUIRE (tw::instrumentIndex (id) >= 0);
        setParam (plugin, tw::ids::instrument, float (tw::instrumentIndex (id)));
    }
    REQUIRE (waitForInstrument (plugin, 512));
    const bool midi = juce::SystemStats::getEnvironmentVariable ("TONEWERK_SNAPSHOT_MIDI", {}).isNotEmpty();
    if (midi)
    {
        auto& learn = plugin.midiLearn();
        learn.assign (1, tw::ids::volume);
        learn.assign (21, tw::ids::fxDrive);
        learn.assign (22, tw::ids::chorusOn);
        learn.assign (23, tw::ids::panWave);
        learn.assign (24, tw::ids::fxOn);
        learn.beginLearn (tw::ids::reverbMix);
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditorAndMakeActive());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // the change messages of the assignments
    // with $TONEWERK_SNAPSHOT_DETAILS set to an effect's name (e.g. Reverb), a click on its module opens its details
    if (const auto effect = juce::SystemStats::getEnvironmentVariable ("TONEWERK_SNAPSHOT_DETAILS", {}); effect.isNotEmpty())
    {
        juce::Component* module = nullptr;
        std::function<void (juce::Component&)> findModule = [&] (juce::Component& c) {
            if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c); t != nullptr && t->getTooltip() == effect + ": click for all its controls")
                module = &c;
            for (auto* child : c.getChildren())
                findModule (*child);
        };
        findModule (*editor);
        REQUIRE (module != nullptr);
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent click (juce::Desktop::getInstance().getMainMouseSource(), { 20.0f, 20.0f }, {}, 0.0f, 0.0f, 0.0f, 0.0f,
            0.0f, module, module, now, { 20.0f, 20.0f }, now, 1, false);
        module->mouseUp (click);
    }
    // with $TONEWERK_SNAPSHOT_ABOUT set, the about box is open
    if (juce::SystemStats::getEnvironmentVariable ("TONEWERK_SNAPSHOT_ABOUT", {}).isNotEmpty())
    {
        juce::Button* about = nullptr;
        std::function<void (juce::Component&)> findAbout = [&] (juce::Component& c) {
            if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTooltip() == "About ToneWerk")
                about = b;
            for (auto* child : c.getChildren())
                findAbout (*child);
        };
        findAbout (*editor);
        REQUIRE (about != nullptr);
        about->triggerClick();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100); // triggerClick is asynchronous
    }
    auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    if (midi)
    {
        // the menu opens in a window of its own: drawn into the image beside the knob it belongs to
        std::function<tw::Learnable<juce::Slider>*(juce::Component&)> find = [&] (juce::Component& c) -> tw::Learnable<juce::Slider>* {
            if (auto* s = dynamic_cast<tw::Learnable<juce::Slider>*> (&c); s != nullptr && s->parameterId() == tw::ids::fxDrive)
                return s;
            for (auto* child : c.getChildren())
                if (auto* s = find (*child))
                    return s;
            return nullptr;
        };
        auto* knob = find (*editor);
        REQUIRE (knob != nullptr);
        knob->showMidiLearnMenu();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        juce::Component* window = nullptr;
        for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
            if (auto* c = juce::Desktop::getInstance().getComponent (i); c != nullptr && c->isVisible() && c != editor.get())
                window = c;
        REQUIRE (window != nullptr);
        const auto menuImage = window->createComponentSnapshot (window->getLocalBounds(), true, 1.0f);
        const auto at = editor->getLocalArea (knob, knob->getLocalBounds()).getCentre();
        juce::Graphics g (image);
        g.drawImageAt (menuImage, at.x, at.y);
        juce::PopupMenu::dismissAllActiveMenus();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    }
    juce::File file (path);
    file.deleteFile();
    juce::FileOutputStream out (file);
    REQUIRE (juce::PNGImageFormat().writeImageToStream (image, out));
    plugin.editorBeingDeleted (editor.get());
}

// how long a note takes from its note-on to the attack, per instrument (hidden: ./Tests "[.latency]")
TEST_CASE ("Note onset latency", "[.latency]")
{
    for (const double rate : { 44100.0, 48000.0 })
    {
        PluginProcessor plugin;
        constexpr int block = 64;
        plugin.setRateAndBufferSizeDetails (rate, block);
        plugin.prepareToPlay (rate, block);
        setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
        for (int i = 0; i < instrumentCount(); ++i)
        {
            setParam (plugin, tw::ids::instrument, float (i));
            REQUIRE (waitForInstrument (plugin, block));
            // let the switch fade settle, then play from silence
            juce::AudioBuffer<float> buffer (2, block);
            juce::MidiBuffer none;
            for (int b = 0; b < int (0.2 * rate / block); ++b)
                plugin.processBlock (buffer, none);
            std::vector<float> out;
            for (int b = 0; b < int (0.5 * rate / block); ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                buffer.clear();
                plugin.processBlock (buffer, midi);
                out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + block);
            }
            float peak = 0.0f;
            size_t peakAt = 0;
            for (size_t k = 0; k < out.size(); ++k)
                if (std::abs (out[k]) > peak)
                    peak = std::abs (out[k]), peakAt = k;
            auto first = [&] (float fraction) {
                for (size_t k = 0; k < out.size(); ++k)
                    if (std::abs (out[k]) >= fraction * peak)
                        return 1000.0 * double (k) / rate;
                return -1.0;
            };
            WARN (juce::String (rate, 0) << " Hz  " << tw::instrumentId (i).paddedRight (' ', 10)
                  << " -40 dB at " << juce::String (first (0.01f), 2) << " ms, -20 dB at " << juce::String (first (0.1f), 2)
                  << " ms, peak at " << juce::String (1000.0 * double (peakAt) / rate, 2) << " ms");
        }
    }
}

// every instrument at the voicing extremes: level, peak and brightness against neutral (hidden: ./Tests "[.voicing]")
TEST_CASE ("Voicing extremes per instrument", "[.voicing]")
{
    struct Setting
    {
        const char* id;
        float value;
    };
    const std::vector<std::vector<Setting>> settings {
        {}, { { tw::ids::hardness, -200 } }, { { tw::ids::hardness, 200 } }, { { tw::ids::decay, -90 } }, { { tw::ids::decay, 300 } },
        { { tw::ids::unison, -100 } }, { { tw::ids::unison, 200 } }, { { tw::ids::stretch, -20 } }, { { tw::ids::stretch, 20 } },
        { { tw::ids::hammerMass, -80 } }, { { tw::ids::hammerMass, 100 } }, { { tw::ids::strikePoint, -50 } },
        { { tw::ids::strikePoint, 100 } }, { { tw::ids::gauge, -30 } }, { { tw::ids::gauge, 100 } }, { { tw::ids::pickupGap, -80 } },
        { { tw::ids::pickupGap, 300 } }, { { tw::ids::pickupOffset, -1 } }, { { tw::ids::pickupOffset, 1 } },
        { { tw::ids::tonebarDetune, -50 } }, { { tw::ids::tonebarDetune, 50 } }, { { tw::ids::damperRelease, -90 } },
        { { tw::ids::damperRelease, 300 } }
    };
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
    for (int i = 0; i < instrumentCount(); ++i)
    {
        double rms0 = 0.0, bright0 = 0.0;
        for (const auto& set : settings)
        {
            for (const auto& id : tw::allVoicingIds())
                setParam (plugin, id.toRawUTF8(), 0.0f);
            setParam (plugin, tw::ids::instrument, float (i));
            if (!set.empty() && !tw::voicingIds (tw::instrument (i).family).contains (set[0].id))
                continue; // not a control of this instrument
            for (const auto& s : set)
                setParam (plugin, s.id, s.value);
            REQUIRE (waitForInstrumentAlone (plugin, 512));
            juce::AudioBuffer<float> buffer (2, 512);
            double sum = 0.0, diff = 0.0, peak = 0.0;
            float last = 0.0f;
            for (int b = 0; b < int (1.0 * 48000.0 / 512); ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    for (const int note : { 40, 52, 64, 76 })
                        midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                buffer.clear();
                plugin.processBlock (buffer, midi);
                for (int k = 0; k < 512; ++k)
                {
                    const float x = buffer.getSample (0, k);
                    sum += double (x) * x;
                    diff += double (x - last) * (x - last); // first difference: a crude brightness measure
                    peak = std::max (peak, double (std::abs (x)));
                    last = x;
                }
            }
            juce::MidiBuffer off;
            off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            plugin.processBlock (buffer, off);
            const double rms = std::sqrt (sum / 48000.0), bright = std::sqrt (diff / std::max (sum, 1e-30));
            if (set.empty())
                rms0 = rms, bright0 = bright;
            WARN (tw::instrumentId (i).paddedRight (' ', 10)
                  << (set.empty() ? juce::String ("neutral") : juce::String (set[0].id) + "=" + juce::String (set[0].value)).paddedRight (' ', 24)
                  << " level " << juce::String (20.0 * std::log10 (rms / rms0), 1) << " dB, peak " << juce::String (peak, 3)
                  << ", brightness " << juce::String (20.0 * std::log10 (bright / bright0), 1) << " dB"
                  << (std::isfinite (rms) ? "" : "  NOT FINITE"));
        }
    }
}

TEST_CASE ("A voicing change lets the sounding notes ring out", "[audio][voicing]")
{
    auto rmsOf = [] (PluginProcessor& p, juce::MidiBuffer midi, double seconds) {
        juce::AudioBuffer<float> buffer (2, 512);
        double sum = 0.0;
        const int blocks = int (seconds * 48000.0 / 512);
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            p.processBlock (buffer, midi);
            midi.clear();
            for (int k = 0; k < 512; ++k)
                sum += double (buffer.getSample (0, k)) * buffer.getSample (0, k);
        }
        return std::sqrt (sum / (blocks * 512.0));
    };
    for (int i = 0; i < instrumentCount(); ++i)
    {
        PluginProcessor plugin;
        plugin.setRateAndBufferSizeDetails (48000.0, 512);
        plugin.prepareToPlay (48000.0, 512);
        setParam (plugin, tw::ids::instrument, float (i));
        REQUIRE (waitForInstrument (plugin, 512));

        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
        const double before = rmsOf (plugin, on, 0.1);
        REQUIRE (before > 1e-4);
        CHECK_FALSE (plugin.ringingOut());

        // the key stays down while the voicing changes: the note keeps sounding in the old voice
        setParam (plugin, tw::ids::hardness, 50.0f);
        REQUIRE (waitForInstrument (plugin, 512));
        CHECK (plugin.ringingOut());
        const double held = rmsOf (plugin, {}, 0.1);
        WARN (tw::instrumentId (i).paddedRight (' ', 10) << " held note after the change: "
                                                         << juce::String (20.0 * std::log10 (held / before), 1) << " dB");
        CHECK (held > 1e-4);

        // a new strike while the old voice rings; its key stays down
        juce::MidiBuffer second;
        second.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        rmsOf (plugin, second, 0.1);

        // the release of the old key reaches the old voice: it damps, and the voice is handed back
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::noteOff (1, 48), 0);
        rmsOf (plugin, off, 0.1);
        bool rungOut = false;
        for (int t = 0; t < 200 && !rungOut; ++t)
        {
            rmsOf (plugin, {}, 0.1);
            rungOut = !plugin.ringingOut();
        }
        CHECK (rungOut);

        // what sounds now is the new strike: it went to the new voice, not to the one that is gone
        rmsOf (plugin, {}, 0.1); // the old voice's last fade
        CHECK (rmsOf (plugin, {}, 0.1) > 1e-4);
        juce::MidiBuffer last;
        last.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        rmsOf (plugin, last, 0.1);
    }
}

TEST_CASE ("The voicing reset button sets the voicing back to neutral", "[editor]")
{
    PluginProcessor plugin;
    for (const char* id : { tw::ids::hardness, tw::ids::decay, tw::ids::unison, tw::ids::stretch, tw::ids::hammerMass, tw::ids::damperRelease })
        setParam (plugin, id, std::string (id) == tw::ids::stretch ? 10.0f : 50.0f);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditorAndMakeActive());
    juce::TextButton* reset = nullptr;
    std::function<void (juce::Component&)> find = [&] (juce::Component& c) {
        if (auto* b = dynamic_cast<juce::TextButton*> (&c); b != nullptr && b->getButtonText() == "Reset to calibrated")
            reset = b;
        for (auto* child : c.getChildren())
            find (*child);
    };
    find (*editor);
    REQUIRE (reset != nullptr);
    CHECK (reset->isEnabled());
    reset->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // triggerClick is asynchronous
    for (const auto& id : tw::allVoicingIds())
        CHECK (std::abs (plugin.state().getRawParameterValue (id)->load()) < 1e-4f);
    CHECK (!reset->isEnabled());
    plugin.editorBeingDeleted (editor.get());
}

TEST_CASE ("Modal voicing knobs change the sound after the instrument is loaded", "[audio][voicing][modal]")
{
    // find the first modal instrument
    int modalIdx = -1;
    for (int i = 0; i < instrumentCount(); ++i)
        if (tw::instrument (i).family == tw::engines::Family::Modal) { modalIdx = i; break; }
    REQUIRE (modalIdx >= 0);

    // Render past the latency and return one block of steady-state audio after a note-on.
    auto captureBlock = [] (PluginProcessor& p, int note) {
        juce::AudioBuffer<float> buf (2, 512);
        // skip enough blocks to clear the resampler latency (up to ~100 ms at 48 kHz)
        const int skip = int (0.1 * 48000.0 / 512) + 1;
        for (int b = 0; b <= skip; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
            buf.clear();
            p.processBlock (buf, midi);
        }
        std::vector<float> samples (512);
        for (int k = 0; k < 512; ++k)
            samples[k] = buf.getSample (0, k);
        return samples;
    };

    // Render a decay tail (note-on then note-off, return RMS of tail). Used for damper.
    auto decayRms = [] (PluginProcessor& p, int note) {
        juce::AudioBuffer<float> buf (2, 512);
        double sum = 0.0;
        long frames = 0;
        const int offBlock = int (0.1 * 48000.0 / 512);
        const int totalBlocks = int (1.5 * 48000.0 / 512);
        for (int b = 0; b < totalBlocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
            if (b == offBlock)
                midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
            buf.clear();
            p.processBlock (buf, midi);
            if (b > offBlock)
            {
                for (int k = 0; k < 512; ++k)
                    sum += double (buf.getSample (0, k)) * buf.getSample (0, k);
                frames += 512;
            }
        }
        return frames > 0 ? std::sqrt (sum / frames) : 0.0;
    };

    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::instrument, float (modalIdx));
    setParam (plugin, tw::ids::humanize, 0.0f);
    REQUIRE (waitForInstrument (plugin, 512));

    // For each knob: verify the rebuild fires, and that the rendered output changes.
    // Hammer, dynamics, age, room, action: compare first-block samples (bit-for-bit diff).
    // Damper: compare decay tail RMS (damper only affects decay, not the attack).
    // Action: rebuild-only check (mechanical noise is too quiet vs. piano tone for a quick check).
    struct KnobCase { const char* id; float value; bool checkDecay; bool rebuildOnly; };
    const KnobCase knobs[] = {
        { tw::ids::modalHammer,    100.0f, false, false },
        { tw::ids::modalDynamics,   50.0f, false, false },
        { tw::ids::modalDamper,    100.0f, true,  false },
        { tw::ids::modalAge,        50.0f, false, false },
        { tw::ids::modalRoom,       50.0f, false, false },
        { tw::ids::modalAction,    100.0f, false, true  },
    };
    for (auto [id, value, checkDecay, rebuildOnly] : knobs)
    {
        REQUIRE (waitForInstrumentAlone (plugin, 512));

        const std::vector<float> baseline = rebuildOnly ? std::vector<float>{} : captureBlock (plugin, 60);
        const double baselineDecay = checkDecay ? decayRms (plugin, 60) : 0.0;
        if (!rebuildOnly && !checkDecay)
        {
            REQUIRE (!baseline.empty());
            // the first block may have only the latency-pad zeros; at least some samples must be non-zero
            const bool hasSignal = std::any_of (baseline.begin(), baseline.end(), [] (float s) { return s != 0.0f; });
            REQUIRE (hasSignal);
        }
        if (checkDecay)
            REQUIRE (baselineDecay > 1e-5);

        setParam (plugin, id, value);
        juce::Thread::sleep (50);
        CHECK_FALSE (plugin.instrumentReady()); // knob change must trigger a rebuild

        REQUIRE (waitForInstrumentAlone (plugin, 512));

        if (!rebuildOnly)
        {
            if (checkDecay)
            {
                const double changedDecay = decayRms (plugin, 60);
                INFO ("knob " << id << " = " << value << ": decay baseline=" << baselineDecay << " changed=" << changedDecay);
                CHECK (std::abs (changedDecay - baselineDecay) / (baselineDecay + 1e-9) > 0.005);
            }
            else
            {
                const std::vector<float> changed = captureBlock (plugin, 60);
                bool differs = false;
                for (size_t k = 0; k < baseline.size(); ++k)
                    if (baseline[k] != changed[k]) { differs = true; break; }
                INFO ("knob " << id << " = " << value << ": samples differ = " << differs);
                CHECK (differs);
            }
        }

        setParam (plugin, id, 0.0f);
    }
}

// the level of every instrument before the soft clip: volume -24 dB, peaks and RMS referred back to 0 dB (hidden: "[.levels]")
TEST_CASE ("Instrument levels before the soft clip", "[.levels]")
{
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
    setParam (plugin, tw::ids::volume, -24.0f);
    struct Play
    {
        const char* name;
        std::vector<int> notes;
        int velocity;
    };
    const std::vector<Play> plays { { "C4 v100", { 60 }, 100 }, { "C4 v127", { 60 }, 127 },
        { "chord4 v100", { 48, 55, 60, 64 }, 100 }, { "chord4 v127", { 48, 55, 60, 64 }, 127 },
        { "chord8 v127", { 36, 43, 48, 52, 55, 60, 64, 67 }, 127 } };
    for (int i = 0; i < instrumentCount(); ++i)
    {
        setParam (plugin, tw::ids::instrument, float (i));
        REQUIRE (waitForInstrument (plugin, 512));
        juce::String line = tw::instrumentId (i).paddedRight (' ', 16);
        for (const auto& play : plays)
        {
            juce::AudioBuffer<float> buffer (2, 512);
            for (int b = 0; b < int (0.5 * 48000.0 / 512); ++b) // the previous notes off and gone
            {
                juce::MidiBuffer off;
                if (b == 0)
                    off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
                plugin.processBlock (buffer, off);
            }
            double peak = 0.0, sum = 0.0, early = 0.0;
            constexpr int earlyBlocks = int (0.2 * 48000.0 / 512);
            for (int b = 0; b < int (1.0 * 48000.0 / 512); ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    for (const int note : play.notes)
                        midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) play.velocity), 0);
                buffer.clear();
                plugin.processBlock (buffer, midi);
                for (int ch = 0; ch < 2; ++ch)
                    for (int k = 0; k < 512; ++k)
                    {
                        const double x = buffer.getSample (ch, k);
                        peak = std::max (peak, std::abs (x));
                        sum += x * x;
                        early += b < earlyBlocks ? x * x : 0.0;
                    }
            }
            // peak / RMS over 1 s / RMS over the first 200 ms (the attack, where a decaying instrument is heard)
            const double peakDb = 20.0 * std::log10 (peak) + 24.0, rmsDb = 10.0 * std::log10 (sum / (2.0 * 48000.0)) + 24.0;
            const double earlyDb = 10.0 * std::log10 (early / (2.0 * earlyBlocks * 512.0)) + 24.0;
            line << "  " << play.name << " " << juce::String (peakDb, 1) << "/" << juce::String (rmsDb, 1) << "/"
                 << juce::String (earlyDb, 1);
        }
        WARN (line);
    }
}

// loud chords at volume 0 dB: the share of output samples inside the soft clip's range (|x| > 0.9), per instrument
static double clippedShare (PluginProcessor& plugin, const std::vector<int>& notes, int velocity)
{
    juce::AudioBuffer<float> buffer (2, 512);
    for (int b = 0; b < int (0.5 * 48000.0 / 512); ++b)
    {
        juce::MidiBuffer off;
        if (b == 0)
            off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        plugin.processBlock (buffer, off);
    }
    long clipped = 0, total = 0;
    for (int b = 0; b < int (1.0 * 48000.0 / 512); ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            for (const int note : notes)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) velocity), 0);
        buffer.clear();
        plugin.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int k = 0; k < 512; ++k, ++total)
                clipped += std::abs (buffer.getSample (ch, k)) > 0.9f ? 1 : 0;
    }
    return 100.0 * double (clipped) / double (total);
}

TEST_CASE ("Loud chords stay out of the soft clip", "[audio][levels]")
{
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::humanize, 0.0f); // measurements at the nominal velocity
    for (const char* id : { "wurli", "clavinet", "mark8", "salamander", "la_piano" })
    {
        REQUIRE (tw::instrumentIndex (id) >= 0);
        setParam (plugin, tw::ids::instrument, float (tw::instrumentIndex (id)));
        REQUIRE (waitForInstrument (plugin, 512));
        const double c4 = clippedShare (plugin, { 48, 55, 60, 64 }, 100), c8 = clippedShare (plugin, { 36, 43, 48, 52, 55, 60, 64, 67 }, 127);
        WARN (id << ": samples in the soft clip, chord4 v100 " << c4 << " %, chord8 v127 " << c8 << " %");
        CHECK (c4 < 0.01); // before the limiter and the level trims: up to 0.7 % (clavinet)
        CHECK (c8 < 0.5);  // before: 1.5-13.7 %
    }
}

// random combinations of every voicing control over its whole range, as a host's automation sets them: every instrument builds
// and plays finite (pluginval's editor automation crashed on Linux; then this test on Linux and Windows with mass +200 and
// gauge -50, a NaN reed position indexing the Wurlitzer pickup table)
TEST_CASE ("Random voicing combinations build and play", "[audio][voicing]")
{
    juce::Random random (20261107);
    PluginProcessor plugin; // the parameter ranges
    for (int i = 0; i < instrumentCount(); ++i)
        for (int round = 0; round < 24; ++round)
        {
            tw::VoiceConfig config;
            config.instrument = i;
            auto value = [&] (const char* id) {
                auto* p = dynamic_cast<juce::RangedAudioParameter*> (plugin.state().getParameter (id));
                const float extreme = random.nextBool() ? 0.0f : 1.0f;
                return p->convertFrom0to1 (round % 2 == 0 ? random.nextFloat() : extreme);
            };
            auto& v = config.voicing;
            v.hardness = value (tw::ids::hardness);
            v.decay = value (tw::ids::decay);
            v.unison = value (tw::ids::unison);
            v.stretch = value (tw::ids::stretch);
            v.hammerMass = value (tw::ids::hammerMass);
            v.strikePoint = value (tw::ids::strikePoint);
            v.gauge = value (tw::ids::gauge);
            v.pickupGap = value (tw::ids::pickupGap);
            v.pickupOffset = value (tw::ids::pickupOffset);
            v.tonebarDetune = value (tw::ids::tonebarDetune);
            v.damperRelease = value (tw::ids::damperRelease);
            INFO (tw::instrumentId (i) << " round " << round << ": hardness " << v.hardness << " mass " << v.hammerMass << " strike "
                                       << v.strikePoint << " gauge " << v.gauge << " gap " << v.pickupGap << " offset " << v.pickupOffset
                                       << " tonebar " << v.tonebarDetune << " damper " << v.damperRelease << " decay " << v.decay
                                       << " unison " << v.unison << " stretch " << v.stretch);
            tw::InstrumentVoice voice (config);
            voice.prepare (48000.0, 512);
            REQUIRE (!voice.silent());
            std::vector<float> l (512), r (512);
            double sum = 0.0;
            for (int b = 0; b < 40; ++b)
            {
                if (b == 0)
                    for (const int note : { 30, 45, 60, 72, 88 })
                        voice.noteOn (note, 127);
                if (b == 20)
                    voice.allNotesOff();
                voice.render (l.data(), r.data(), 512);
                for (const float x : l)
                    sum += double (x) * x;
            }
            CHECK (std::isfinite (sum));
            CHECK (!voice.failed());
        }
}

// CPU load per instrument (hidden: ./Tests "[.cpu]"): the share of real time the plugin needs at 48 kHz, 256 frames, effect
// chain and reverb on, for a held chord, a pedalled run and every key of the instrument with the pedal down, the last also
// with the polyphony limited to 16
TEST_CASE ("CPU load per instrument", "[.cpu]")
{
    constexpr double rate = 48000.0;
    constexpr int block = 256;
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (rate, block);
    plugin.prepareToPlay (rate, block);
    setParam (plugin, tw::ids::fxOn, 1.0f);
    setParam (plugin, tw::ids::reverbOn, 1.0f);
    juce::AudioBuffer<float> buffer (2, block);
    for (int i = 0; i < instrumentCount(); ++i)
    {
        setParam (plugin, tw::ids::instrument, float (i));
        REQUIRE (waitForInstrument (plugin, block));
        juce::String line = tw::instrumentId (i).paddedRight (' ', 16);
        struct Play
        {
            const char* name;
            int keys; // 0: every key
        };
        for (const auto& play : { Play { "8 keys", 8 }, Play { "24 keys", 24 }, Play { "all keys", 0 }, Play { "all keys, 16 voices", -16 } })
        {
            setParam (plugin, tw::ids::polyphony, float (play.keys < 0 ? tw::polyphonyChoices().indexOf ("16") : 0));
            REQUIRE (waitForInstrumentAlone (plugin, block));
            // silence first
            for (int b = 0; b < 40; ++b)
            {
                juce::MidiBuffer m;
                if (b == 0)
                    m.addEvent (juce::MidiMessage::allSoundOff (1), 0);
                plugin.processBlock (buffer, m);
            }
            juce::MidiBuffer on;
            on.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
            int n = 0;
            for (int note = 21; note <= 108; ++note)
                if (play.keys <= 0 || (note >= 36 && n < play.keys && (note - 36) % 2 == 0))
                {
                    on.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
                    ++n;
                }
            const int blocks = int (2.0 * rate / block);
            const auto t0 = juce::Time::getHighResolutionTicks();
            for (int b = 0; b < blocks; ++b)
            {
                plugin.processBlock (buffer, b == 0 ? on : *std::make_unique<juce::MidiBuffer>());
            }
            const double secs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
            line << "  " << play.name << " " << juce::String (100.0 * secs / (blocks * block / rate), 1) << " %";
            juce::MidiBuffer off;
            off.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
            off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            plugin.processBlock (buffer, off);
        }
        WARN (line);
    }
}

// the polyphony limit reaches every engine: 24 keys struck with the pedal down, at most the limit sounds once the stolen voices
// have faded (20-30 ms); without a limit all of them ring
TEST_CASE ("The polyphony limit holds for every engine", "[audio][polyphony]")
{
    for (const char* id : { "mark1", "wurli", "salamander", "concert-grand", "la_piano" })
        for (const int limit : { 0, 8 })
        {
            INFO (id << " limit " << limit);
            tw::VoiceConfig config;
            config.instrument = tw::instrumentIndex (id);
            REQUIRE (config.instrument >= 0);
            config.maxVoices = limit;
            tw::InstrumentVoice voice (config);
            voice.prepare (48000.0, 512);
            voice.controller (64, 127);
            int struck = 0;
            for (int note = 36; struck < 24; ++note)
                if (note >= voice.lowestKey() && note <= voice.highestKey())
                {
                    voice.noteOn (note, 100);
                    ++struck;
                }
            std::vector<float> l (512), r (512);
            for (int b = 0; b < int (0.3 * 48000.0 / 512); ++b)
                voice.render (l.data(), r.data(), 512);
            if (limit > 0)
                CHECK (voice.activeKeys() <= limit);
            else
                CHECK (voice.activeKeys() == 24);
        }
}

namespace
{
    // a voice of the modal piano with the sustain pedal down
    std::unique_ptr<tw::InstrumentVoice> pedalledModalVoice (int limit)
    {
        tw::VoiceConfig config;
        config.instrument = tw::instrumentIndex ("concert-grand");
        REQUIRE (config.instrument >= 0);
        config.maxVoices = limit;
        auto voice = std::make_unique<tw::InstrumentVoice> (config);
        voice->prepare (48000.0, 512);
        voice->controller (64, 127);
        return voice;
    }

    // renders the blocks and gives the RMS of both channels
    double renderRms (tw::InstrumentVoice& voice, int blocks)
    {
        std::vector<float> l (512), r (512);
        double sum = 0;
        for (int b = 0; b < blocks; ++b)
        {
            voice.render (l.data(), r.data(), 512);
            for (size_t i = 0; i < l.size(); ++i)
                sum += double (l[i]) * l[i] + double (r[i]) * r[i];
        }
        return std::sqrt (sum / (2.0 * 512.0 * blocks));
    }
}

// keys that were let go and ring on the pedal count too, and the one that gives up falls silent although the pedal is down
TEST_CASE ("The modal piano's voice limit holds for keys ringing on the pedal", "[audio][polyphony][modal]")
{
    auto voice = pedalledModalVoice (8);
    for (int k = 0; k < 24; ++k)
    {
        voice->noteOn (36 + 2 * k, 100);
        renderRms (*voice, 5);
        voice->noteOff (36 + 2 * k);
        renderRms (*voice, 5); // about 107 ms since the strike: the fade-out of 25 ms is over
        INFO ("key " << k);
        CHECK (voice->activeKeys() == std::min (k + 1, 8));
    }

    // a bass note, then a very soft high one: with a limit of one key the bass fades out. Held without the pedal hardly
    // anything is left of it; on the pedal the other strings, all undamped, keep the resonance they took up from it.
    for (const bool pedal : { false, true })
    {
        double rms[2] {};
        for (const int limit : { 0, 1 })
        {
            auto v = pedalledModalVoice (limit);
            if (!pedal)
                v->controller (64, 0);
            v->noteOn (36, 110);
            renderRms (*v, 40);
            if (pedal)
                v->noteOff (36);
            v->noteOn (96, 1);
            renderRms (*v, 30);
            rms[limit] = renderRms (*v, 20);
            CHECK (v->activeKeys() == (limit == 0 ? 2 : 1));
        }
        INFO ("pedal " << pedal << ": without a limit " << rms[0] << ", with a limit of one key " << rms[1]);
        CHECK (rms[1] < (pedal ? 0.5 : 0.1) * rms[0]);
    }
}

// some sequencers and merged tracks send a second note-on without a note-off: the key is struck again and stays one key
TEST_CASE ("The modal piano strikes a held key again", "[audio][polyphony][modal]")
{
    for (const int limit : { 0, 8 })
    {
        INFO ("limit " << limit);
        auto voice = pedalledModalVoice (limit);
        voice->noteOn (60, 100);
        renderRms (*voice, 190); // two seconds
        const double before = renderRms (*voice, 10);
        voice->noteOn (60, 100);
        const double after = renderRms (*voice, 10);
        CHECK (after > 1.5 * before);
        for (int k = 0; k < 300; ++k)
        {
            voice->noteOn (60, 100);
            if (k % 10 == 0)
                renderRms (*voice, 1);
        }
        renderRms (*voice, 10);
        CHECK (voice->activeKeys() == 1);
        CHECK_FALSE (voice->failed());
    }
}

// strikes, steals, the pedals and All Notes Off run on the audio thread
TEST_CASE ("The modal piano allocates nothing while it plays", "[audio][modal][realtime]")
{
    auto voice = pedalledModalVoice (16);
    std::vector<float> l (512), r (512);
    const auto play = [&]
    {
        for (int k = 0; k < 88; ++k)
        {
            voice->noteOn (21 + k, 110);
            if (k % 4 == 0)
                voice->render (l.data(), r.data(), 512);
            voice->noteOff (21 + k);
        }
        voice->controller (66, 127);
        voice->controller (64, 60);
        voice->render (l.data(), r.data(), 512);
        voice->controller (66, 0);
        voice->controller (64, 127);
    };
    test::AllocationCounter counter;
    play();
    voice->allNotesOff();
    voice->render (l.data(), r.data(), 512);
    play();
    const int allocations = counter.count();
    CHECK (allocations == 0);
}

namespace
{
    // the loudness of the first half second of each key at velocity 100 [dB], K-weighted (ITU-R BS.1770)
    std::vector<double> keyLevels (const char* id, int first, int last)
    {
        struct Biquad
        {
            double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            double operator() (double x)
            {
                const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1;
                x1 = x;
                y2 = y1;
                y1 = y;
                return y;
            }
        };
        tw::VoiceConfig config;
        config.instrument = tw::instrumentIndex (id);
        REQUIRE (config.instrument >= 0);
        tw::InstrumentVoice voice (config);
        voice.prepare (48000.0, 512);

        std::vector<double> level;
        std::vector<float> l (512), r (512);
        for (int note = first; note <= last; ++note)
        {
            voice.allNotesOff();
            voice.noteOn (note, 100);
            double energy = 0;
            Biquad shelf[2], highpass[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                shelf[ch] = { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 };
                highpass[ch] = { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };
            }
            for (int b = 0; b < 47; ++b)
            {
                voice.render (l.data(), r.data(), 512);
                for (size_t i = 0; i < l.size(); ++i)
                {
                    const double yl = highpass[0](shelf[0](double (l[i]))), yr = highpass[1](shelf[1](double (r[i])));
                    energy += yl * yl + yr * yr;
                }
            }
            level.push_back (10.0 * std::log10 (energy + 1e-15));
        }
        return level;
    }

    // each key against the median of the six keys on each side [dB]
    std::vector<double> keyDeviations (const std::vector<double>& level)
    {
        std::vector<double> deviations;
        const int keys = int (level.size());
        for (int k = 0; k < keys; ++k)
        {
            std::vector<double> around;
            for (int j = std::max (0, k - 6); j <= std::min (keys - 1, k + 6); ++j)
                if (j != k)
                    around.push_back (level[size_t (j)]);
            std::sort (around.begin(), around.end());
            deviations.push_back (level[size_t (k)] - around[around.size() / 2]);
        }
        return deviations;
    }

    void checkKeysAreEven (const char* id, int first, int last, double worst, double rmsLimit)
    {
        const auto deviations = keyDeviations (keyLevels (id, first, last));
        double sum = 0;
        for (size_t k = 0; k < deviations.size(); ++k)
        {
            INFO ("note " << first + int (k) << ": " << deviations[k] << " dB against its neighbours");
            CHECK (std::abs (deviations[k]) < worst);
            sum += deviations[k] * deviations[k];
        }
        const double rms = std::sqrt (sum / double (deviations.size()));
        INFO ("rms " << rms << " dB");
        CHECK (rms < rmsLimit);
    }
}

// no key stands out of its neighbours (engine/modal/src/piano/KeyLevels.h). Without the correction: rms 3 dB, the worst key 8 dB.
TEST_CASE ("The modal piano's keys are even", "[audio][modal]")
{
    checkKeysAreEven ("concert-grand", 24, 99, 4.0, 1.2); // C1 to D sharp 7: above, a key's level depends on the quality
}

TEST_CASE ("The polyphony choices map to voice limits", "[parameters][polyphony]")
{
    CHECK (tw::polyphonyVoices (0) == 0);
    CHECK (tw::polyphonyVoices (tw::polyphonyChoices().indexOf ("16")) == 16);
    CHECK (tw::polyphonyVoices (tw::polyphonyChoices().size() - 1) == 8);
    PluginProcessor plugin;
    CHECK (plugin.state().getRawParameterValue (tw::ids::polyphony)->load() < 0.5f); // default: every key
}

TEST_CASE ("The velocity curve bends the middle and keeps the ends", "[velocity]")
{
    for (int v = 0; v <= 127; ++v)
        CHECK (tw::velocityCurve (v, 0.0) == v);
    for (const double amount : { -1.0, -0.5, 0.3, 1.0 })
    {
        CHECK (tw::velocityCurve (0, amount) == 0); // a note-off stays one
        CHECK (tw::velocityCurve (127, amount) == 127);
        CHECK (tw::velocityCurve (1, amount) >= 1);
        for (int v = 2; v <= 127; ++v)
            CHECK (tw::velocityCurve (v, amount) >= tw::velocityCurve (v - 1, amount));
    }
    CHECK (tw::velocityCurve (64, 1.0) == 90);
    CHECK (tw::velocityCurve (64, -1.0) == 32);
}

TEST_CASE ("The velocity curve changes how loud a touch plays and presets store it", "[velocity][presets]")
{
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::humanize, 0.0f);
    REQUIRE (waitForInstrument (plugin, 512));
    auto strike = [&] {
        juce::AudioBuffer<float> buffer (2, 512);
        double sum = 0.0;
        for (int b = 0; b < 140; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 50), 0);
            if (b == 40)
                midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            buffer.clear();
            plugin.processBlock (buffer, midi);
            if (b < 40)
                for (int k = 0; k < 512; ++k)
                    sum += double (buffer.getSample (0, k)) * buffer.getSample (0, k);
        }
        return std::sqrt (sum / (40 * 512.0));
    };
    const double linear = strike();
    setParam (plugin, tw::ids::velocityCurve, 100.0f);
    const double light = strike();
    setParam (plugin, tw::ids::velocityCurve, -100.0f);
    const double heavy = strike();
    WARN ("velocity 50: +100 % " << juce::String (20.0 * std::log10 (light / linear), 1) << " dB, -100 % "
                                 << juce::String (20.0 * std::log10 (heavy / linear), 1) << " dB");
    CHECK (light > 1.2 * linear);
    CHECK (heavy < 0.8 * linear);

    // a preset stores it like every parameter; one without it sets the default
    auto& presets = plugin.presets();
    presets.setFolder (juce::File::createTempFile ("tonewerk-presets"));
    setParam (plugin, tw::ids::velocityCurve, 40.0f);
    setParam (plugin, tw::ids::transpose, -12.0f);
    setParam (plugin, tw::ids::tune, -31.8f);
    REQUIRE (presets.save ("Curve"));
    REQUIRE (presets.loadFactory (0));
    CHECK (std::abs (plugin.state().getRawParameterValue (tw::ids::velocityCurve)->load()) < 0.01f);
    CHECK (std::abs (plugin.state().getRawParameterValue (tw::ids::transpose)->load()) < 0.01f);
    REQUIRE (presets.loadUser ("Curve"));
    CHECK (std::abs (plugin.state().getRawParameterValue (tw::ids::velocityCurve)->load() - 40.0f) < 0.01f);
    CHECK (std::abs (plugin.state().getRawParameterValue (tw::ids::transpose)->load() + 12.0f) < 0.01f);
    CHECK (std::abs (plugin.state().getRawParameterValue (tw::ids::tune)->load() + 31.8f) < 0.01f);
}

namespace
{
// strikes a key, holds it for 0.6 s and returns the frequency of the tone: the lag of the autocorrelation peak near `expected`
double pitchOf (PluginProcessor& p, int note, double expected)
{
    std::vector<float> x;
    juce::AudioBuffer<float> buffer (2, 512);
    for (int b = 0; b < 160; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 90), 0);
        if (b == 56)
            midi.addEvent (juce::MidiMessage::noteOff (1, note), 0);
        buffer.clear();
        p.processBlock (buffer, midi);
        if (b >= 10 && b < 56) // after the attack
            x.insert (x.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + 512);
    }
    auto corr = [&] (int lag) {
        double sum = 0.0;
        for (size_t i = 0; i + size_t (lag) < x.size(); ++i)
            sum += double (x[i]) * x[i + size_t (lag)];
        return sum / double (x.size() - size_t (lag));
    };
    const int lo = int (48000.0 / (expected * 1.12)), hi = int (48000.0 / (expected / 1.12)) + 1;
    int best = lo;
    for (int lag = lo; lag <= hi; ++lag)
        if (corr (lag) > corr (best))
            best = lag;
    const double a = corr (best - 1), b = corr (best), c = corr (best + 1);
    const double peak = double (best) + 0.5 * (a - c) / (a - 2.0 * b + c);
    return 48000.0 / peak;
}
} // namespace

TEST_CASE ("Transpose shifts the keys and Tune the pitch", "[audio][tuning]")
{
    for (const int i : { 0, instrumentCount() - 1 }) // a physical model (resampled anyway) and a hybrid voice (at the host rate)
    {
        PluginProcessor plugin;
        plugin.setRateAndBufferSizeDetails (48000.0, 512);
        plugin.prepareToPlay (48000.0, 512);
        setParam (plugin, tw::ids::humanize, 0.0f);
        setParam (plugin, tw::ids::instrument, float (i));
        REQUIRE (waitForInstrumentAlone (plugin, 512));
        const auto keys = plugin.instrumentKeys();

        const double a4 = pitchOf (plugin, 69, 440.0);
        CHECK (std::abs (1200.0 * std::log2 (a4 / 440.0)) < 15.0);

        // an octave up: the A below plays the same pitch, and the playable keys move down with it
        setParam (plugin, tw::ids::transpose, 12.0f);
        const double shifted = pitchOf (plugin, 57, 440.0);
        CHECK (std::abs (1200.0 * std::log2 (shifted / a4)) < 3.0);
        CHECK (plugin.instrumentKeys().first == juce::jmax (0, keys.first - 12));
        CHECK (plugin.instrumentKeys().second == keys.second - 12);
        setParam (plugin, tw::ids::transpose, 0.0f);

        for (const float cents : { 50.0f, -100.0f })
        {
            setParam (plugin, tw::ids::tune, cents);
            REQUIRE (waitForInstrumentAlone (plugin, 512));
            const double tuned = pitchOf (plugin, 69, 440.0);
            WARN (tw::instrumentId (i) << " tune " << cents << " ct: " << juce::String (1200.0 * std::log2 (tuned / a4), 1) << " ct");
            CHECK (std::abs (1200.0 * std::log2 (tuned / a4) - double (cents)) < 3.0);
        }
    }
}

TEST_CASE ("A key releases the note it struck when the transposition changes meanwhile", "[audio][tuning]")
{
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    REQUIRE (waitForInstrument (plugin, 512));
    auto run = [&] (juce::MidiBuffer midi, int blocks) {
        juce::AudioBuffer<float> buffer (2, 512);
        double sum = 0.0;
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            plugin.processBlock (buffer, midi);
            midi.clear();
            if (b >= blocks - 10)
                for (int k = 0; k < 512; ++k)
                    sum += double (buffer.getSample (0, k)) * buffer.getSample (0, k);
        }
        return std::sqrt (sum / 5120.0);
    };
    juce::MidiBuffer on, off;
    on.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
    const double sounding = run (on, 30);
    REQUIRE (sounding > 1e-4);
    setParam (plugin, tw::ids::transpose, 5.0f);
    const double released = run (off, 280); // 3 s: the damper has it
    CHECK (released < 0.01 * sounding);
}

TEST_CASE ("The plugin reports one latency and every voice has it", "[audio][latency]")
{
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
    {
        const int latency = tw::InstrumentVoice::latencyFor (rate);
        CHECK (latency >= tw::Resampler::kHalfTaps);
        CHECK (1000.0 * latency / rate < 0.65); // about 0.58 ms at every rate

        PluginProcessor plugin;
        plugin.setRateAndBufferSizeDetails (rate, 512);
        plugin.prepareToPlay (rate, 512);
        CHECK (plugin.getLatencySamples() == latency);

        // own delay + padding = the reported latency, for every instrument and the tuning extremes
        for (int i = 0; i < instrumentCount(); ++i)
            for (const float cents : { -100.0f, 0.0f, 100.0f })
            {
                tw::VoiceConfig config;
                config.instrument = i;
                config.tuneCents = cents;
                tw::InstrumentVoice voice (config);
                voice.prepare (rate, 512, latency);
                INFO (tw::instrumentId (i) << " at " << rate << " Hz, " << cents << " ct: own " << voice.ownLatency() << ", padding "
                                           << voice.padding());
                CHECK (voice.ownLatency() <= double (latency));
                CHECK (std::abs (voice.ownLatency() + voice.padding() - latency) <= 0.5);
            }
    }

    // the padding is a plain delay: a hybrid voice (it repeats a strike bit for bit) with and without it
    // Find the last hybrid instrument
    tw::VoiceConfig config;
    {
        int hybridIdx = -1;
        for (int i = 0; i < instrumentCount(); ++i)
            if (tw::instrument (i).family == tw::engines::Family::Hybrid)
                hybridIdx = i;
        REQUIRE (hybridIdx >= 0);
        config.instrument = hybridIdx;
    }
    tw::InstrumentVoice plain (config), padded (config);
    plain.prepare (48000.0, 512);
    padded.prepare (48000.0, 512, 28);
    REQUIRE (padded.padding() == 28);
    std::vector<float> a (512), b (512), r (512), before;
    plain.noteOn (60, 100);
    padded.noteOn (60, 100);
    double difference = 0.0, level = 0.0;
    for (int block = 0; block < 20; ++block)
    {
        plain.render (a.data(), r.data(), 512);
        padded.render (b.data(), r.data(), 512);
        before.insert (before.end(), a.begin(), a.end());
        for (size_t k = 0; k < 512; ++k)
        {
            const size_t at = size_t (block) * 512 + k;
            const float expected = at >= 28 ? before[at - 28] : 0.0f;
            difference = std::max (difference, double (std::abs (b[k] - expected)));
            level = std::max (level, double (std::abs (expected)));
        }
    }
    CHECK (level > 1e-3);
    CHECK (difference < 1e-6);
}

TEST_CASE ("The effect chain works on a mono output", "[audio][fx][mono]")
{
    PluginProcessor plugin;
    juce::AudioProcessor::BusesLayout layout;
    layout.outputBuses.add (juce::AudioChannelSet::mono());
    REQUIRE (plugin.setBusesLayout (layout));
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    setParam (plugin, tw::ids::humanize, 0.0f);
    REQUIRE (waitForInstrument (plugin, 512));

    // one held note: the RMS of 1.2 s and how much the level of 20 ms windows moves (standard deviation / mean)
    auto play = [&] {
        juce::AudioBuffer<float> buffer (1, 512);
        std::vector<double> windows;
        double sum = 0.0, window = 0.0;
        int inWindow = 0;
        for (int b = 0; b < 300; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 55, (juce::uint8) 100), 0);
            if (b == 112)
                midi.addEvent (juce::MidiMessage::noteOff (1, 55), 0);
            buffer.clear();
            plugin.processBlock (buffer, midi);
            if (b >= 20 && b < 112)
                for (int k = 0; k < 512; ++k)
                {
                    const double x = buffer.getSample (0, k);
                    REQUIRE (std::isfinite (x));
                    sum += x * x;
                    window += x * x;
                    if (++inWindow == 960)
                    {
                        windows.push_back (std::sqrt (window / 960.0));
                        window = 0.0;
                        inWindow = 0;
                    }
                }
        }
        double mean = 0.0, var = 0.0;
        for (const double w : windows)
            mean += w / double (windows.size());
        for (const double w : windows)
            var += (w - mean) * (w - mean) / double (windows.size());
        return std::pair { std::sqrt (sum / (92 * 512.0)), std::sqrt (var) / mean };
    };
    const auto dry = play();
    setParam (plugin, tw::ids::fxOn, 1.0f);
    setParam (plugin, tw::ids::fxDrive, 100.0f);
    setParam (plugin, tw::ids::panOn, 0.0f);
    const auto wet = play();
    CHECK (std::abs (wet.first - dry.first) > 1e-4);
    CHECK (wet.first < 1.0);

    // the Vari-Pan moves the sound between two channels: what is left of it in their sum
    setParam (plugin, tw::ids::panOn, 1.0f);
    setParam (plugin, tw::ids::panDepth, 100.0f);
    setParam (plugin, tw::ids::panRate, 5.0f);
    const auto panned = play();
    WARN ("mono: level movement dry " << juce::String (dry.second, 3) << ", effects " << juce::String (wet.second, 3)
                                       << ", with the Vari-Pan " << juce::String (panned.second, 3) << "; level with / without the pan "
                                       << juce::String (20.0 * std::log10 (panned.first / wet.first), 1) << " dB");
    CHECK (panned.first < 1.0);
}

TEST_CASE ("Every control explains itself in its tooltip", "[parameters][editor]")
{
    for (const auto family : { tw::engines::Family::Tines, tw::engines::Family::Reeds, tw::engines::Family::Hybrid, tw::engines::Family::LA })
        for (const auto& id : tw::allParameterIds())
        {
            INFO (id);
            const auto help = tw::parameterHelp (id, family);
            CHECK (help.length() > 15);
            CHECK (help.endsWithChar ('.'));
        }
    CHECK (tw::parameterHelp ("no_such_parameter", tw::engines::Family::Tines).isEmpty());

    // the editor shows it: name, explanation and the learned CC
    PluginProcessor plugin;
    plugin.midiLearn().assign (21, tw::ids::reverbMix); // before the editor: it hears later changes on the message loop
    auto* editor = plugin.createEditorAndMakeActive();
    {
        int explained = 0;
        bool sawCc = false;
        std::function<void (juce::Component&)> visit = [&] (juce::Component& c) {
            if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c))
            {
                const auto tip = t->getTooltip();
                explained += tip.contains (": ") ? 1 : 0;
                sawCc = sawCc || (tip.startsWith ("Reverb Mix: ") && tip.endsWith ("(CC 21)"));
            }
            for (auto* child : c.getChildren())
                visit (*child);
        };
        visit (*editor);
        CHECK (explained >= tw::allParameterIds().size());
        CHECK (sawCc);
    }
    plugin.editorBeingDeleted (editor);
    delete editor;
}

// the level of every factory preset (hidden: ./Tests "[.presetlevels]"): a four-note chord at velocity 100 and at 127, the
// output peak and the most the limiter took away
TEST_CASE ("Factory preset levels", "[.presetlevels]")
{
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);
    const auto names = plugin.presets().factoryNames();
    for (int i = 0; i < names.size(); ++i)
    {
        juce::String line = names[i].paddedRight (' ', 26);
        for (const int velocity : { 100, 127 })
        {
            REQUIRE (plugin.presets().loadFactory (i));
            setParam (plugin, tw::ids::humanize, 0.0f);
            REQUIRE (waitForInstrumentAlone (plugin, 512));
            juce::AudioBuffer<float> buffer (2, 512);
            for (int b = 0; b < 100; ++b) // the tail of the chord before
            {
                juce::MidiBuffer none;
                plugin.processBlock (buffer, none);
            }
            plugin.takeOutputLevel();
            double sum = 0.0;
            for (int b = 0; b < 190; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    for (const int note : { 48, 55, 60, 64 })
                        midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) velocity), 0);
                if (b == 140)
                    midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
                buffer.clear();
                plugin.processBlock (buffer, midi);
                if (b < 140)
                    sum += double (buffer.getRMSLevel (0, 0, 512)) * buffer.getRMSLevel (0, 0, 512);
            }
            const auto level = plugin.takeOutputLevel();
            line << "  v" << velocity << ": rms " << juce::String (10.0 * std::log10 (sum / 140.0 + 1e-12), 1) << " dB, peak "
                 << juce::String (juce::Decibels::gainToDecibels (std::max (level.left, level.right)), 1) << " dB, limiter "
                 << juce::String (juce::Decibels::gainToDecibels (level.limiterGain), 1) << " dB";
        }
        WARN (line);
    }
}

// A hybrid voice plays a sampled attack before its computed modes take over (0.25 s after the strike): a voicing change
// in that time must let the note ring out all the same (the engine counts a key as sounding from its strike)
TEST_CASE ("A note struck just before a voicing change rings out", "[audio][voicing]")
{
    for (const int i : { 0, tw::instrumentIndex ("clavinet"), instrumentCount() - 1 })
    {
        PluginProcessor plugin;
        plugin.setRateAndBufferSizeDetails (48000.0, 512);
        plugin.prepareToPlay (48000.0, 512);
        setParam (plugin, tw::ids::instrument, float (i));
        REQUIRE (waitForInstrument (plugin, 512));

        // one strike, then hardly any audio while the loader builds the voice with the new voicing (it works by the clock,
        // not by the audio): the voices change at most 0.2 s of audio after the strike
        setParam (plugin, tw::ids::hardness, 50.0f);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer strike;
        strike.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
        plugin.processBlock (buffer, strike);
        for (int b = 0; b < 18 && !plugin.instrumentReady(); ++b)
        {
            juce::Thread::sleep (b == 0 ? 600 : 250);
            juce::MidiBuffer none;
            plugin.processBlock (buffer, none);
        }
        REQUIRE (plugin.instrumentReady());
        INFO (tw::instrumentId (i));
        CHECK (plugin.ringingOut());

        // the key stays down: 0.3 s later the note still sounds in the old voice
        double sum = 0.0;
        for (int b = 0; b < 28; ++b)
        {
            juce::MidiBuffer none;
            buffer.clear();
            plugin.processBlock (buffer, none);
            if (b >= 19)
                sum += double (buffer.getRMSLevel (0, 0, 512)) * buffer.getRMSLevel (0, 0, 512);
        }
        CHECK (plugin.ringingOut());
        CHECK (std::sqrt (sum / 9.0) > 1e-4);
    }
}

TEST_CASE ("The editor draws its text in Inter", "[editor]")
{
    tw::LookAndFeel lnf;
    const auto name = [&lnf] (juce::FontOptions options) { return lnf.getTypefaceForFont (juce::Font (options))->getName(); };
    const auto style = [&lnf] (juce::FontOptions options) { return lnf.getTypefaceForFont (juce::Font (options))->getStyle(); };
    CHECK (name (juce::FontOptions (12.0f)) == "Inter");
    CHECK (style (juce::FontOptions (12.0f)) == "Regular");
    CHECK (style (juce::FontOptions (12.0f).withStyle ("Medium")) == "Medium");
    CHECK (style (juce::FontOptions (12.0f, juce::Font::bold)) == "SemiBold");
}

TEST_CASE ("The editor fits any window and leaves the host its keys", "[editor]")
{
    PluginProcessor plugin;
    plugin.midiLearn().assign (30, tw::ids::instrument);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditorAndMakeActive());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    std::function<void (juce::Component&, std::function<void (juce::Component&)>)> visit = [&] (juce::Component& c, auto f) {
        f (c);
        for (auto* child : c.getChildren())
            visit (*child, f);
    };

    // a host that ignores the proportions: the keyboard stays inside the window
    editor->getConstrainer()->setFixedAspectRatio (0.0);
    editor->setResizeLimits (100, 100, 4000, 4000);
    editor->setSize (1320, 800);
    juce::MidiKeyboardComponent* keyboard = nullptr;
    visit (*editor, [&] (juce::Component& c) {
        if (auto* k = dynamic_cast<juce::MidiKeyboardComponent*> (&c))
            keyboard = k;
    });
    REQUIRE (keyboard != nullptr);
    CHECK (editor->getLocalBounds().contains (editor->getLocalArea (keyboard, keyboard->getLocalBounds())));

    // the instrument's learned CC in the browser's tooltip
    bool sawInstrumentCc = false;
    visit (*editor, [&] (juce::Component& c) {
        if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (&c))
            sawInstrumentCc = sawInstrumentCc || (t->getTooltip().startsWith ("Instrument") && t->getTooltip().endsWith ("(CC 30)"));
    });
    CHECK (sawInstrumentCc);

    // no keyboard focus while no effect's details are open
    CHECK (!editor->getWantsKeyboardFocus());

    // the chain off: an effect's switch is locked, yet enabled, so a right click still reaches its MIDI learn menu
    setParam (plugin, tw::ids::fxOn, 0.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300); // the modules' timers
    int locked = 0;
    visit (*editor, [&] (juce::Component& c) {
        if (auto* b = dynamic_cast<tw::Learnable<juce::ToggleButton>*> (&c); b != nullptr && b->parameterId() == tw::ids::chorusOn)
        {
            CHECK (b->isEnabled());
            locked += b->getProperties()[tw::LookAndFeel::locked] ? 1 : 0;
        }
    });
    CHECK (locked == 2); // the module's switch and the details' switch

    // the instrument browser: the arrow keys choose, a screen reader reads the instrument's name
    juce::Component* browser = nullptr;
    visit (*editor, [&] (juce::Component& c) {
        if (c.getTitle() == "Instrument")
            browser = &c;
    });
    REQUIRE (browser != nullptr);
    CHECK (!browser->getMouseClickGrabsKeyboardFocus());
    const int before = int (std::lround (plugin.state().getRawParameterValue (tw::ids::instrument)->load()));
    CHECK (browser->keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
    const int after = int (std::lround (plugin.state().getRawParameterValue (tw::ids::instrument)->load()));
    CHECK (after != before);
    const auto handler = browser->createAccessibilityHandler(); // the editor is not on screen: made here
    REQUIRE (handler != nullptr);
    REQUIRE (handler->getValueInterface() != nullptr);
    CHECK (handler->getValueInterface()->getCurrentValueAsString() == juce::String (tw::instrument (after).name));
    plugin.editorBeingDeleted (editor.get());
}

TEST_CASE ("The demo player forwards program changes and sustain pedal to the plugin", "[audio][demo]")
{
    // ToneWerk-Demo.mid has 14 program changes and 39 sustain pedal events.
    // Start the demo, process one second of audio, and verify those event types appear in processBlock's MIDI buffer.
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);

    plugin.midiPlayer().play();

    bool sawProgramChange = false, sawSustainOn = false, sawSustainOff = false;
    juce::AudioBuffer<float> buf (2, 512);
    const int blocks = int (48000.0 * 30.0 / 512); // up to 30 seconds of the demo
    for (int b = 0; b < blocks && !(sawProgramChange && sawSustainOn && sawSustainOff); ++b)
    {
        juce::MidiBuffer midi;
        buf.clear();
        plugin.processBlock (buf, midi);
        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            if (msg.isProgramChange())
                sawProgramChange = true;
            if (msg.isController() && msg.getControllerNumber() == 64 && msg.getControllerValue() >= 64)
                sawSustainOn = true;
            if (msg.isController() && msg.getControllerNumber() == 64 && msg.getControllerValue() == 0)
                sawSustainOff = true;
        }
    }

    CHECK (sawProgramChange);
    CHECK (sawSustainOn);
    CHECK (sawSustainOff);
}

TEST_CASE ("The demo player releases the pedal when stopped while it is down", "[audio][demo]")
{
    // ToneWerk-Demo.mid has sustain pedal events. If the player is stopped while the pedal is down,
    // allNotesOff must send CC64=0 so notes do not keep ringing.
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (48000.0, 512);
    plugin.prepareToPlay (48000.0, 512);

    plugin.midiPlayer().play();

    // advance until we see a sustain-on event, then stop immediately
    juce::AudioBuffer<float> buf (2, 512);
    bool stoppedAfterPedalDown = false;
    const int blocks = int (48000.0 * 30.0 / 512);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        buf.clear();
        plugin.processBlock (buf, midi);

        bool pedalOn = false;
        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            if (msg.isController() && msg.getControllerNumber() == 64 && msg.getControllerValue() >= 64)
                pedalOn = true;
        }

        if (pedalOn && !stoppedAfterPedalDown)
        {
            plugin.midiPlayer().stop();
            stoppedAfterPedalDown = true;
            continue; // process one more block to receive the pedal release
        }

        if (stoppedAfterPedalDown)
        {
            bool sawPedalRelease = false;
            for (const auto meta : midi)
            {
                const auto msg = meta.getMessage();
                if (msg.isController() && msg.getControllerNumber() == 64 && msg.getControllerValue() == 0)
                    sawPedalRelease = true;
            }
            CHECK (sawPedalRelease);
            break;
        }
    }
    CHECK (stoppedAfterPedalDown); // sanity: we did find a pedal-down block
}

TEST_CASE ("The demo player starts again at the end of the song", "[demo]")
{
    MidiPlayer player;
    player.play();
    player.seek (0.999f);
    juce::MidiBuffer midi;
    int blocks = 0;
    float progress = 0.99f;
    // to the block in which the song starts again: only the events of its first milliseconds, not the whole song at once
    while (progress >= 0.5f && ++blocks < 1000)
    {
        midi.clear();
        player.fillMidiBuffer (midi, 512, 48000.0);
        progress = player.getProgress();
    }
    REQUIRE (blocks < 1000);
    auto count = [&midi] {
        int notes = 0, programs = 0;
        for (const auto meta : midi)
        {
            notes += meta.getMessage().isNoteOn() ? 1 : 0;
            programs += meta.getMessage().isProgramChange() ? 1 : 0;
        }
        return std::pair { notes, programs };
    };
    CHECK (count().first < 10);
    CHECK (count().second <= 1);

    // and it plays on: notes within the next ten seconds
    int notes = 0;
    for (int b = 0; b < int (10.0 * 48000.0 / 512); ++b)
    {
        midi.clear();
        player.fillMidiBuffer (midi, 512, 48000.0);
        notes += count().first;
    }
    CHECK (notes > 0);
}

TEST_CASE ("The demo player takes the instrument along when it seeks", "[demo]")
{
    MidiPlayer player;
    juce::MidiBuffer midi;
    midi.ensureSize (2048);
    auto program = [&] {
        midi.clear();
        {
            test::AllocationCounter counter;
            player.fillMidiBuffer (midi, 512, 48000.0);
            CHECK (counter.count() == 0);
        }
        int last = -1;
        for (const auto meta : midi)
            if (meta.getMessage().isProgramChange())
                last = meta.getMessage().getProgramChangeNumber();
        return last;
    };
    // the stopped player leaves the preset alone, until it plays
    player.seek (0.73f); // the fifteenth of the twenty sections
    CHECK (program() == -1);
    player.play();
    const int grand = program();
    REQUIRE (grand >= 0);
    PluginProcessor plugin;
    CHECK (plugin.presets().factoryNames()[grand] == "Concert Grand");
    CHECK (program() == -1); // once

    // stopped and started again: the preset may have been changed meanwhile
    player.stop();
    CHECK (program() == -1);
    player.play();
    CHECK (program() == grand);
}

TEST_CASE ("The CPU overload flag is set when a block exceeds its budget", "[audio][cpu]")
{
    // A block of 1 sample at 1 MHz gives a budget of 1 µs — shorter than any real processBlock call.
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (1'000'000.0, 1);
    plugin.prepareToPlay (1'000'000.0, 1);
    REQUIRE (waitForInstrument (plugin, 1));

    juce::AudioBuffer<float> buf (2, 1);
    juce::MidiBuffer midi;
    buf.clear();
    plugin.processBlock (buf, midi);

    const auto level = plugin.takeOutputLevel();
    CHECK (level.cpuOverload);
}

TEST_CASE ("Zero-sample blocks do not trigger the CPU overload flag", "[audio][cpu]")
{
    // Some hosts send 0-sample blocks to deliver parameter changes; the budget would be 0
    // and any elapsed time would appear as an overrun — the check must be skipped entirely.
    PluginProcessor plugin;
    plugin.setRateAndBufferSizeDetails (44100.0, 512);
    plugin.prepareToPlay (44100.0, 512);
    REQUIRE (waitForInstrument (plugin, 512));
    plugin.takeOutputLevel(); // on a busy machine one of the blocks above may have overrun

    juce::AudioBuffer<float> buf (2, 0);
    juce::MidiBuffer midi;
    plugin.processBlock (buf, midi);

    const auto level = plugin.takeOutputLevel();
    CHECK (!level.cpuOverload);
}

TEST_CASE ("An offline render does not trigger the CPU overload flag", "[audio][cpu]")
{
    // a bounce may take longer than real time without anything being wrong
    PluginProcessor plugin;
    plugin.setNonRealtime (true);
    plugin.setRateAndBufferSizeDetails (1'000'000.0, 1);
    plugin.prepareToPlay (1'000'000.0, 1);
    REQUIRE (waitForInstrument (plugin, 1));
    CHECK (!plugin.takeOutputLevel().cpuOverload);
}

namespace
{
    std::unique_ptr<tw::InstrumentVoice> laVoice (int limit = 0, const tw::engines::Voicing& voicing = {})
    {
        tw::VoiceConfig config;
        config.instrument = tw::instrumentIndex ("la_piano");
        REQUIRE (config.instrument >= 0);
        config.maxVoices = limit;
        config.voicing = voicing;
        auto voice = std::make_unique<tw::InstrumentVoice> (config);
        voice->prepare (48000.0, 512);
        return voice;
    }
    constexpr int kTwoSeconds = 188; // blocks of 512 frames at 48 kHz
}

TEST_CASE ("Every key of the LA piano sounds and ends", "[audio][la]")
{
    auto voice = laVoice();
    CHECK (voice->lowestKey() == 21);
    CHECK (voice->highestKey() == 108);
    voice->noteOn (20, 100);
    voice->noteOn (109, 100);
    CHECK (voice->activeKeys() == 0);
    for (int note = 21; note <= 108; ++note)
    {
        INFO ("note " << note);
        voice->noteOn (note, 100);
        CHECK (renderRms (*voice, 19) > 1e-3); // 200 ms
        voice->noteOff (note);
        renderRms (*voice, kTwoSeconds);
        CHECK (voice->activeKeys() == 0);
        CHECK (renderRms (*voice, 4) < 1e-5);
    }
    CHECK_FALSE (voice->failed());
}

TEST_CASE ("The LA piano rings on the pedal", "[audio][la][polyphony]")
{
    auto voice = laVoice();
    voice->controller (64, 127);
    for (int note = 40; note < 80; ++note)
    {
        voice->noteOn (note, 100);
        voice->noteOff (note);
    }
    renderRms (*voice, 60);
    CHECK (voice->activeKeys() == 40);
    voice->controller (64, 0);
    renderRms (*voice, kTwoSeconds);
    CHECK (voice->activeKeys() == 0);
}

TEST_CASE ("The LA piano strikes a sounding key again", "[audio][la][polyphony]")
{
    for (const int limit : { 0, 8 })
    {
        INFO ("limit " << limit);
        auto voice = laVoice (limit);
        voice->controller (64, 127);
        voice->noteOn (60, 100);
        renderRms (*voice, kTwoSeconds);
        const double before = renderRms (*voice, 10);
        voice->noteOn (60, 100);
        CHECK (renderRms (*voice, 10) > 1.5 * before);
        for (int k = 0; k < 300; ++k)
        {
            voice->noteOn (60, 100);
            if (k % 10 == 0)
                renderRms (*voice, 1);
        }
        renderRms (*voice, 10);
        CHECK (voice->activeKeys() == 1);
        CHECK_FALSE (voice->failed());
    }
}

TEST_CASE ("A short LA note ends even when it steals a voice", "[audio][la][polyphony]")
{
    auto voice = laVoice (1);
    voice->noteOn (48, 100);
    renderRms (*voice, 20);
    voice->noteOn (60, 100);
    voice->noteOff (60);
    CHECK (voice->activeKeys() == 1);
    renderRms (*voice, kTwoSeconds);
    CHECK (voice->activeKeys() == 0);
}

// the release falls into the 3 ms in which the stolen voice fades: the pedal alone holds the note, and lets it go
TEST_CASE ("A short pedalled LA note ends with the pedal even when it steals a voice", "[audio][la][polyphony]")
{
    auto voice = laVoice (1);
    voice->controller (64, 127);
    voice->noteOn (48, 100);
    renderRms (*voice, 20);
    voice->noteOn (60, 100);
    voice->noteOff (60);
    renderRms (*voice, 20);
    CHECK (voice->activeKeys() == 1);
    voice->controller (64, 0);
    renderRms (*voice, 60);
    CHECK (voice->activeKeys() == 0);
}

// over the limit a released key gives way before a held one, however loud it still rings on the pedal
TEST_CASE ("The LA piano keeps held keys before released ones", "[audio][la][polyphony]")
{
    auto voice = laVoice (2);
    voice->controller (64, 127);
    voice->noteOn (48, 30); // held, soft
    voice->noteOn (60, 127);
    voice->noteOff (60); // on the pedal, loud
    renderRms (*voice, 20);
    voice->noteOn (72, 100);
    renderRms (*voice, 20);
    voice->controller (64, 0); // ends what only the pedal held
    renderRms (*voice, 60);
    CHECK (voice->activeKeys() == 2);
}

// a voice that still fades for its new note must not look like the quietest: the next strike would take it again
TEST_CASE ("A chord over the LA piano's limit keeps all its notes", "[audio][la][polyphony]")
{
    for (const int held : { 7, 8 }) // 7: the first new note gets the free voice, which is silent when the second one looks
    {
        INFO ("held " << held);
        auto voice = laVoice (8);
        for (int note = 40; note < 40 + held; ++note)
            voice->noteOn (note, 100);
        renderRms (*voice, kTwoSeconds);
        for (const int note : { 72, 76, 79 })
            voice->noteOn (note, 100);
        for (int note = 40; note < 40 + held; ++note)
            voice->noteOff (note);
        renderRms (*voice, 60);
        CHECK (voice->activeKeys() == 3);
    }
}

TEST_CASE ("All Notes Off silences the LA piano with the pedal down", "[audio][la]")
{
    auto voice = laVoice();
    voice->controller (64, 127);
    voice->noteOn (48, 100);
    voice->noteOn (60, 100);
    voice->noteOff (60);
    renderRms (*voice, 10);
    voice->allNotesOff();
    renderRms (*voice, kTwoSeconds);
    CHECK (voice->activeKeys() == 0);
}

// every key has its own patch: a strike elsewhere on the keyboard leaves a sounding key as it is
TEST_CASE ("LA keys do not touch each other", "[audio][la]")
{
    const auto render = [] (bool low, bool high) {
        auto voice = laVoice();
        std::vector<float> all, l (512), r (512);
        for (int b = 0; b < 60; ++b)
        {
            if (b == 0 && low)
                voice->noteOn (60, 100);
            if (b == 10 && high)
                voice->noteOn (100, 100);
            voice->render (l.data(), r.data(), 512);
            all.insert (all.end(), l.begin(), l.end());
        }
        return all;
    };
    const auto low = render (true, false), high = render (false, true), both = render (true, true);
    double worst = 0;
    for (size_t i = 0; i < both.size(); ++i)
        worst = std::max (worst, double (std::abs (both[i] - low[i] - high[i])));
    CHECK (worst < 1e-5);
}

TEST_CASE ("The LA piano allocates nothing while it plays", "[audio][la][realtime]")
{
    auto voice = laVoice (16);
    std::vector<float> l (512), r (512);
    voice->controller (64, 127);
    test::AllocationCounter counter;
    for (int round = 0; round < 2; ++round)
    {
        for (int note = 21; note <= 108; ++note)
        {
            voice->noteOn (note, 110);
            if (note % 4 == 0)
                voice->render (l.data(), r.data(), 512);
            voice->noteOff (note);
        }
        voice->controller (64, round == 0 ? 0 : 127);
        voice->render (l.data(), r.data(), 512);
        voice->allNotesOff();
        voice->render (l.data(), r.data(), 512);
    }
    const int allocations = counter.count();
    CHECK (allocations == 0);
}

namespace
{
    struct LaSound
    {
        double level = 0.0, bright = 0.0; // the first second: RMS [dB], first difference over RMS [dB]
        double early = 0.0, late = 0.0;   // RMS of the first 200 ms and from 2.0 to 2.5 s [dB]
        std::vector<float> samples;
    };
    LaSound playLa (int note, int velocity, const tw::engines::Voicing& voicing = {})
    {
        auto voice = laVoice (0, voicing);
        voice->noteOn (note, velocity);
        LaSound s;
        std::vector<float> l (512), r (512);
        for (int b = 0; b < 235; ++b)
        {
            voice->render (l.data(), r.data(), 512);
            s.samples.insert (s.samples.end(), l.begin(), l.end());
        }
        const auto rms = [&s] (size_t from, size_t to) {
            double sum = 0;
            for (size_t i = from; i < to; ++i)
                sum += double (s.samples[i]) * s.samples[i];
            return 10.0 * std::log10 (sum / double (to - from) + 1e-30);
        };
        s.level = rms (0, 48000);
        s.early = rms (0, 9600);
        s.late = rms (96000, 120000);
        double diff = 0;
        for (size_t i = 1; i < 48000; ++i)
            diff += std::pow (double (s.samples[i]) - s.samples[i - 1], 2.0);
        s.bright = 10.0 * std::log10 (diff / 48000.0 + 1e-30) - s.level;
        return s;
    }
    // the frequency nearest to a key's: the strongest of a fine grid of single-bin transforms, 0.5 to 1.5 s [cents off the key]
    double laPitchCents (int note, const tw::engines::Voicing& voicing)
    {
        const auto s = playLa (note, 100, voicing);
        double best = 0, bestPower = 0;
        for (double cents = -100.0; cents <= 100.0; cents += 0.5)
        {
            const double w = juce::MathConstants<double>::twoPi * 440.0 * std::exp2 ((note - 69 + cents / 100.0) / 12.0) / 48000.0;
            double re = 0, im = 0;
            for (int i = 0; i < 48000; ++i)
            {
                const double x = s.samples[size_t (24000 + i)] * (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / 48000.0));
                re += x * std::cos (w * i);
                im += x * std::sin (w * i);
            }
            if (re * re + im * im > bestPower)
                best = cents, bestPower = re * re + im * im;
        }
        return best;
    }
}

TEST_CASE ("The LA piano gets brighter with the velocity", "[audio][la]")
{
    for (const int note : { 36, 60, 84 })
    {
        const auto soft = playLa (note, 40), hard = playLa (note, 120);
        INFO ("note " << note << ": brightness " << soft.bright << " -> " << hard.bright << " dB, level " << soft.level << " -> " << hard.level);
        CHECK (hard.bright > soft.bright + 3.0);
        CHECK (hard.level > soft.level + 3.0);
    }
}

TEST_CASE ("The LA piano's body carries a held note", "[audio][la]")
{
    const auto s = playLa (60, 100);
    INFO ("first 200 ms " << s.early << " dB, 2.0 to 2.5 s " << s.late << " dB");
    CHECK (s.late > s.early - 40.0);
}

// the hammer stands in front of the body: the note falls soon after the strike and starts bright, in the treble too
TEST_CASE ("The LA piano's hammer stands out", "[audio][la]")
{
    for (const int note : { 60, 72, 84 })
    {
        const auto s = playLa (note, 100);
        const auto rms = [&s] (int from, int to) {
            double sum = 0;
            for (int i = from; i < to; ++i)
                sum += double (s.samples[size_t (i)]) * s.samples[size_t (i)];
            return 10.0 * std::log10 (sum / (to - from) + 1e-30);
        };
        const double fall = rms (0, 2400) - rms (12000, 16800); // the first 50 ms against 250 to 350 ms
        INFO ("note " << note << ": falls by " << fall << " dB");
        CHECK (fall > 7.0);
    }
}

// kKeyLevelDb in engine/adapters/la_engine.cpp
TEST_CASE ("The LA piano's keys are even", "[audio][la]")
{
    checkKeysAreEven ("la_piano", 24, 99, 1.0, 0.3); // without the table 1.6 and 0.35 dB
}

TEST_CASE ("The LA voicing controls act", "[audio][la][voicing]")
{
    using tw::engines::Voicing;
    const auto with = [] (float Voicing::* control, float value) {
        Voicing v;
        v.*control = value;
        return v;
    };
    const auto neutral = playLa (60, 100);
    CHECK (playLa (60, 100, with (&Voicing::hardness, 100)).bright > neutral.bright + 1.0);
    CHECK (playLa (60, 100, with (&Voicing::hardness, -100)).bright < neutral.bright - 1.0);
    CHECK (playLa (60, 100, with (&Voicing::decay, 100)).late > neutral.late + 3.0);
    const bool detuned = playLa (60, 100, with (&Voicing::unison, 200)).samples != neutral.samples;
    CHECK (detuned);
    // 20 cents per octave from C4: 60 cents at C7
    const auto stretched = with (&Voicing::stretch, 20);
    CHECK (std::abs (laPitchCents (96, stretched) - laPitchCents (96, {}) - 60.0) < 5.0);
    CHECK (std::abs (laPitchCents (60, stretched) - laPitchCents (60, {})) < 1.0);
}

// prints what kKeyLevelDb is fitted to (hidden: ./Tests "[.lakeys]")
TEST_CASE ("LA key levels", "[.lakeys]")
{
    juce::String line;
    for (const double level : keyLevels ("la_piano", 21, 108))
        line << juce::String (level, 2) << " ";
    WARN (line);
}
