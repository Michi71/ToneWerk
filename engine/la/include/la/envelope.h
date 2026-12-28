// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The five-time LA envelope: T1..T4 run through L1, L2, L3 to the sustain
// level, the key holds it, T5 runs to the end level after key-off.
//
//   start --T1--> L1 --T2--> L2 --T3--> L3 --T4--> sustain ...key off... --T5--> end
//
// Times are in seconds and computed per sample from the host rate, so the
// envelope is rate-independent. Rising segments are linear in amplitude;
// falling segments can run linear in dB (natural decays for the TVA) or
// linear in value (TVF, pitch).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace la {

struct EnvSpec {
    std::array<float, 5> time{0.005f, 0.2f, 0.3f, 0.5f, 0.3f};   // T1..T5, seconds
    std::array<float, 3> level{1.0f, 0.8f, 0.7f};                 // L1..L3
    float sustain = 0.6f;
    float end = 0.0f;
    float start = 0.0f;              // value at note-on
    bool decibel_falls = false;      // falling segments linear in dB
    bool free_on_silent_sustain = false;  // a sustain of 0 ends the envelope
};

class Envelope {
public:
    enum class Stage : std::uint8_t {
        kIdle, kSeg1, kSeg2, kSeg3, kSeg4, kSustain, kRelease, kEnd
    };

    // Floor of the dB-linear falls: -100 dBFS.
    static constexpr float kLogFloor = 1.0e-5f;

    void prepare(float sample_rate) noexcept { sr_ = sample_rate; }

    void note_on(const EnvSpec& spec, float time_scale = 1.0f) noexcept {
        spec_ = spec;
        scale_ = std::max(time_scale, 0.0f);
        value_ = spec.start;
        enter(Stage::kSeg1);
    }

    void note_off() noexcept {
        if (stage_ == Stage::kIdle || stage_ == Stage::kRelease || stage_ == Stage::kEnd)
            return;
        enter(Stage::kRelease);
    }

    void reset() noexcept {
        stage_ = Stage::kIdle;
        value_ = 0.0f;
        remaining_ = 0;
    }

    float next() noexcept {
        if (remaining_ > 0) {
            if (log_) {
                log_value_ += step_;
                value_ = std::exp(log_value_);
            } else {
                value_ += step_;
            }
            if (--remaining_ == 0) {
                value_ = target_;
                enter(following(stage_));
            }
        }
        return value_;
    }

    float value() const noexcept { return value_; }
    Stage stage() const noexcept { return stage_; }
    bool done() const noexcept { return stage_ == Stage::kIdle || stage_ == Stage::kEnd; }
    bool releasing() const noexcept { return stage_ == Stage::kRelease; }

private:
    static Stage following(Stage s) noexcept {
        switch (s) {
            case Stage::kSeg1: return Stage::kSeg2;
            case Stage::kSeg2: return Stage::kSeg3;
            case Stage::kSeg3: return Stage::kSeg4;
            case Stage::kSeg4: return Stage::kSustain;
            case Stage::kRelease: return Stage::kEnd;
            case Stage::kIdle:
            case Stage::kSustain:
            case Stage::kEnd: return s;
        }
        return s;
    }

    void enter(Stage st) noexcept {
        for (;;) {
            stage_ = st;
            remaining_ = 0;
            float target = 0.0f;
            float seconds = 0.0f;
            switch (st) {
                case Stage::kSeg1: target = spec_.level[0]; seconds = spec_.time[0]; break;
                case Stage::kSeg2: target = spec_.level[1]; seconds = spec_.time[1]; break;
                case Stage::kSeg3: target = spec_.level[2]; seconds = spec_.time[2]; break;
                case Stage::kSeg4: target = spec_.sustain;  seconds = spec_.time[3]; break;
                case Stage::kRelease: target = spec_.end;   seconds = spec_.time[4]; break;
                case Stage::kSustain:
                    if (spec_.free_on_silent_sustain && value_ <= 0.0f && spec_.end <= 0.0f) {
                        stage_ = Stage::kIdle;
                        value_ = 0.0f;
                    }
                    return;
                case Stage::kEnd:
                    value_ = spec_.end;
                    if (spec_.free_on_silent_sustain && spec_.end <= 0.0f) stage_ = Stage::kIdle;
                    return;
                case Stage::kIdle:
                    return;
            }
            const long n = std::lround(static_cast<double>(seconds) * scale_ * sr_);
            if (n <= 0) {
                value_ = target;
                st = following(st);
                continue;
            }
            begin_segment(target, n);
            return;
        }
    }

    void begin_segment(float target, long n) noexcept {
        target_ = target;
        remaining_ = n;
        log_ = spec_.decibel_falls && target < value_;
        if (log_) {
            log_value_ = std::log(std::max(value_, kLogFloor));
            step_ = (std::log(std::max(target, kLogFloor)) - log_value_) / static_cast<float>(n);
        } else {
            step_ = (target - value_) / static_cast<float>(n);
        }
    }

    EnvSpec spec_{};
    float sr_ = 48000.0f;
    float scale_ = 1.0f;
    Stage stage_ = Stage::kIdle;
    float value_ = 0.0f;
    float target_ = 0.0f;
    float step_ = 0.0f;
    float log_value_ = 0.0f;
    long remaining_ = 0;
    bool log_ = false;
};

}  // namespace la
