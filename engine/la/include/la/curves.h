// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// Every control law of the engine, as closed-form formulas (provenance
// class A, see docs/PROVENANCE.md). No lookup tables, no steps: each value
// is computed in float, so a panel sweep never zippers.
//
// Panel scales follow the classic 0..100 (or -50..+50) ranges so a patch
// editor can stay familiar; the engine itself works in seconds, Hz,
// semitones, cents and dB.
#pragma once

#include <algorithm>
#include <cmath>

namespace la::curves {

inline constexpr float kPi = 3.14159265358979323846f;

inline float db_to_gain(float db) noexcept { return std::pow(10.0f, db * 0.05f); }

inline float gain_to_db(float gain) noexcept {
    return 20.0f * std::log10(std::max(gain, 1.0e-9f));
}

inline float semitones_to_ratio(float semitones) noexcept {
    return std::exp2(semitones * (1.0f / 12.0f));
}

inline float midi_to_hz(float note) noexcept {
    return 440.0f * std::exp2((note - 69.0f) * (1.0f / 12.0f));
}

// lo at x01 = 0, hi at x01 = 1, geometric in between.
inline float exp_map(float x01, float lo, float hi) noexcept {
    return lo * std::pow(hi / lo, std::clamp(x01, 0.0f, 1.0f));
}

// Envelope segment time, panel 0..100. 0 is instant; 1..100 runs
// geometrically from 1 ms to 20 s (x10 every ~23 steps).
inline constexpr float kEnvTimeMin = 0.001f;
inline constexpr float kEnvTimeMax = 20.0f;
inline float env_time_seconds(float panel) noexcept {
    if (panel <= 0.0f) return 0.0f;
    return exp_map(panel * 0.01f, kEnvTimeMin, kEnvTimeMax);
}

// LFO rate, panel 0..100: 0.05 Hz .. 30 Hz, geometric.
inline constexpr float kLfoRateMin = 0.05f;
inline constexpr float kLfoRateMax = 30.0f;
inline float lfo_rate_hz(float panel) noexcept {
    return exp_map(panel * 0.01f, kLfoRateMin, kLfoRateMax);
}

// LFO delay, panel 0..100: 0 is none, then 10 ms .. 10 s.
inline float lfo_delay_seconds(float panel) noexcept {
    if (panel <= 0.0f) return 0.0f;
    return exp_map(panel * 0.01f, 0.01f, 10.0f);
}

// Portamento time per glide, panel 0..100: 0 is off, then 5 ms .. 5 s.
inline float porta_time_seconds(float panel) noexcept {
    if (panel <= 0.0f) return 0.0f;
    return exp_map(panel * 0.01f, 0.005f, 5.0f);
}

// Pitch-envelope level, panel -50..+50 -> semitones. A 1.5 power keeps the
// small values fine enough for subtle attacks; full scale is two octaves.
inline constexpr float kPitchEnvRangeSemis = 24.0f;
inline float pitch_env_semitones(float panel) noexcept {
    const float x = std::clamp(panel, -50.0f, 50.0f) / 50.0f;
    const float mag = std::pow(std::abs(x), 1.5f) * kPitchEnvRangeSemis;
    return x < 0.0f ? -mag : mag;
}

// Pitch-modulation depth, panel 0..100 -> cents (peak). Quadratic: the
// first half covers vibrato (up to 150 cents), the top reaches 600 cents.
inline constexpr float kPitchModMaxCents = 600.0f;
inline float pitch_mod_cents(float panel) noexcept {
    const float x = std::clamp(panel, 0.0f, 100.0f) * 0.01f;
    return x * x * kPitchModMaxCents;
}

// Velocity to gain. sens -1..+1; at +1 the softest note sits 40 dB under
// the hardest, at -1 the curve is reversed, at 0 velocity is ignored.
inline constexpr float kVelocityRangeDb = 40.0f;
inline float velocity_gain(float velocity01, float sens) noexcept {
    const float v = std::clamp(velocity01, 0.0f, 1.0f);
    const float s = std::clamp(sens, -1.0f, 1.0f);
    const float db = s >= 0.0f ? -kVelocityRangeDb * s * (1.0f - v)
                               : -kVelocityRangeDb * (-s) * v;
    return db_to_gain(db);
}

// Envelope time keyfollow: kf 0..1; at 1 every octave above C4 halves the
// times, every octave below doubles them.
inline float time_keyfollow_scale(float note, float kf) noexcept {
    return std::exp2(-std::clamp(kf, 0.0f, 1.0f) * (note - 60.0f) * (1.0f / 12.0f));
}

// Level, panel 0..100 -> linear gain (x/100)^2: -6 dB at about 71, -12 dB
// at 50, silence at 0 -- closer to how loudness feels than a linear fader.
inline float level_gain(float panel) noexcept {
    const float x = std::clamp(panel, 0.0f, 100.0f) * 0.01f;
    return x * x;
}

// TVF cutoff, panel 0..100 -> 20 Hz .. 20 kHz, geometric (one octave
// every 10 steps).
inline constexpr float kCutoffMinHz = 20.0f;
inline constexpr float kCutoffMaxHz = 20000.0f;
inline float cutoff_hz(float panel) noexcept {
    return exp_map(panel * 0.01f, kCutoffMinHz, kCutoffMaxHz);
}

// TVF resonance, panel 0..100 -> Q 0.5 .. 20 (geometric). 0.707 sits at 9.
inline float resonance_q(float panel) noexcept {
    return exp_map(panel * 0.01f, 0.5f, 20.0f);
}

// Pulse width, panel 0..100 -> duty 0.5 (square) .. 0.05 (thin pulse),
// geometric, so equal steps sound like equal changes.
inline float pulse_duty(float panel) noexcept {
    return exp_map(panel * 0.01f, 0.5f, 0.05f);
}

// Balance 0..1 between a first and a second source: both at full level in
// the middle, the far side fading out linearly towards the ends.
inline float balance_first(float balance) noexcept {
    return std::min(1.0f, 2.0f * (1.0f - std::clamp(balance, 0.0f, 1.0f)));
}
inline float balance_second(float balance) noexcept {
    return std::min(1.0f, 2.0f * std::clamp(balance, 0.0f, 1.0f));
}

}  // namespace la::curves
