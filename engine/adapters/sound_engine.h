// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// sound_engine.h - one interface to the five sound engines of ToneWerk (engine/UPSTREAM.md)
//
// The Rhodes engine, the reed engine (Wurlitzer, Pianet) and the hybrid engine all call their engine pmp::Engine.
// Each is built as its own library with the namespace renamed (pmp_tines, pmp_reeds, pmp_hybrid), and the plugin reaches
// them only through this header, which names none of them. Physical model engines render mono; the modal engine is stereo.
// The LA engine (la) is mono as well and has its own namespace.
#pragma once

#include <algorithm>
#include <memory>
#include <string>

namespace tw::engines
{
enum class Family
{
    Tines,    // the Rhodes engine: physical models of the Rhodes
    Reeds,    // the reed engine: physical models of the reed pianos
    Hybrid,   // the hybrid engine: a sampled attack that crossfades into computed modes
    Modal,    // the OpenPiano modal synthesis engine: full physical piano model
    LA        // the voices of Donald D500: a sampled attack over a synthesised body
};

// The voicing controls on top of the calibrated preset; all 0 is the preset as calibrated. The physical models take the
// technician's controls, the hybrid voices hardness and the controls on their poles, the LA piano the
// same four on its filters, envelopes and oscillators. A control the family has not is ignored.
struct Voicing
{
    float hardness = 0;      // [%] all: +100 = brighter (half the contact time; the hybrid voice: 32 velocity steps;
                             // LA: the filters one octave further open)
    float hammerMass = 0;    // [%] Tines, Reeds: hammer weight (Pianet: adhesion of the pad)
    float strikePoint = 0;   // [%] Tines, Reeds: contact point along the tine or reed
    float gauge = 0;         // [%] Tines, Reeds: tine diameter or reed thickness (re-tuned)
    float pickupGap = 0;     // [%] Tines, Reeds: field or slot width, wider = softer
    float pickupOffset = 0;  // [x0/width] Tines, Reeds: pickup offset added to the preset ("bark")
    float tonebarDetune = 0; // [cent] Tines: tonebar tuning
    float damperRelease = 0; // [%] Tines, Reeds: decay time with the damper on
    float decay = 0;         // [%] Hybrid: T60 of every mode x 2^(decay/100); LA: the decay of the body likewise
    float unison = 0;        // [%] Hybrid: spread of the modes of one partial; LA: detuning of pulse and saw
    float stretch = 0;       // [cent/octave] Hybrid, LA: stretch about C4
    // Modal (OpenPiano) voicing — offsets from the preset base; all 0 = preset as calibrated
    float modalHammer   = 0; // [%] hammer hardness: preset × 2^(modalHammer/100)
    float modalDynamics = 0; // [%] dynamics curve: preset + modalDynamics/100; result clamped ≥ 0.1
    float modalDamper   = 0; // [%] damper strength: preset × 2^(modalDamper/100)
    float modalAge      = 0; // [0–100] shown as 0–100, divided by 100 in adapter: 0 = new piano, 1 = worn
    float modalRoom     = 0; // [0–100] shown as 0–100, divided by 100 in adapter: 0 = dry
    float modalAction   = 0; // [%] offset: 0 = preset default; adapter maps to actionNoise = clamp(1 + offset/100, 0, 2)
};

struct Setup
{
    std::string preset;    // the engine's preset id
    Voicing voicing;
    double trimDb = 0.0;   // level on top of the preset
    bool strikeScatter = false; // the engine's own scatter of the hammer speed (off: the plugin's Humanize does it)
    int maxVoices = 0;     // polyphony limit (0: every key); over it the quietest voice fades out in 20-30 ms (LA: 3 ms)

    // Modal engine quality: trades CPU for physical accuracy.
    // Economy: board 1.2 kHz / strings 4 kHz, no horizontal/longitudinal/duplex — Pi 4 at high polyphony
    // Low:    board 2 kHz / strings 6 kHz  — Pi 4 / light CPU
    // Medium: board 3 kHz / strings 8 kHz  — Pi 5 default
    // High:   board 5 kHz / strings 16 kHz — desktop / fast laptop (matches Nocturne)
    enum class Quality { VeryLow, Low, Medium, High, Custom };
    Quality quality = Quality::Medium;

    // Custom quality parameters — only used when quality == Custom
    double customBoardFTop    = 3000.0;
    double customStringFMax   = 8000.0;
    bool   customHorizontal   = true;
    bool   customLongitudinal = true;
    bool   customDuplex       = true;
    int    customOversampling  = 8;
    double customFarEnd       = 1.0;
};

class SoundEngine
{
public:
    virtual ~SoundEngine() = default;

    // the rate the engine computes at for a host rate: the physical models at their calibration rate (44.1 kHz), the hybrid
    // voices at the host rate (they resample their banks themselves), the LA piano at twice the host rate below 88.2 kHz
    virtual double rateFor (double hostRate) const = 0;
    // prepares the engine for a rate (rateFor); not real-time safe
    virtual void prepare (double rate) = 0;
    // prepares with a known maximum block size; default calls prepare(rate). Override for engines
    // where block size affects internal scratch allocation (e.g. ModalEngine / PianoInstrument).
    virtual void prepare (double rate, int maxFrames) { prepare (rate); }

    // real time
    virtual void noteOn (int note, int velocity) = 0;
    virtual void noteOff (int note, int releaseVelocity = 64) = 0;
    virtual void controller (int cc, int value) = 0;
    virtual void allNotesOff() = 0;
    virtual void process (float* out, int frames) = 0; // mono, overwritten, at the prepared rate

    // stereo engines override this; default copies mono output to both channels
    virtual bool isStereo() const { return false; }
    virtual void processStereo (float* left, float* right, int frames)
    {
        process (left, frames);
        std::copy (left, left + frames, right);
    }

    // the keys sounding now, incl. those fading out after a steal (tests, a meter)
    virtual int activeKeys() const = 0;

    // the instrument's keys (MIDI notes); outside them the engine stays silent
    virtual int lowestKey() const = 0;
    virtual int highestKey() const = 0;
};

// Builds the engine of a preset with its voicing; the preset is prepared at the engine's calibration rate. nullptr and the
// reason in error when the family has no such preset or a value is refused. Not real-time safe.
std::unique_ptr<SoundEngine> createEngine (Family family, const Setup& setup, std::string* error = nullptr);

// the presets of a family, in the engine's order
int presetCount (Family family);
std::string presetId (Family family, int index);
} // namespace tw::engines
