// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Zero-delay-feedback state-variable filter (trapezoidal integration, as
// published by A. Simper / Cytomic). Stable under audio-rate modulation;
// lowpass, bandpass and highpass outputs from one state. Class A.
#pragma once

#include <algorithm>
#include <cmath>

#include "la/curves.h"

namespace la {

class Svf {
public:
    struct Out {
        float low, band, high;
    };

    void prepare(float sample_rate) noexcept { sr_ = sample_rate; }
    void reset() noexcept { ic1_ = ic2_ = 0.0f; }

    // cutoff in Hz (clamped below Nyquist), q > 0 (0.707 = Butterworth).
    void set(float cutoff_hz, float q) noexcept {
        const float fc = std::clamp(cutoff_hz, 5.0f, 0.49f * sr_);
        const float g = std::tan(curves::kPi * fc / sr_);
        const float k = 1.0f / std::max(q, 0.05f);
        a1_ = 1.0f / (1.0f + g * (g + k));
        a2_ = g * a1_;
        a3_ = g * a2_;
        k_ = k;
    }

    Out process(float x) noexcept {
        const float v3 = x - ic2_;
        const float v1 = a1_ * ic1_ + a2_ * v3;
        const float v2 = ic2_ + a2_ * ic1_ + a3_ * v3;
        ic1_ = 2.0f * v1 - ic1_;
        ic2_ = 2.0f * v2 - ic2_;
        return {v2, v1, x - k_ * v1 - v2};
    }

    float lowpass(float x) noexcept { return process(x).low; }

private:
    float sr_ = 48000.0f;
    float a1_ = 1.0f, a2_ = 0.0f, a3_ = 0.0f, k_ = 1.414f;
    float ic1_ = 0.0f, ic2_ = 0.0f;
};

}  // namespace la
