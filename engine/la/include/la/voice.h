// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// A patch and the voice that plays it. A patch holds an Upper and a Lower
// tone; the key mode decides which of them a key plays:
//   kWhole  Upper only
//   kDual   Upper and Lower layered, mixed by tone_balance
//   kSplit  Lower below split_point, Upper from split_point up
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "la/curves.h"
#include "la/tone.h"

namespace la {

enum class KeyMode : std::uint8_t { kWhole = 0, kDual = 1, kSplit = 2 };

inline constexpr std::size_t kUpper = 0;
inline constexpr std::size_t kLower = 1;

struct PatchSpec {
    std::array<ToneSpec, 2> tone{};       // [kUpper], [kLower]
    KeyMode key_mode = KeyMode::kWhole;
    int split_point = 60;                 // first key of the Upper in kSplit
    float tone_balance = 0.5f;            // kDual: 0 = Lower only, 1 = Upper only
    float bend_range = 2.0f;              // semitones
    bool portamento = false;
    float porta_time_s = 0.0f;
    float wheel_vibrato_cents = 50.0f;    // at full modulation wheel, through LFO 1
    float at_vibrato_cents = 0.0f;        // at full aftertouch, through LFO 1
};

// Which tones a key sounds in a patch.
constexpr std::array<bool, 2> tones_for_key(const PatchSpec& p, int note) noexcept {
    switch (p.key_mode) {
        case KeyMode::kWhole: return {true, false};
        case KeyMode::kDual: return {true, true};
        case KeyMode::kSplit: return {note >= p.split_point, note < p.split_point};
    }
    return {true, false};
}

struct Controllers {
    float bend = 0.0f;        // -1..+1
    float wheel = 0.0f;       // 0..1
    float aftertouch = 0.0f;  // 0..1
    float tune_cents = 0.0f;  // the whole instrument (tuning to a band), every partial alike
};

class Voice {
public:
    // A stolen voice fades out over this time before the new note starts.
    static constexpr float kStealSeconds = 0.003f;

    void prepare(float sample_rate) noexcept {
        sr_ = sample_rate;
        for (auto& t : tones_) t.prepare(sample_rate);
        fade_left_ = 0;
    }

    // Takes over a sounding voice: fade, then note_on with these arguments.
    void steal(const PatchSpec* patch, int note, float velocity01, float start_note,
               const std::array<std::array<float, kNumLfos>, 2>& free_phase,
               std::uint32_t seed, std::uint64_t age, const SampleBank* bank) noexcept {
        pending_ = {patch, note, velocity01, start_note, free_phase, seed, age, bank};
        fade_len_ = std::max(1L, std::lround(static_cast<double>(kStealSeconds) * sr_));
        fade_left_ = fade_len_;
        pending_off_ = false;
        note_ = note;
        age_ = age;
        held_ = true;
        sustained_ = false;
    }

    // Live edit of a sounding voice (see Tone::update).
    void update(const PatchSpec& patch) noexcept {
        if (fade_left_ > 0) return;
        for (std::size_t t = 0; t < 2; ++t) tones_[t].update(patch.tone[t]);
        set_patch_gains(patch);
    }

    void note_on(const PatchSpec& patch, int note, float velocity01, float start_note,
                 const std::array<std::array<float, kNumLfos>, 2>& free_phase,
                 std::uint32_t seed, std::uint64_t age, const SampleBank* bank = nullptr) noexcept {
        const auto use = tones_for_key(patch, note);
        const float glide = patch.portamento ? patch.porta_time_s : 0.0f;
        for (std::size_t t = 0; t < 2; ++t) {
            if (use[t])
                tones_[t].note_on(patch.tone[t], static_cast<float>(note), velocity01, start_note,
                                  glide, free_phase[t], seed + static_cast<std::uint32_t>(t) * 7919u, bank);
            else
                tones_[t].kill();
        }
        set_patch_gains(patch);
        fade_left_ = 0;
        note_ = note;
        age_ = age;
        held_ = true;
        sustained_ = false;
    }

    void note_off() noexcept {
        held_ = false;
        sustained_ = false;
        if (fade_left_ > 0) {   // the new note has not started yet
            pending_off_ = true;
            return;
        }
        for (auto& t : tones_) t.note_off();
    }

    void kill() noexcept {
        for (auto& t : tones_) t.kill();
        held_ = false;
        sustained_ = false;
        fade_left_ = 0;
    }

    // Adds n samples to out.
    void render_add(float* out, int n, const Controllers& c) noexcept {
        const float bend = c.bend * bend_range_;
        const float vib = c.wheel * wheel_cents_ + c.aftertouch * at_cents_;
        for (int i = 0; i < n; ++i) {
            float s = 0.0f;
            if (tones_[kUpper].active()) s += gain_[kUpper] * tones_[kUpper].next(bend, vib, c.tune_cents);
            if (tones_[kLower].active()) s += gain_[kLower] * tones_[kLower].next(bend, vib, c.tune_cents);
            if (fade_left_ > 0) {
                s *= static_cast<float>(fade_left_) / static_cast<float>(fade_len_);
                if (--fade_left_ == 0) start_pending();
            }
            out[i] += s;
        }
    }

    bool active() const noexcept {
        return fade_left_ > 0 || tones_[kUpper].active() || tones_[kLower].active();
    }
    bool releasing() const noexcept {
        return !held_ && !sustained_ && active();
    }
    bool tone_active(std::size_t t) const noexcept { return tones_[t].active(); }
    float level() const noexcept { return tones_[kUpper].level() + tones_[kLower].level(); }
    int note() const noexcept { return note_; }
    std::uint64_t age() const noexcept { return age_; }
    bool held() const noexcept { return held_; }
    bool sustained() const noexcept { return sustained_; }
    void set_sustained() noexcept { held_ = false; sustained_ = true; }

private:
    struct Pending {
        const PatchSpec* patch = nullptr;
        int note = 60;
        float velocity = 1.0f;
        float start_note = 60.0f;
        std::array<std::array<float, kNumLfos>, 2> free_phase{};
        std::uint32_t seed = 0;
        std::uint64_t age = 0;
        const SampleBank* bank = nullptr;
    };

    void set_patch_gains(const PatchSpec& patch) noexcept {
        const bool dual = patch.key_mode == KeyMode::kDual;
        gain_[kUpper] = dual ? curves::balance_second(patch.tone_balance) : 1.0f;
        gain_[kLower] = dual ? curves::balance_first(patch.tone_balance) : 1.0f;
        bend_range_ = patch.bend_range;
        wheel_cents_ = patch.wheel_vibrato_cents;
        at_cents_ = patch.at_vibrato_cents;
    }

    void start_pending() noexcept {
        const Pending p = pending_;
        const bool off = pending_off_;
        if (p.patch == nullptr) return;
        note_on(*p.patch, p.note, p.velocity, p.start_note, p.free_phase, p.seed, p.age, p.bank);
        if (off) note_off();
    }

    std::array<Tone, 2> tones_{};
    Pending pending_{};
    float sr_ = 48000.0f;
    long fade_len_ = 1;
    long fade_left_ = 0;
    bool pending_off_ = false;
    std::array<float, 2> gain_{1.0f, 1.0f};
    float bend_range_ = 2.0f;
    float wheel_cents_ = 0.0f;
    float at_cents_ = 0.0f;
    int note_ = -1;
    std::uint64_t age_ = 0;
    bool held_ = false;
    bool sustained_ = false;
};

}  // namespace la
