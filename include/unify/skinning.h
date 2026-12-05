// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
// UNIFY Skinning v2: N-bone influences + lossless/compact weights + repair + DQS
#include <cstdint>
#include <string>
#include <vector>

namespace unify {

constexpr uint16_t kSectionSkinning = 7;   // optional additive section
constexpr uint16_t kSkinningV2Magic = 0x4B53; // "SK" little-endian-ish marker

enum class SkinningMode : uint8_t { LBS = 0, DQS = 1 };        // linear-blend vs dual-quaternion
enum class WeightFormat : uint8_t { Float32 = 0, UInt16 = 1 };  // lossless vs quantized-normalized

struct SkinningInfluence { uint16_t joint; float weight; };

struct SkinningStats {
    uint64_t vertexCount = 0;
    uint64_t influenceCount = 0;
    uint32_t maxInfluencesPerVertex = 0;
    uint32_t minInfluencesPerVertex = 0;
    uint32_t jointsUsed = 0;
    uint32_t invalidJoints = 0;
    uint32_t nonNormalizedVertices = 0;
    uint32_t droppedInfluences = 0;   // >N trimmed
    uint32_t zeroWeightsRemoved = 0;
    uint32_t renormalizedVertices = 0;
    size_t estimatedBinaryBytes = 0;  // vs v1 4-bone 24B/vertex
    double avgInfluencesPerVertex = 0.0;
};

struct SkinningV2 {
    SkinningMode mode = SkinningMode::LBS;
    WeightFormat weightFormat = WeightFormat::Float32; // Float32=lossless; UInt16=compact 1/65535
    uint32_t maxInfluences = 4;                        // N-bone; 4 = old; >4 = upgrade
    uint32_t jointCount = 0;
    std::vector<uint32_t> vertexOffsets;               // size vertexCount+1
    std::vector<SkinningInfluence> influences;         // sorted by weight desc per vertex
};

// Build N-bone sparse influences from any input; sanitize + normalize + sort + trim + clamp joints.
SkinningV2 buildSkinningV2(const std::vector<std::vector<SkinningInfluence>>& perVertex,
                           uint32_t jointCount, uint32_t maxInfluences, SkinningMode mode,
                           WeightFormat weightFormat, SkinningStats* statsOut = nullptr);

// Normalize/repair one vertex's influences (drop invalid joints, zero/NaN, sort, trim to N, renormalize).
std::vector<SkinningInfluence> sanitizeVertex(std::vector<SkinningInfluence> v,
                                              uint32_t jointCount, uint32_t maxInfluences,
                                              SkinningStats* statsOut = nullptr);

// Dual-quaternion skinning (DQS)
struct DualQuaternion {
    float real[4];   // x,y,z,w
    float dual[4];   // dual part
};

DualQuaternion makeDualQuaternion(float rx, float ry, float rz, float rw, float tx, float ty, float tz);
DualQuaternion normalizeDQ(const DualQuaternion& q);
DualQuaternion addDQ(const DualQuaternion& a, const DualQuaternion& b);
DualQuaternion scaleDQ(const DualQuaternion& q, float s);
// Blend dual quats for a vertex's influences (with hemisphere fix), returns normalized DQS transform.
DualQuaternion blendDQ(const DualQuaternion* jointDQs, const SkinningInfluence* inf, uint32_t infCount);
// Transform point by DQS dual quaternion.
void dqsTransformPoint(const DualQuaternion& q, const float in[3], float out[3]);

// Quantize normalized weights to uint16 (sum=65535); reverse.
std::vector<uint16_t> quantizeWeightsU16(const float* w, uint32_t n);
std::vector<float> dequantizeWeightsU16(const uint16_t* q, uint32_t n);

// Compact binary (lossless Float32 or compact UInt16). Additive `kSectionSkinning`.
std::vector<uint8_t> serializeSkinningV2(const SkinningV2& s);
SkinningV2 deserializeSkinningV2(const std::vector<uint8_t>& b, bool* ok = nullptr);

SkinningStats analyzeSkinningV2(const SkinningV2& s);

} // namespace unify
