// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2021-2022 Michele Perrone
/*
OpenPiano: an open source piano engine based on physical modeling
Copyright (C) 2021-2022 Michele Perrone, and contributors
Licensed under the GNU Affero General Public License v3 or later (see LICENSE).
*/

#pragma once

#include "openpiano/Instrument.h"
#include "openpiano/PianoControls.h"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace openpiano
{

namespace piano { class ModalPiano; }

// The full 88-key piano: about 230 strings tuned as on a concert grand, hammers, a shared
// bridge and a soundboard, with sympathetic resonance. See piano/ModalPiano.h.
class PianoInstrument final : public Instrument
{
public:
    PianoInstrument();
    ~PianoInstrument() override;

    const char* name() const override { return "Piano"; }

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;

    void noteOn (int midiNote, int velocity) override;
    void noteOff (int midiNote) override { noteOff (midiNote, 64); }
    void noteOff (int midiNote, int releaseVelocity) override;
    void setSustain (bool pedalDown) override { setSustainLevel (pedalDown ? 1.0f : 0.0f); }
    void setSustainLevel (float level) override;
    void setSostenuto (bool pedalDown) override;
    void setSoftPedal (float amount) override;

    // Listening position: false = the player's seat, true = a close stereo mic pair over the
    // strings, as on studio sample recordings. Takes effect at the next prepare().
    void setCloseMics (bool on) { closeMics = on; }

    // Board mode frequency ceiling [Hz]; lower values reduce CPU. 0 = use engine default (5000 Hz).
    // Takes effect at the next prepare().
    void setBoardFTop (double hz) { boardFTop = hz; }

    // String partial frequency ceiling [Hz]; lower values reduce CPU. 0 = use engine default (16000 Hz).
    // Takes effect at the next prepare().
    void setStringFMax (double hz) { stringFMax = hz; }

    // Quality tweaks — all take effect at the next prepare().
    // Disable horizontal string vibration (~20% CPU saving on complex chords).
    void setHorizontal (bool on) { horizontal = on; }
    // Disable longitudinal waves and phantom partials (~5% CPU saving).
    void setLongitudinal (bool on) { longitudinal = on; }
    // Disable duplex segments behind the treble bridge (~10% CPU saving).
    void setDuplex (bool on) { duplex = on; }
    // Hammer oversampling factor (default 8; 2 cuts hammer CPU ~75%, audible only at extreme velocities).
    void setOversampling (int factor) { oversampling = factor; }
    // Far-end agraffe coupling (0 = disabled, skips frame coupling computation).
    void setFarEnd (double amount) { farEnd = amount; }

    // TW: begin — voice limit
    // The most keys that sound at once, 0 = no limit: over it a new key makes the quietest one fade out
    // in 25 ms, with the sustain pedal down too. Audio thread, or before prepare().
    void setMaxKeys (int count);
    // The keys sounding after the last process(), including those fading out
    int soundingKeyCount() const { return soundingKeys_.load (std::memory_order_relaxed); }
    // TW: end

    // Lifts a key's dampers without striking (a key pressed too gently to sound)
    void holdKeySilently (int midiNote);

    // Writes stereo to channels 0 and 1 (mono hosts get the sum on channel 0)
    void process (float* const* outputs, int numChannels, int numSamples) override;

    int lowestNote() const override;
    int highestNote() const override;
    int activeVoiceCount() const override { return activeStrings.load (std::memory_order_relaxed); }

    // Audio thread only. Takes effect immediately.
    void setControls (const PianoControls& controls);

    // Hammer speed [m/s] for a MIDI velocity under the current dynamics curve.
    double hammerVelocityFor (int velocity) const;

    // For tests and the render tool
    const piano::ModalPiano& model() const { return *piano; }

private:
    bool closeMics = false;
    double boardFTop = 0.0;   // 0 = use engine default; set via setBoardFTop()
    double stringFMax = 0.0;  // 0 = use engine default; set via setStringFMax()
    // -1 = use engine default for the bool fields; numeric defaults match ModalPiano::Settings
    int  horizontal   = -1;   // -1 = default (true)
    int  longitudinal = -1;   // -1 = default (true)
    int  duplex       = -1;   // -1 = default (true)
    int  oversampling = -1;   // -1 = default (8)
    double farEnd     = -1.0; // -1 = default (1.0)
    std::unique_ptr<piano::ModalPiano> piano;
    std::vector<float> scratch;
    PianoControls controls;
    std::array<bool, 128> keyHeld {};
    std::atomic<int> activeStrings { 0 };
    std::atomic<int> soundingKeys_ { 0 }; // TW: voice limit

    // Age changes the piano's build (tuning, strings, board), so it is applied by rebuilding
    // the model once the knob has rested for a moment
    double sampleRate = 48000;
    float builtAge = 0.0f;
    float pedal = 0;
    float softAmount = 0.0f;
    int ageSettleSamples = 0;
    void applyLiveControls();
};

} // namespace openpiano
