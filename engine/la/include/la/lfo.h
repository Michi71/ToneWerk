// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Tone LFO and pitch envelope.
//
// Lfo: triangle, saw, square or sample-and-hold random, -1..+1, with a
// delay (silence) followed by a linear fade-in. Sync kKey restarts the
// phase at note-on; kFree takes the phase of a free-running clock the
// engine keeps per tone, so all voices of a chord move together.
//
// PitchEnv: L0 --T1--> L1 --T2--> L2 --T3--> sustain ...key off... --T4--> end,
// in semitones, linear (pitch is already logarithmic).
#pragma once

#include <cmath>
#include <cstdint>

#include "la/envelope.h"

namespace la {

enum class LfoWave : std::uint8_t { kTriangle = 0, kSaw = 1, kSquare = 2, kRandom = 3 };
enum class LfoSync : std::uint8_t { kFree = 0, kKey = 1 };

struct LfoSpec {
    LfoWave wave = LfoWave::kTriangle;
    float rate_hz = 5.0f;
    float delay_s = 0.0f;   // silence after note-on
    float fade_s = 0.0f;    // linear fade-in after the delay
    LfoSync sync = LfoSync::kKey;
};

class Lfo {
public:
    void prepare(float sample_rate) noexcept { sr_ = sample_rate; }

    void note_on(const LfoSpec& spec, float free_phase, std::uint32_t seed) noexcept {
        spec_ = spec;
        phase_ = spec.sync == LfoSync::kKey ? 0.0f : wrap(free_phase);
        inc_ = spec.rate_hz / sr_;
        delay_left_ = std::lround(static_cast<double>(spec.delay_s) * sr_);
        fade_len_ = std::lround(static_cast<double>(spec.fade_s) * sr_);
        fade_pos_ = 0;
        rng_ = seed != 0 ? seed : 0x9E3779B9u;
        held_ = random();
    }

    float next() noexcept {
        const float v = shape();
        phase_ += inc_;
        if (phase_ >= 1.0f) {
            phase_ -= 1.0f;
            if (spec_.wave == LfoWave::kRandom) held_ = random();
        }
        if (delay_left_ > 0) {
            --delay_left_;
            return 0.0f;
        }
        if (fade_pos_ < fade_len_) {
            const float g = static_cast<float>(fade_pos_) / static_cast<float>(fade_len_);
            ++fade_pos_;
            return v * g;
        }
        return v;
    }

    float phase() const noexcept { return phase_; }

    static float wrap(float p) noexcept { return p - std::floor(p); }

private:
    float shape() const noexcept {
        switch (spec_.wave) {
            case LfoWave::kTriangle: {
                // 0 at phase 0, rising to +1 at 1/4, -1 at 3/4.
                const float t = wrap(phase_ + 0.25f);
                return 1.0f - 4.0f * std::abs(t - 0.5f);
            }
            case LfoWave::kSaw: return 2.0f * phase_ - 1.0f;
            case LfoWave::kSquare: return phase_ < 0.5f ? 1.0f : -1.0f;
            case LfoWave::kRandom: return held_;
        }
        return 0.0f;
    }

    float random() noexcept {   // xorshift32, uniform -1..+1
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }

    LfoSpec spec_{};
    float sr_ = 48000.0f;
    float phase_ = 0.0f;
    float inc_ = 0.0f;
    long delay_left_ = 0;
    long fade_len_ = 0;
    long fade_pos_ = 0;
    std::uint32_t rng_ = 0x9E3779B9u;
    float held_ = 0.0f;
};

struct PitchEnvSpec {
    float l0 = 0.0f, l1 = 0.0f, l2 = 0.0f, sustain = 0.0f, end = 0.0f;   // semitones
    float t1 = 0.0f, t2 = 0.0f, t3 = 0.0f, t4 = 0.0f;                    // seconds
};

class PitchEnv {
public:
    void prepare(float sample_rate) noexcept { env_.prepare(sample_rate); }

    // depth scales every level (velocity sensitivity, per-note amount).
    void note_on(const PitchEnvSpec& s, float time_scale = 1.0f, float depth = 1.0f) noexcept {
        EnvSpec e;
        e.start = s.l0;
        e.level = {s.l1, s.l2, s.sustain};
        e.sustain = s.sustain;
        e.end = s.end;
        e.time = {s.t1, s.t2, s.t3, 0.0f, s.t4};
        e.decibel_falls = false;
        e.free_on_silent_sustain = false;
        depth_ = depth;
        env_.note_on(e, time_scale);
    }

    void note_off() noexcept { env_.note_off(); }
    float next() noexcept { return env_.next() * depth_; }

private:
    Envelope env_;
    float depth_ = 1.0f;
};

}  // namespace la
