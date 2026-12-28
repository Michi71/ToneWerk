// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// SPDX-FileCopyrightText: 2026 jhordies
#include "InstrumentVoice.h"

#include "Parameters.h"

#include <cmath>
#include <utility>

namespace tw
{
InstrumentVoice::InstrumentVoice (const VoiceConfig& config) : config_ (config)
{
    const auto& inst = instrument (config.instrument);
    engines::Setup setup;
    setup.preset = inst.preset;
    setup.voicing = config.voicing;
    setup.trimDb = inst.trimDb;
    setup.maxVoices = config.maxVoices;
    setup.quality = config.quality;
    setup.customBoardFTop    = config.customBoardFTop;
    setup.customStringFMax   = config.customStringFMax;
    setup.customHorizontal   = config.customHorizontal;
    setup.customLongitudinal = config.customLongitudinal;
    setup.customDuplex       = config.customDuplex;
    setup.customOversampling = config.customOversampling;
    setup.customFarEnd       = config.customFarEnd;
    setup.strikeScatter = false; // the strike variation is the plugin's Humanize, for every instrument
    std::string err;
    engine_ = engines::createEngine (inst.family, setup, &err);
    if (engine_ == nullptr)
        status_ = "Not available (" + juce::String (err) + ")";
}

int InstrumentVoice::latencyFor (double hostRate)
{
    const double lowestRatio = juce::jmin (1.0, kCalibrationRate / hostRate) * std::exp2 (-kMaxTuneCents / 1200.0);
    return int (std::ceil (Resampler::kHalfTaps / lowestRatio));
}

void InstrumentVoice::delay (float* x, int n)
{
    if (pad_.empty())
        return;
    for (int i = 0; i < n; ++i)
    {
        std::swap (x[i], pad_[padAt_]);
        if (++padAt_ == pad_.size())
            padAt_ = 0;
    }
}

void InstrumentVoice::delayStereo (float* left, float* right, int n)
{
    if (pad_.empty())
        return;
    for (int i = 0; i < n; ++i)
    {
        std::swap (left[i],  pad_[padAt_]);
        std::swap (right[i], padRight_[padAt_]);
        if (++padAt_ == pad_.size())
            padAt_ = 0;
    }
}

void InstrumentVoice::prepare (double hostRate, int maxFrames, int latencyFrames)
{
    pad_.clear();
    padAt_ = 0;
    hostRate_ = hostRate;
    maxFrames_ = juce::jmax (1, maxFrames);
    if (engine_ == nullptr)
        return;
    engineRate_ = engine_->rateFor (hostRate_);
    engine_->prepare (engineRate_, maxFrames_);
    // the tuning rides on the rate conversion: reading the engine's output faster raises every pitch (and shortens the
    // decay by the same 6 % at most); a hybrid voice, at the host rate otherwise, gets the resampler for it
    const double ratio = engineRate_ / hostRate_ * std::exp2 (double (config_.tuneCents) / 1200.0);
    resample_ = std::abs (ratio - 1.0) > 1e-9;
    if (resample_)
        resampler_.prepare (ratio, maxFrames_);
    pad_.assign (size_t (juce::jmax (0, int (std::lround (double (latencyFrames) - ownLatency())))), 0.0f);
    padRight_.assign (pad_.size(), 0.0f); // right-channel pad for stereo engines, same length as left

    const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    const auto rate = juce::String (engineRate_ / 1000.0, 1) + " kHz";
    switch (instrument (config_.instrument).family)
    {
        case engines::Family::Tines:
            status_ = "Physical model" + dot + "Rhodes" + dot + rate;
            break;
        case engines::Family::Reeds:
            status_ = "Physical model" + dot + "reed piano" + dot + rate;
            break;
        case engines::Family::Hybrid:
            status_ = "Hybrid: sampled attack, computed modes" + dot + rate;
            break;
        case engines::Family::Modal:
            status_ = "Physical model" + dot + "modal piano" + dot + rate;
            break;
        case engines::Family::LA:
            status_ = "LA: sampled attack, synthesised body" + dot + rate;
            break;
    }
}

bool InstrumentVoice::finite (const float* x, int n) const
{
    float sum = 0.0f;
    for (int i = 0; i < n; ++i)
        sum += x[i] * 0.0f; // NaN or inf times 0 is NaN
    return sum == sum;
}

// A non-finite sample must never reach the effect chain and the host (it breaks the delay and the limiter for good, and a
// host may crash on it): the voice falls silent instead. The voicing guards (adapters) keep the engines finite; this is the
// last line.
void InstrumentVoice::render (float* left, float* right, int n)
{
    jassert (n <= maxFrames_);
    if (engine_ == nullptr || failed())
    {
        juce::FloatVectorOperations::clear (left, n);
        juce::FloatVectorOperations::clear (right, n);
        return;
    }
    if (!resample_)
    {
        if (engine_->isStereo())
        {
            engine_->processStereo (left, right, n);
            if (!finite (left, n) || !finite (right, n))
            {
                failed_.store (true);
                juce::FloatVectorOperations::clear (left, n);
                juce::FloatVectorOperations::clear (right, n);
                return;
            }
            delayStereo (left, right, n);
        }
        else
        {
            engine_->process (left, n);
            if (!finite (left, n))
            {
                failed_.store (true);
                juce::FloatVectorOperations::clear (left, n);
            }
            delay (left, n);
            juce::FloatVectorOperations::copy (right, left, n);
        }
        return;
    }
    if (const int m = resampler_.inputNeeded (n); m > 0)
    {
        if (engine_->isStereo())
        {
            engine_->processStereo (resampler_.writeLeft(), resampler_.writeRight(), m);
            if (!finite (resampler_.writeLeft(), m) || !finite (resampler_.writeRight(), m))
            {
                failed_.store (true);
                juce::FloatVectorOperations::clear (left, n);
                juce::FloatVectorOperations::clear (right, n);
                return;
            }
        }
        else
        {
            float* in = resampler_.writeLeft();
            engine_->process (in, m);
            if (!finite (in, m))
            {
                failed_.store (true);
                juce::FloatVectorOperations::clear (left, n);
                juce::FloatVectorOperations::clear (right, n);
                return;
            }
            juce::FloatVectorOperations::copy (resampler_.writeRight(), in, m);
        }
        resampler_.appended (m);
    }
    resampler_.process (left, right, n);
    if (!pad_.empty())
    {
        if (engine_->isStereo())
            delayStereo (left, right, n);
        else
        {
            delay (left, n);
            juce::FloatVectorOperations::copy (right, left, n);
        }
    }
}
} // namespace tw
