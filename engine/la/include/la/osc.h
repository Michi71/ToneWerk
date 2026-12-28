// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Band-limited oscillator: saw and variable-duty pulse with two-sample
// PolyBLEP corrections at every discontinuity, plus a pure sine.
// Provenance class A (textbook PolyBLEP, Välimäki et al.).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "la/curves.h"

namespace la {

enum class Waveform : std::uint8_t { kSaw = 0, kSquare = 1, kSine = 2 };

// Correction for a unit step at phase 0; t in [0, 1), dt = phase increment.
inline float poly_blep(float t, float dt) noexcept {
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

class Oscillator {
public:
    void reset(float phase = 0.0f) noexcept { phase_ = phase - std::floor(phase); }

    // inc: cycles per sample (< 0.5). duty: pulse high time, 0..1 (square only).
    float next(Waveform w, float inc, float duty = 0.5f) noexcept {
        const float t = phase_;
        float out = 0.0f;
        switch (w) {
            case Waveform::kSaw:
                out = 2.0f * t - 1.0f - poly_blep(t, inc);
                break;
            case Waveform::kSquare: {
                const float d = std::clamp(duty, 0.02f, 0.98f);
                out = t < d ? 1.0f : -1.0f;
                out += poly_blep(t, inc);
                float t2 = t + 1.0f - d;
                t2 -= std::floor(t2);
                out -= poly_blep(t2, inc);
                out -= 2.0f * d - 1.0f;   // remove the DC of an asymmetric pulse
                break;
            }
            case Waveform::kSine:
                out = std::sin(2.0f * curves::kPi * t);
                break;
        }
        phase_ += inc;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        return out;
    }

    float phase() const noexcept { return phase_; }

private:
    float phase_ = 0.0f;
};

// Naive (aliasing) reference, used by the tests only.
inline float naive_saw(float t) noexcept { return 2.0f * t - 1.0f; }

}  // namespace la
