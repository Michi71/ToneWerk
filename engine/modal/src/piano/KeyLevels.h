// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
// KeyLevels.h - ToneWerk's level correction for each key of OpenPiano's grand (not part of OpenPiano)
#pragma once

#include <array>

namespace openpiano::piano
{
// [dB] A0 to C8, on top of the voicing in ModalPiano::addString(), which has a point every third key only and leaves jumps of
// up to 14 dB within four semitones (A3 against C sharp 3). Fitted so that the loudness of the first second (K-weighted) follows a
// smooth curve: the mean of ToneWerk's two sampled grands and its upright. Mean of the Low, Medium and High quality at the
// velocities 50 and 100. It belongs to the voicing of OpenPianofull 23ee2ca: fit it again when that changes (the test "The
// modal piano's keys are even").
inline constexpr std::array<double, 88> kKeyLevelDb {
    -5.3, -5.7, -4.5, -7.2, -5.4, -6.0, -6.8, -5.6, -6.2, -5.2, -7.9, -3.4,
    -2.4, -1.5, -1.3, -6.4, -0.8, 1.5, 0.7, -3.2, -3.0, -7.1, -6.3, -2.7,
    -1.0, -4.2, -7.1, -9.5, -10.4, -9.0, -9.9, -5.9, -3.5, -2.1, 0.7, 6.9,
    9.8, 7.7, 5.7, 2.4, 4.2, 7.2, 7.6, 6.0, 5.3, 2.2, 3.4, 8.0,
    6.9, 5.7, 4.3, 6.0, 5.0, 0.4, 6.1, 2.7, 2.9, -4.7, -5.9, -4.7,
    -0.9, -3.6, -6.7, -0.9, -3.6, 4.0, 0.9, 0.5, -1.9, -2.0, -2.0, 0.6,
    -5.0, -3.4, -3.9, -3.0, -1.3, -1.2, 4.5, 5.9, 1.8, 3.3, -2.6, -7.7,
    -10.4, -9.0, -5.7, -2.9
};
} // namespace openpiano::piano
