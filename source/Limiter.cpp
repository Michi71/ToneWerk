// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
#include "Limiter.h"

#include <algorithm>
#include <cmath>

namespace tw
{
void Limiter::prepare (double sampleRate)
{
    attack_ = float (1.0 - std::exp (-1.0 / (kAttackMs * 1e-3 * sampleRate)));
    release_ = float (1.0 - std::exp (-1.0 / (kReleaseMs * 1e-3 * sampleRate)));
    reset();
}

void Limiter::process (float* left, float* right, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const float peak = std::max (std::abs (left[i]), right != nullptr ? std::abs (right[i]) : 0.0f);
        const float target = peak > kThreshold ? kThreshold / peak : 1.0f;
        if (target < gain_)
            gain_ += attack_ * (target - gain_);
        else
        {
            gain_ += release_ * (target - gain_);
            if (gain_ > 1.0f - 1e-6f)
                gain_ = 1.0f; // recovered: bit-transparent again
        }
        if (gain_ < 1.0f)
        {
            minGain_ = std::min (minGain_, gain_);
            left[i] *= gain_;
            if (right != nullptr)
                right[i] *= gain_;
        }
    }
}

static inline float softClip (float x)
{
    constexpr float t = 0.9f, range = 1.0f - t;
    const float a = std::fabs (x);
    if (a <= t)
        return x;
    const float y = t + range * std::tanh ((a - t) / range);
    return x < 0.0f ? -y : y;
}

void Limiter::processAll (float* left, float* right, int n,
                          juce::SmoothedValue<float>& volumeGain,
                          float& peakLeft, float& peakRight)
{
    peakLeft = peakRight = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        // volume gain (SmoothedValue advances one step per sample)
        const float g = volumeGain.getNextValue();
        float l = left[i] * g;
        float r = right != nullptr ? right[i] * g : 0.0f;

        // limiter
        const float peak = right != nullptr ? std::max (std::abs (l), std::abs (r)) : std::abs (l);
        const float target = peak > kThreshold ? kThreshold / peak : 1.0f;
        if (target < gain_)
            gain_ += attack_ * (target - gain_);
        else
        {
            gain_ += release_ * (target - gain_);
            if (gain_ > 1.0f - 1e-6f)
                gain_ = 1.0f;
        }
        if (gain_ < 1.0f)
        {
            minGain_ = std::min (minGain_, gain_);
            l *= gain_;
            r *= gain_;
        }

        // soft clip + peak meter
        l = softClip (l);
        peakLeft = std::max (peakLeft, std::abs (l));
        left[i] = l;
        if (right != nullptr)
        {
            r = softClip (r);
            peakRight = std::max (peakRight, std::abs (r));
            right[i] = r;
        }
    }
    if (right == nullptr)
        peakRight = peakLeft;
}
} // namespace tw
