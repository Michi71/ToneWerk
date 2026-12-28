// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// The seven LA structures: which kind of partial each slot holds and how the
// two are combined. Topology after the published D-50 Owner's Manual
// (Advanced Course, structure diagrams) -- provenance class E, see
// docs/PROVENANCE.md.
//
//   Str  P1  P2  classic output
//    1   S   S   P1 + P2
//    2   S   S   P1 + ring(P1, P2)
//    3   P   S   P1 + P2
//    4   P   S   P1 + ring(P1, P2)
//    5   S   P   P1 + ring(P1, P2)
//    6   P   P   P1 + P2
//    7   P   P   P1 + ring(P1, P2)
//
// In a ring structure P2 is never heard on its own. Donald D500 generalises
// this with a continuous ring mix m: out = P1 + (1 - m) * P2 + m * P1 * P2,
// so m = 0 is the plain mix and m = 1 the classic ring structure.
#pragma once

#include <array>
#include <cstdint>

namespace la {

enum class PartialType : std::uint8_t { kSynth = 0, kPcm = 1 };

struct Structure {
    PartialType p1;
    PartialType p2;
    bool ring;
};

inline constexpr int kNumStructures = 7;

inline constexpr std::array<Structure, kNumStructures> kStructures{{
    {PartialType::kSynth, PartialType::kSynth, false},  // 1
    {PartialType::kSynth, PartialType::kSynth, true},   // 2
    {PartialType::kPcm,   PartialType::kSynth, false},  // 3
    {PartialType::kPcm,   PartialType::kSynth, true},   // 4
    {PartialType::kSynth, PartialType::kPcm,   true},   // 5
    {PartialType::kPcm,   PartialType::kPcm,   false},  // 6
    {PartialType::kPcm,   PartialType::kPcm,   true},   // 7
}};

// Structure by panel number 1..7. Out-of-range numbers fall back to 1.
constexpr const Structure& structure(int number) noexcept {
    return (number >= 1 && number <= kNumStructures)
               ? kStructures[static_cast<std::size_t>(number - 1)]
               : kStructures[0];
}

// The ring mix a structure implies when played the classic way.
constexpr float classic_ring_mix(const Structure& s) noexcept {
    return s.ring ? 1.0f : 0.0f;
}

// Combine one sample of each partial. ring_mix is clamped to 0..1.
constexpr float combine(float p1, float p2, float ring_mix) noexcept {
    const float m = ring_mix < 0.0f ? 0.0f : (ring_mix > 1.0f ? 1.0f : ring_mix);
    return p1 + (1.0f - m) * p2 + m * (p1 * p2);
}

}  // namespace la
