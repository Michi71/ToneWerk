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

    // the attack recorded nearest to a key; half way between two the lower one
    int attackFor (int note)
    {
        int best = 0;
        for (int i = 1; i < int (std::size (kAttacks)); ++i)
            if (std::abs (kAttacks[i].key - note) < std::abs (kAttacks[best].key - note))
                best = i;
        return best;
    }

    la::PatchSpec patchFor (int note)
    {
        // the attack: hammer and first half second
        la::PartialSpec attack;
        attack.sample = attackFor (note);
        attack.velo_sens = 0.35f;
        attack.tvf.cutoff_hz = 9000.0f;
        attack.tvf.keyfollow = 0.3f;
        attack.tvf.velo_octaves = 2.0f;
        attack.tva.time = { 0.0f, 0.25f, 0.2f, 0.1f, 0.08f };
        attack.tva.level = { 1.0f, 0.7f, 0.3f };
        attack.tva.sustain = 0.0f;

        // the body: a pulse and a saw beating against each other, both through a closing low-pass
        la::PartialSpec pulse;
        pulse.waveform = la::Waveform::kSquare;
        pulse.duty = 0.35f;
        pulse.level = 0.35f;
        pulse.fine_cents = -3.0f;
        pulse.velo_sens = 0.35f;
        pulse.tva.time = { 0.004f, 0.6f, 2.5f, 5.0f, 0.12f };
        pulse.tva.level = { 1.0f, 0.5f, 0.2f };
        pulse.tva.sustain = 0.0f;
        pulse.tva_time_kf = 0.35f;
        pulse.tvf.cutoff_hz = 1800.0f;
        pulse.tvf.keyfollow = 0.5f;
        pulse.tvf.velo_octaves = 2.5f;
        pulse.tvf.env_octaves = 1.5f;
        pulse.tvf.env.time = pulse.tva.time;
        pulse.tvf.env.level = pulse.tva.level;
        pulse.tvf.env.sustain = 0.0f;
        pulse.tvf.env_time_kf = 0.35f;
        la::PartialSpec saw = pulse;
        saw.waveform = la::Waveform::kSaw;
        saw.level = 0.22f;
        saw.fine_cents = 3.0f;
        saw.tvf.cutoff_hz = 1400.0f;

        // the glassy top
        la::PartialSpec glass;
        glass.waveform = la::Waveform::kSine;
        glass.level = 0.18f;
        glass.coarse = 12.0f;
        glass.velo_sens = 0.5f;
        glass.tvf.on = false;
        glass.tva.time = { 0.002f, 0.4f, 1.2f, 2.0f, 0.12f };
        glass.tva.level = { 1.0f, 0.4f, 0.15f };
        glass.tva.sustain = 0.0f;
        glass.tva_time_kf = 0.35f;

        la::PatchSpec p;
        p.key_mode = la::KeyMode::kDual;
        p.wheel_vibrato_cents = 0.0f;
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
                patches_[size_t (k)] = patchFor (kFirstKey + k);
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
        bool before (const la::Voice& a, const la::Voice& b) const
        {
            if (!a.active() || !b.active())
                return b.active();
            return keyDown (a) != keyDown (b) ? keyDown (b) : a.level() < b.level();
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
