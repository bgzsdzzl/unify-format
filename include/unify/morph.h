// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
// UNIFY Morph Targets: additive self-contained section (blend shapes / morph targets).
// HLSL/geometry stay authoritative; this section only carries per-vertex deltas.
#include <cstdint>
#include <string>
#include <vector>

namespace unify {

constexpr uint16_t kSectionMorph = 8;      // optional additive section
constexpr uint16_t kMorphMagic = 0x4F4D;   // "MO" little-endian marker
constexpr uint16_t kMorphVersion = 1;

enum MorphChannel : uint32_t {
    kMorphPosition = 1u,  // positionDeltas present (xyz per vertex)
    kMorphNormal = 2u,    // normalDeltas present (xyz per vertex)
    kMorphTangent = 4u,   // tangentDeltas present (xyz per vertex) — Morph v2
};

struct MorphTarget {
    std::string name;
    uint32_t vertexCount = 0;
    uint32_t channels = kMorphPosition;
    std::vector<float> positionDeltas;  // 3 * vertexCount
    std::vector<float> normalDeltas;    // 3 * vertexCount
    std::vector<float> tangentDeltas;   // 3 * vertexCount (Morph v2)
};

struct MorphData {
    std::vector<MorphTarget> targets;
};

// Construct a target with size checks (normalDeltas/tangentDeltas may be nullptr).
bool makeMorphTarget(const std::string& name, uint32_t vertexCount,
                     const std::vector<float>& positionDeltas,
                     const std::vector<float>* normalDeltas,
                     MorphTarget& out, std::string& err,
                     const std::vector<float>* tangentDeltas = nullptr);

// Compact little-endian binary; fully symmetric with the container's per-section CRC/LZMA.
std::vector<uint8_t> serializeMorph(const MorphData& m);
MorphData deserializeMorph(const std::vector<uint8_t>& b, bool* ok = nullptr,
                           std::string* err = nullptr);

// Structural validation: names, channel bitmask, array sizes, finite deltas.
bool validateMorph(const MorphData& m, std::string& err);

// Cross-check every target's vertexCount against the base POSITION accessor count.
bool morphMatchesBasePose(const MorphData& m, uint32_t baseVertexCount, std::string& err);

} // namespace unify
