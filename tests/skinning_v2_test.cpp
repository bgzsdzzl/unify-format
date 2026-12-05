// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/skinning.h"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace unify;

int main() {
    // N-bone + sanitize + normalize + sort + invalid removal + repair
    std::vector<std::vector<SkinningInfluence>> pv = {
        { {5,0.2f},{1,0.5f},{1,0.3f},{0,0.0f},{9999,1.0f},{2,-1.0f},{3,0.4f},{4,0.4f} }, // dup joint1, invalid, zero, neg, 5 influences
        { {0,2.0f} },                                                                       // normalize
        { },                                                                                // empty
    };
    SkinningStats st;
    SkinningV2 s = buildSkinningV2(pv, /*jointCount*/10, /*maxInfluences*/4, SkinningMode::DQS, WeightFormat::Float32, &st);
    if (st.vertexCount != 3) return 1;
    if (s.maxInfluences != 4) return 2;
    // vertex0 has 4 influences after trim; normalized sum=1
    uint32_t a=s.vertexOffsets[0], b=s.vertexOffsets[1];
    if (b-a != 4) { std::printf("v0 count=%u\n", b-a); return 3; }
    double sum=0; for(uint32_t i=a;i<b;++i) sum+=s.influences[i].weight;
    if (std::fabs(sum-1.0) > 1e-5) { std::printf("sum=%f\n", sum); return 4; }
    // invalid joint removed
    for(uint32_t i=a;i<b;++i) if (s.influences[i].joint >= 10) return 5;

    // N=unlimited
    SkinningStats st2; auto s2 = buildSkinningV2(pv, 10, 0, SkinningMode::LBS, WeightFormat::UInt16, &st2);
    if (st2.maxInfluencesPerVertex < 4) return 6;

    // DQS: identity transform leaves point unchanged
    DualQuaternion id = makeDualQuaternion(0,0,0,1, 0,0,0);
    float in[3]={1,2,3}, out[3]={0,0,0};
    dqsTransformPoint(id, in, out);
    if (std::fabs(out[0]-1)>1e-4 || std::fabs(out[1]-2)>1e-4 || std::fabs(out[2]-3)>1e-4) { std::printf("dqs id %f %f %f\n",out[0],out[1],out[2]); return 7; }
    // DQS translation
    DualQuaternion tr = makeDualQuaternion(0,0,0,1, 1,2,3);
    dqsTransformPoint(tr, in, out);
    if (std::fabs(out[0]-2)>1e-3 || std::fabs(out[1]-4)>1e-3 || std::fabs(out[2]-6)>1e-3) { std::printf("dqs tr %f %f %f\n",out[0],out[1],out[2]); return 8; }

    // quantization
    float w[4]={0.1f,0.2f,0.3f,0.4f};
    auto q = quantizeWeightsU16(w,4); uint32_t t=0; for(uint16_t x:q) t+=x;
    if (t!=65535) { std::printf("qsum=%u\n",t); return 9; }

    // serialize roundtrip lossless Float32
    auto blob = serializeSkinningV2(s); bool ok=false; auto r = deserializeSkinningV2(blob, &ok);
    if (!ok || r.influences.size()!=s.influences.size()) return 10;
    if (std::fabs(r.influences[a].weight - s.influences[a].weight) > 1e-6) return 11;

    // compact UInt16 smaller than Float32
    SkinningV2 s16 = s; s16.weightFormat = WeightFormat::UInt16;
    auto b16 = serializeSkinningV2(s16); auto b32 = serializeSkinningV2(s);
    if (b16.size() >= b32.size()) { std::printf("u16 %zu f32 %zu\n", b16.size(), b32.size()); return 12; }

    auto stats = analyzeSkinningV2(s);
    if (stats.vertexCount!=3) return 13;
    std::printf("OK v0=%u..%u inf=%zu maxN=%u avg=%.3f u16=%zu f32=%zu\n",
        a,b,s.influences.size(),stats.maxInfluencesPerVertex,stats.avgInfluencesPerVertex,b16.size(),b32.size());
    return 0;
}
