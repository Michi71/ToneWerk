// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// la_engine.cpp - the LA piano behind tw::engines::SoundEngine: a sampled attack over a synthesised body, played by the voices
// of Donald D500 (engine/la). ToneWerk keeps its own voices instead of la::Engine: a patch for each key, 88 voices, no effects.
#include "families.h"

#include <la/voice.h>

#include <array>
#include <cmath>
#include <cstdint>

namespace tw::engines
{
namespace
{
#include <attacks.inc>

    constexpr int kFirstKey = 21, kLastKey = 108, kKeys = kLastKey - kFirstKey + 1;
    constexpr const char* kPreset = "la_piano";

    // The level of each key [dB]: the recordings and the borders between them leave steps of several dB. Fitted so that the
    // K-weighted loudness of the first half second at velocity 100 (./Tests "[.lakeys]") lies on a straight line over the
    // keys. Fit again after a change of the patch or the attacks: add what each key is away from the line.
    constexpr float kKeyLevelDb[kKeys] = {
        0.69f, 0.65f, 0.35f, 0.23f, 0.22f, 0.15f, 0.05f, -0.11f, -0.10f, -0.09f, -0.20f, -0.29f,
        -0.35f, -0.33f, -0.24f, -0.24f, -0.11f, -0.14f, -0.07f, -0.19f, -0.04f, -0.00f, 0.04f, -0.06f,
        0.05f, 0.08f, 0.26f, 0.37f, -1.04f, -0.88f, -0.82f, -0.64f, -0.59f, -0.47f, -0.31f, -0.21f,
        -0.09f, 0.03f, 0.19f, 0.29f, -0.68f, -0.55f, -0.46f, -0.37f, -0.29f, -0.25f, -0.20f, -0.17f,
        -0.11f, -0.13f, -0.09f, -0.10f, 1.17f, 1.19f, 1.18f, 1.20f, 1.22f, 1.22f, 1.22f, 1.20f,
        1.19f, 1.08f, 1.00f, 0.81f, -0.01f, -0.00f, -0.01f, -0.02f, -0.02f, -0.06f, -0.15f, -0.23f,
        -0.25f, -0.20f, -0.16f, -0.77f, -0.77f, -0.71f, -0.60f, -0.53f, -0.48f, -0.36f, -0.24f, -0.16f,
        -0.06f, 0.08f, 0.20f, -0.80f,
    };

    // the attack recorded nearest to a key; half way between two the lower one
    int attackFor (int note)
    {
        int best = 0;
        for (int i = 1; i < int (std::size (kAttacks)); ++i)
            if (std::abs (kAttacks[i].key - note) < std::abs (kAttacks[best].key - note))
                best = i;
        return best;
    }

    la::PatchSpec patchFor (int note, const Voicing& voicing)
    {
        // the hammer: the recording of a key about 14 semitones lower, played faster, which makes it shorter and harder
        la::PartialSpec attack;
        attack.sample = attackFor (note - 14);
        attack.velo_sens = 0.5f;
        attack.tvf.cutoff_hz = 20000.0f;
        attack.tvf.keyfollow = 0.3f;
        attack.tvf.velo_octaves = 5.5f;
        attack.tva.time = { 0.0f, 0.25f, 0.2f, 0.1f, 0.08f };
        attack.tva.level = { 1.0f, 0.7f, 0.3f };
        attack.tva.sustain = 0.0f;

        // the body: a pulse and a saw beating against each other, both through a closing low-pass; soft, or it hides the hammer
        la::PartialSpec pulse;
        pulse.waveform = la::Waveform::kSquare;
        pulse.duty = 0.3f;
        pulse.level = 0.11f;
        pulse.fine_cents = -3.0f;
        pulse.velo_sens = 0.4f;
        pulse.tva.time = { 0.004f, 0.45f, 2.5f, 5.0f, 0.12f };
        pulse.tva.level = { 1.0f, 0.4f, 0.13f };
        pulse.tva.sustain = 0.0f;
        pulse.tva_time_kf = 0.35f;
        pulse.tvf.cutoff_hz = 2600.0f;
        pulse.tvf.keyfollow = 0.35f;
        pulse.tvf.velo_octaves = 3.0f;
        pulse.tvf.env_octaves = 1.5f;
        pulse.tvf.env.time = pulse.tva.time;
        pulse.tvf.env.level = pulse.tva.level;
        pulse.tvf.env.sustain = 0.0f;
        pulse.tvf.env_time_kf = 0.35f;
        la::PartialSpec saw = pulse;
        saw.waveform = la::Waveform::kSaw;
        saw.level = 0.07f;
        saw.fine_cents = 3.0f;
        saw.tvf.cutoff_hz = 2000.0f;

        // the glassy top
        la::PartialSpec glass;
        glass.waveform = la::Waveform::kSine;
        glass.level = 0.23f;
        glass.coarse = 12.0f;
        glass.velo_sens = 1.0f;
        glass.tvf.on = false;
        glass.tva.time = { 0.002f, 0.4f, 1.2f, 2.0f, 0.12f };
        glass.tva.level = { 1.0f, 0.4f, 0.15f };
        glass.tva.sustain = 0.0f;
        glass.tva_time_kf = 0.35f;

        // the voicing controls; all 0 is the patch above
        const float brightness = std::exp2 (voicing.hardness / 100.0f), length = std::exp2 (voicing.decay / 100.0f);
        for (auto* partial : { &attack, &pulse, &saw, &glass })
        {
            partial->tvf.cutoff_hz *= brightness;
            partial->fine_cents *= 1.0f + voicing.unison / 100.0f;
            partial->pitch_keyfollow = 1.0f + voicing.stretch / 1200.0f;
            if (partial != &attack)
                for (size_t t = 1; t <= 3; ++t) // the decay: T2 to T4
                {
                    partial->tva.time[t] *= length;
                    partial->tvf.env.time[t] *= length;
                }
        }

        la::PatchSpec p;
        p.key_mode = la::KeyMode::kDual;
        p.wheel_vibrato_cents = 0.0f;
        for (auto& tone : p.tone)
            tone.level = la::curves::db_to_gain (kKeyLevelDb[note - kFirstKey]);
        p.tone[la::kUpper].structure = 3; // sample + synth
        p.tone[la::kUpper].partial = { attack, pulse };
        p.tone[la::kLower].structure = 1; // synth + synth
        p.tone[la::kLower].partial = { saw, glass };
        return p;
    }

    class LaEngine final : public SoundEngine
    {
    public:
        explicit LaEngine (const Setup& setup)
            : gain_ (0.25f * float (std::pow (10.0, setup.trimDb / 20.0))),
              limit_ (setup.maxVoices > 0 ? std::min (setup.maxVoices, kKeys) : kKeys)
        {
            for (const auto& a : kAttacks)
            {
                la::Sample s;
                s.data.reserve (size_t (a.frames));
                for (int i = 0; i < a.frames; ++i)
                    s.data.push_back (float (a.data[i]) / 32768.0f);
                s.rate = 44100.0;
                s.root_note = a.root;
                bank_.add (std::move (s));
            }
            for (int k = 0; k < kKeys; ++k)
                patches_[size_t (k)] = patchFor (kFirstKey + k, setup.voicing);
        }

        // twice the host rate keeps the aliases of the pulse and the saw down; the plugin's resampler brings it back within
        // the latency it reports anyway
        double rateFor (double hostRate) const override { return hostRate < 88200.0 ? 2.0 * hostRate : hostRate; }
        void prepare (double rate) override
        {
            for (auto& v : voices_)
            {
                v.prepare (float (rate));
                v.kill();
            }
            onset_ = std::int64_t (0.005 * rate);
            loudFrom_.fill (0);
        }

        void noteOn (int note, int velocity) override
        {
            if (note < kFirstKey || note > kLastKey)
                return;
            if (velocity <= 0)
                return noteOff (note);
            down_[size_t (note - kFirstKey)] = true;
            const auto& patch = patches_[size_t (note - kFirstKey)];
            auto& v = voiceFor (note);
            loudFrom_[size_t (&v - voices_.data())] = frames_ + onset_;
            const float v01 = float (velocity) / 127.0f;
            if (v.active())
                v.steal (&patch, note, v01, float (note), kNoPhase, 1, ++clock_, &bank_);
            else
                v.note_on (patch, note, v01, float (note), kNoPhase, 1, ++clock_, &bank_);
        }
        void noteOff (int note, int = 64) override
        {
            if (note < kFirstKey || note > kLastKey)
                return;
            down_[size_t (note - kFirstKey)] = false;
            if (!pedal_)
                releaseLooseKeys();
        }
        void controller (int cc, int value) override
        {
            if (cc != 64)
                return;
            pedal_ = value >= 64;
            if (!pedal_)
                releaseLooseKeys();
        }
        void allNotesOff() override
        {
            pedal_ = false;
            down_.fill (false);
            releaseLooseKeys();
        }

        void process (float* out, int frames) override
        {
            std::fill (out, out + frames, 0.0f);
            for (auto& v : voices_)
                if (v.active())
                    v.render_add (out, frames, controllers_);
            for (int i = 0; i < frames; ++i)
                out[i] *= gain_;
            frames_ += frames;
        }

        int activeKeys() const override
        {
            return int (std::count_if (voices_.begin(), voices_.end(), [] (const la::Voice& v) { return v.active(); }));
        }
        int lowestKey() const override { return kFirstKey; }
        int highestKey() const override { return kLastKey; }

    private:
        static constexpr std::array<std::array<float, la::kNumLfos>, 2> kNoPhase {};

        // The adapter knows which keys are down, not the voice: a stolen voice forgets a release onto the pedal during its fade.
        bool keyDown (const la::Voice& v) const { return down_[size_t (v.note() - kFirstKey)]; }
        void releaseLooseKeys()
        {
            for (auto& v : voices_)
                if (v.active() && !keyDown (v))
                    v.note_off(); // no effect on a voice already released
        }

        // the voice the key sounds on already, or a free one, or the quietest: a released key's before a held one's
        la::Voice& voiceFor (int note)
        {
            la::Voice* best = nullptr;
            for (int i = 0; i < limit_; ++i)
            {
                auto& v = voices_[size_t (i)];
                if (v.active() && v.note() == note)
                    return v;
                if (best == nullptr || before (v, *best))
                    best = &v;
            }
            return *best;
        }
        // Just struck: the level is still that of the note the voice fades out for it (3 ms), or that of the first attack samples.
        bool struck (const la::Voice& v) const { return frames_ < loudFrom_[size_t (&v - voices_.data())]; }
        bool before (const la::Voice& a, const la::Voice& b) const
        {
            if (!a.active() || !b.active())
                return b.active();
            if (keyDown (a) != keyDown (b))
                return keyDown (b);
            return struck (a) != struck (b) ? struck (b) : a.level() < b.level();
        }

        float gain_;
        int limit_; // voices in use
        bool pedal_ = false;
        std::array<bool, size_t (kKeys)> down_ {};
        la::SampleBank bank_;
        std::array<la::PatchSpec, size_t (kKeys)> patches_; // constant once built: a stolen voice reads its patch later
        std::array<la::Voice, size_t (kKeys)> voices_;
        la::Controllers controllers_;
        std::uint64_t clock_ = 0;
        std::int64_t frames_ = 0, onset_ = 0; // rendered so far; how long a strike counts as the loudest
        std::array<std::int64_t, size_t (kKeys)> loudFrom_ {};
    };
} // namespace

std::unique_ptr<SoundEngine> createLaEngine (const Setup& setup, std::string* error)
{
    if (setup.preset != kPreset)
    {
        if (error)
            *error = "LA engine: unknown preset '" + setup.preset + "'";
        return nullptr;
    }
    return std::make_unique<LaEngine> (setup);
}

int laPresetCount() { return 1; }
std::string laPresetId (int index) { return index == 0 ? kPreset : ""; }
} // namespace tw::engines
