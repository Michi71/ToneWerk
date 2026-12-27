// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 jhordies
// modal_engine.cpp - OpenPiano's ModalPiano engine behind tw::engines::SoundEngine
#include "families.h"

#include <openpiano/PianoInstrument.h>
#include <openpiano/PianoControls.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace tw::engines
{
namespace
{
    // Map a preset name to PianoControls. Values taken from OpenPiano's factoryPresets()
    // (plugin/Source/Parameters.cpp): { name, volumeDb, dynamicsCurve, hammerHardness, damperStrength }
    // room=0: OpenPiano's internal reverb is disabled; ToneWerk's MK8 chain handles all effects.
    //
    // outputGain=1.0 (default): PianoInstrument's safetyClip runs as intended — it gently saturates
    // peaks above 0.8 with a tanh curve, which is part of the characteristic sound. Per-preset
    // volumeDb offsets are applied directly. Level matching to the other engines is via trimDb in
    // Parameters.cpp; the raw output of PianoInstrument at outputGain=1 peaks around -1 dBFS.

    bool controlsForPreset (const std::string& preset, openpiano::PianoControls& c, std::string* error)
    {
        c = openpiano::PianoControls{}; // neutral defaults (outputGain=1, actionNoise=1, age=0)
        c.room = 0.0f;
        if (preset == "concert-grand")
        {
            // "Open Grand": vol=0 dB, dynamicsCurve=0.8, hammerHardness=1.0, damperStrength=1.0
            c.outputGain      = 1.0f;
            c.dynamicsCurve   = 0.8f;
            c.hammerHardness  = 1.0f;
            c.damperStrength  = 1.0f;
            return true;
        }
        if (preset == "soft-felt")
        {
            // "Soft Felt": vol=+2 dB, dynamicsCurve=1.3, hammerHardness=0.45, damperStrength=1.0
            c.outputGain      = std::pow (10.0f, 2.0f / 20.0f);
            c.dynamicsCurve   = 1.3f;
            c.hammerHardness  = 0.45f;
            c.damperStrength  = 1.0f;
            return true;
        }
        if (preset == "bright-hammers")
        {
            // "Bright Hammers": vol=-3 dB, dynamicsCurve=0.8, hammerHardness=2.2, damperStrength=1.0
            c.outputGain      = std::pow (10.0f, -3.0f / 20.0f);
            c.dynamicsCurve   = 0.8f;
            c.hammerHardness  = 2.2f;
            c.damperStrength  = 1.0f;
            return true;
        }
        if (preset == "gentle-touch")
        {
            // "Gentle Touch": vol=0 dB, dynamicsCurve=1.6, hammerHardness=0.8, damperStrength=1.0
            c.outputGain      = 1.0f;
            c.dynamicsCurve   = 1.6f;
            c.hammerHardness  = 0.8f;
            c.damperStrength  = 1.0f;
            return true;
        }
        if (preset == "quick-dampers")
        {
            // "Quick Dampers": vol=0 dB, dynamicsCurve=0.8, hammerHardness=1.0, damperStrength=3.0
            c.outputGain      = 1.0f;
            c.dynamicsCurve   = 0.8f;
            c.hammerHardness  = 1.0f;
            c.damperStrength  = 3.0f;
            return true;
        }
        if (error)
            *error = "modal engine: unknown preset '" + preset + "'";
        return false;
    }

    // OpenPiano's PianoInstrument renders stereo. SoundEngine::process() is mono.
    // We call process() with two pointers: left into out[], right into scratch_, then
    // sum them (0.5*(L+R)) in-place, matching what PianoInstrument does for mono hosts.
    class ModalEngine final : public SoundEngine
    {
    public:
        ModalEngine (const openpiano::PianoControls& controls, double trimDb, int maxVoices,
                     Setup::Quality quality, const Setup& setup)
            : controls_ (controls),
              trim_ (static_cast<float> (std::pow (10.0, trimDb / 20.0))),
              quality_ (quality)
        {
            quality_custom_.boardFTop    = setup.customBoardFTop;
            quality_custom_.stringFMax   = setup.customStringFMax;
            quality_custom_.horizontal   = setup.customHorizontal;
            quality_custom_.longitudinal = setup.customLongitudinal;
            quality_custom_.duplex       = setup.customDuplex;
            quality_custom_.oversampling = setup.customOversampling;
            quality_custom_.farEnd       = setup.customFarEnd;
            instrument_.setControls (controls_);
            instrument_.setMaxKeys (maxVoices);
        }

        // Cap at 48 kHz: board modes are capped at 5 kHz and strings at 16 kHz, so there
        // is no audio benefit to running at 96 or 192 kHz — only 4× the CPU cost.
        // InstrumentVoice resamples the engine output to the host rate transparently.
        static constexpr double kMaxRate = 48000.0;
        double rateFor (double hostRate) const override { return std::min (hostRate, kMaxRate); }

        void prepare (double rate) override
        {
            applyQuality();
            instrument_.prepare (rate, kMaxBlock);
            scratch_.resize (size_t (kMaxBlock));
        }

        void prepare (double rate, int maxFrames) override
        {
            const int frames = std::max (maxFrames, kMaxBlock);
            applyQuality();
            instrument_.prepare (rate, frames);
            scratch_.resize (size_t (frames));
        }

        // the voice limit is the engine's own (setMaxKeys): a note-off could not end a note that rings on the pedal
        void noteOn (int note, int velocity) override { instrument_.noteOn (note, velocity); }
        void noteOff (int note, int releaseVelocity = 64) override { instrument_.noteOff (note, releaseVelocity); }

        void controller (int cc, int value) override
        {
            // CC64 sustain (continuous half-pedal), CC66 sostenuto, CC67 soft pedal
            if (cc == 64)
                instrument_.setSustainLevel (value / 127.0f);
            else if (cc == 66)
                instrument_.setSostenuto (value >= 64);
            else if (cc == 67)
                instrument_.setSoftPedal (value / 127.0f);
        }

        void allNotesOff() override
        {
            instrument_.reset();
        }

        // mono fallback: OpenPiano has a native mono path (numChannels=1) that
        // computes safetyClip(0.5*g*(L+R)) internally — use it directly.
        void process (float* out, int frames) override
        {
            const int n = std::min (frames, kMaxBlock);
            float* channels[1] = { out };
            instrument_.process (channels, 1, n);
            if (trim_ != 1.0f)
                for (int i = 0; i < n; ++i)
                    out[i] *= trim_;
        }

        // stereo: render L and R separately, preserving the soundboard's per-mode
        // radiation asymmetry (radLeft / radRight) instead of summing it away.
        bool isStereo() const override { return true; }

        void processStereo (float* left, float* right, int frames) override
        {
            const int n = std::min (frames, kMaxBlock);
            float* channels[2] = { left, scratch_.data() };
            instrument_.process (channels, 2, n);
            // apply trim to both channels
            if (trim_ != 1.0f)
                for (int i = 0; i < n; ++i)
                {
                    left[i]    *= trim_;
                    scratch_[i] *= trim_;
                }
            std::copy (scratch_.data(), scratch_.data() + n, right);
        }

        int activeKeys() const override    { return instrument_.soundingKeyCount(); }
        int lowestKey() const override     { return instrument_.lowestNote(); }
        int highestKey() const override    { return instrument_.highestNote(); }

    private:
        static constexpr int kMaxBlock = 4096;

        void applyQuality()
        {
            // VeryLow: Pi 4 at high polyphony — strip all expensive optional physics,
            //          minimal mode counts. Audibly simpler but still musical.
            // Low:     Pi 4 / light desktop — board and string ceilings halved vs Medium.
            // Medium:  Pi 5 default.
            // High:    desktop / fast laptop — full OpenPiano fidelity (matches Nocturne).
            switch (quality_)
            {
                case Setup::Quality::VeryLow:
                    instrument_.setBoardFTop (1200.0);
                    instrument_.setStringFMax (4000.0);
                    instrument_.setHorizontal (false);
                    instrument_.setLongitudinal (false);
                    instrument_.setDuplex (false);
                    instrument_.setOversampling (2);
                    instrument_.setFarEnd (0.0);
                    break;
                case Setup::Quality::Low:
                    instrument_.setBoardFTop (2000.0);
                    instrument_.setStringFMax (6000.0);
                    instrument_.setHorizontal (true);
                    instrument_.setLongitudinal (false);
                    instrument_.setDuplex (false);
                    instrument_.setOversampling (4);
                    instrument_.setFarEnd (0.0);
                    break;
                case Setup::Quality::Medium:
                    instrument_.setBoardFTop (3000.0);
                    instrument_.setStringFMax (8000.0);
                    instrument_.setHorizontal (true);
                    instrument_.setLongitudinal (true);
                    instrument_.setDuplex (true);
                    instrument_.setOversampling (8);
                    instrument_.setFarEnd (1.0);
                    break;
                case Setup::Quality::High:
                    instrument_.setBoardFTop (5000.0);
                    instrument_.setStringFMax (16000.0);
                    instrument_.setHorizontal (true);
                    instrument_.setLongitudinal (true);
                    instrument_.setDuplex (true);
                    instrument_.setOversampling (8);
                    instrument_.setFarEnd (1.0);
                    break;
                case Setup::Quality::Custom:
                    instrument_.setBoardFTop (quality_custom_.boardFTop);
                    instrument_.setStringFMax (quality_custom_.stringFMax);
                    instrument_.setHorizontal (quality_custom_.horizontal);
                    instrument_.setLongitudinal (quality_custom_.longitudinal);
                    instrument_.setDuplex (quality_custom_.duplex);
                    instrument_.setOversampling (quality_custom_.oversampling);
                    instrument_.setFarEnd (quality_custom_.farEnd);
                    break;
            }
        }
        openpiano::PianoInstrument instrument_;
        openpiano::PianoControls    controls_;
        float                       trim_;
        Setup::Quality              quality_;
        struct CustomQuality {
            double boardFTop    = 3000.0;
            double stringFMax   = 8000.0;
            bool   horizontal   = true;
            bool   longitudinal = true;
            bool   duplex       = true;
            int    oversampling  = 8;
            double farEnd       = 1.0;
        } quality_custom_;
        std::vector<float>          scratch_;   // right-channel buffer for stereo render
    };
} // namespace

std::unique_ptr<SoundEngine> createModalEngine (const Setup& setup, std::string* error)
{
    openpiano::PianoControls controls;
    if (!controlsForPreset (setup.preset, controls, error))
        return nullptr;

    // Apply voicing offsets on top of the preset base values.
    // Hammer and damper use a doubling-per-100% scale (consistent with other ToneWerk engines).
    // Dynamics is additive (the exponent already lives around 1.0).
    // Age and room are absolute 0–100 values scaled to 0–1.
    // Action is an offset: 0 = preset default (actionNoise=1), ±100 maps to 0–2.
    const Voicing& v = setup.voicing;
    if (v.modalHammer != 0.0f)
        controls.hammerHardness *= std::pow (2.0f, v.modalHammer / 100.0f);
    if (v.modalDynamics != 0.0f)
        controls.dynamicsCurve = std::max (controls.dynamicsCurve + v.modalDynamics / 100.0f, 0.1f);
    if (v.modalDamper != 0.0f)
        controls.damperStrength *= std::pow (2.0f, v.modalDamper / 100.0f);
    controls.age  = std::clamp (v.modalAge    / 100.0f, 0.0f, 1.0f);
    controls.room = std::clamp (v.modalRoom   / 100.0f, 0.0f, 1.0f);
    controls.actionNoise = std::clamp (1.0f + v.modalAction / 100.0f, 0.0f, 2.0f);

    // trimDb from the instrument table stacks on top of the preset's outputGain
    return std::make_unique<ModalEngine> (controls, setup.trimDb, setup.maxVoices, setup.quality, setup);
}

} // namespace tw::engines
