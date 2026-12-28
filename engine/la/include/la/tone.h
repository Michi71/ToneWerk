// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// A tone: two partials joined by a structure, three LFOs, one pitch
// envelope and the glide. Upper and Lower of a patch are each one tone.
#pragma once

#include <array>
#include <cstdint>

#include "la/curves.h"
#include "la/lfo.h"
#include "la/partial.h"
#include "la/structure.h"

namespace la {

struct ToneSpec {
    int structure = 1;               // 1..7
    bool ring_override = false;      // false: the structure decides (0 or 1)
    float ring_mix = 0.0f;           // used when ring_override, 0..1
    float balance = 0.5f;            // partial balance, 0 = P1 only, 1 = P2 only
    std::array<bool, 2> partial_on{true, true};
    std::array<PartialSpec, 2> partial{};
    std::array<LfoSpec, kNumLfos> lfo{};
    PitchEnvSpec penv{};
    float penv_time_kf = 0.0f;       // 0..1
    float penv_velo = 0.0f;          // 0..1: soft notes get less pitch envelope
    float level = 1.0f;
    float key_shift = 0.0f;          // semitones
    float fine_cents = 0.0f;
};

class Tone {
public:
    void prepare(float sample_rate) noexcept {
        sr_ = sample_rate;
        for (auto& p : partials_) p.prepare(sample_rate);
        for (auto& l : lfos_) l.prepare(sample_rate);
        penv_.prepare(sample_rate);
    }

    // start_note is where a glide begins (== note when there is no glide).
    void note_on(const ToneSpec& spec, float note, float velocity01, float start_note,
                 float glide_seconds, const std::array<float, kNumLfos>& free_phase,
                 std::uint32_t seed, const SampleBank* bank = nullptr) noexcept {
        spec_ = spec;
        const Structure& s = structure(spec.structure);
        ring_mix_ = spec.ring_override ? spec.ring_mix : classic_ring_mix(s);
        g1_ = curves::balance_first(spec.balance);
        g2_ = curves::balance_second(spec.balance);

        const float target = note + spec.key_shift;
        glide_note_ = start_note + spec.key_shift;
        const long n = std::lround(static_cast<double>(glide_seconds) * sr_);
        glide_left_ = (n > 0 && std::abs(glide_note_ - target) > 1.0e-4f) ? n : 0;
        glide_step_ = glide_left_ > 0 ? (target - glide_note_) / static_cast<float>(n) : 0.0f;
        if (glide_left_ == 0) glide_note_ = target;
        target_note_ = target;

        for (std::size_t i = 0; i < lfos_.size(); ++i)
            lfos_[i].note_on(spec.lfo[i], free_phase[i], seed * static_cast<std::uint32_t>(i + 1) + 1u);

        const float penv_depth = 1.0f - spec.penv_velo * (1.0f - velocity01);
        penv_.note_on(spec.penv, curves::time_keyfollow_scale(note, spec.penv_time_kf), penv_depth);

        for (std::size_t i = 0; i < partials_.size(); ++i) {
            const bool pcm = (i == 0 ? s.p1 : s.p2) == PartialType::kPcm;
            if (spec.partial_on[i]) partials_[i].note_on(spec.partial[i], target, velocity01, bank, pcm);
            else partials_[i].kill();
        }
        active_ = true;
    }

    void note_off() noexcept {
        for (auto& p : partials_) p.note_off();
        penv_.note_off();
    }

    // Live edit: ring mix, balance, level, fine tune and the partials. The
    // structure, the LFOs, the pitch envelope and the key shift stay as they
    // were at note-on.
    void update(const ToneSpec& spec) noexcept {
        if (!active_) return;
        const int structure_now = spec_.structure;
        const float key_shift = spec_.key_shift;
        const auto partial_on = spec_.partial_on;
        const auto lfo = spec_.lfo;
        const auto penv = spec_.penv;
        spec_ = spec;
        spec_.structure = structure_now;
        spec_.key_shift = key_shift;
        spec_.partial_on = partial_on;
        spec_.lfo = lfo;
        spec_.penv = penv;
        ring_mix_ = spec.ring_override ? spec.ring_mix : classic_ring_mix(structure(structure_now));
        g1_ = curves::balance_first(spec.balance);
        g2_ = curves::balance_second(spec.balance);
        for (std::size_t i = 0; i < partials_.size(); ++i)
            if (partial_on[i]) partials_[i].update(spec.partial[i]);
    }

    void kill() noexcept {
        for (auto& p : partials_) p.kill();
        active_ = false;
    }

    // vibrato_cents: wheel / aftertouch vibrato depth, applied through LFO 1.
    // tune_cents: the whole instrument's tuning, added to every partial.
    float next(float bend_semis, float vibrato_cents, float tune_cents = 0.0f) noexcept {
        if (!active_) return 0.0f;

        PartialFrame f;
        for (std::size_t i = 0; i < lfos_.size(); ++i) f.lfo[i] = lfos_[i].next();
        f.pitch_env_semis = penv_.next();
        f.bend_semis = bend_semis;
        f.tune_cents = tune_cents;
        f.vibrato_cents = vibrato_cents * f.lfo[0];
        if (glide_left_ > 0) {
            glide_note_ += glide_step_;
            if (--glide_left_ == 0) glide_note_ = target_note_;
        }
        f.note = glide_note_ + spec_.fine_cents * 0.01f;

        const float p1 = spec_.partial_on[0] ? g1_ * partials_[0].next(f) : 0.0f;
        const float p2 = spec_.partial_on[1] ? g2_ * partials_[1].next(f) : 0.0f;

        if (partials_[0].done() && partials_[1].done()) active_ = false;
        return combine(p1, p2, ring_mix_) * spec_.level;
    }

    bool active() const noexcept { return active_; }
    bool releasing() const noexcept {
        return active_ && (partials_[0].done() || partials_[0].releasing())
                       && (partials_[1].done() || partials_[1].releasing());
    }
    float level() const noexcept { return partials_[0].level() + partials_[1].level(); }

private:
    ToneSpec spec_{};
    std::array<Partial, 2> partials_{};
    std::array<Lfo, kNumLfos> lfos_{};
    PitchEnv penv_;
    float sr_ = 48000.0f;
    float ring_mix_ = 0.0f;
    float g1_ = 1.0f, g2_ = 1.0f;
    float glide_note_ = 60.0f, target_note_ = 60.0f, glide_step_ = 0.0f;
    long glide_left_ = 0;
    bool active_ = false;
};

}  // namespace la
