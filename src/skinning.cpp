// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/skinning.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace unify {

static void put16(std::vector<uint8_t>& b, uint16_t v){ b.push_back(uint8_t(v&0xFF)); b.push_back(uint8_t((v>>8)&0xFF)); }
static void put32(std::vector<uint8_t>& b, uint32_t v){ for(int i=0;i<4;++i) b.push_back(uint8_t((v>>(i*8))&0xFF)); }
static void putF(std::vector<uint8_t>& b, float f){ uint32_t u; std::memcpy(&u,&f,4); put32(b,u); }
static uint16_t get16(const uint8_t* p){ return uint16_t(p[0])|uint16_t(uint16_t(p[1])<<8); }
static uint32_t get32(const uint8_t* p){ uint32_t v=0; for(int i=0;i<4;++i) v|=uint32_t(p[i])<<(i*8); return v; }
static float getF(const uint8_t* p){ uint32_t u=get32(p); float f; std::memcpy(&f,&u,4); return f; }

std::vector<SkinningInfluence> sanitizeVertex(std::vector<SkinningInfluence> v,
                                              uint32_t jointCount, uint32_t maxInfluences,
                                              SkinningStats* st) {
    std::vector<SkinningInfluence> out;
    out.reserve(v.size());
    for (auto& inf : v) {
        float w = inf.weight;
        if (!std::isfinite(w) || w <= 0.0f) { if (st) st->zeroWeightsRemoved++; continue; }
        if (inf.joint >= jointCount) { if (st) st->invalidJoints++; continue; }
        out.push_back({ inf.joint, w });
    }
    // merge duplicate joints
    std::sort(out.begin(), out.end(), [](const SkinningInfluence&a,const SkinningInfluence&b){ return a.joint < b.joint; });
    std::vector<SkinningInfluence> merged;
    for (size_t i=0;i<out.size();++i){
        if (!merged.empty() && merged.back().joint == out[i].joint) merged.back().weight += out[i].weight;
        else merged.push_back(out[i]);
    }
    // sort by weight desc, then joint asc
    std::sort(merged.begin(), merged.end(), [](const SkinningInfluence&a,const SkinningInfluence&b){
        if (a.weight != b.weight) return a.weight > b.weight; return a.joint < b.joint; });
    uint32_t n = maxInfluences == 0 ? uint32_t(merged.size()) : maxInfluences;
    if (merged.size() > n) { if (st) st->droppedInfluences += uint32_t(merged.size() - n); merged.resize(n); }
    double sum = 0.0; for (auto& m : merged) sum += m.weight;
    if (sum <= 0.0) return {};
    bool wasNormalized = std::fabs(sum - 1.0) < 1e-6;
    for (auto& m : merged) m.weight = float(m.weight / sum);
    // renormalize residual
    double s2 = 0.0; for (auto& m : merged) s2 += m.weight;
    if (!merged.empty() && s2 > 0.0) merged[0].weight += float(1.0 - s2);
    if (st && !wasNormalized) st->renormalizedVertices++;
    return merged;
}

SkinningV2 buildSkinningV2(const std::vector<std::vector<SkinningInfluence>>& perVertex,
                           uint32_t jointCount, uint32_t maxInfluences, SkinningMode mode,
                           WeightFormat weightFormat, SkinningStats* statsOut) {
    SkinningStats st;
    SkinningV2 s; s.mode = mode; s.weightFormat = weightFormat; s.maxInfluences = maxInfluences; s.jointCount = jointCount;
    s.vertexOffsets.reserve(perVertex.size() + 1);
    s.vertexOffsets.push_back(0);
    std::vector<char> jointUsed(jointCount, 0);
    for (auto& pv : perVertex) {
        auto clean = sanitizeVertex(pv, jointCount, maxInfluences, &st);
        uint32_t cnt = uint32_t(clean.size());
        st.maxInfluencesPerVertex = std::max(st.maxInfluencesPerVertex, cnt);
        st.minInfluencesPerVertex = st.vertexCount == 0 ? cnt : std::min(st.minInfluencesPerVertex, cnt);
        st.vertexCount++;
        for (auto& c : clean) { s.influences.push_back(c); jointUsed[c.joint] = 1; }
        s.vertexOffsets.push_back(uint32_t(s.influences.size()));
    }
    for (char u : jointUsed) if (u) st.jointsUsed++;
    st.influenceCount = s.influences.size();
    st.avgInfluencesPerVertex = st.vertexCount ? double(st.influenceCount) / double(st.vertexCount) : 0.0;
    s.maxInfluences = maxInfluences;
    if (statsOut) *statsOut = st;
    return s;
}

// ---- Dual quaternion ----
DualQuaternion makeDualQuaternion(float rx,float ry,float rz,float rw,float tx,float ty,float tz){
    DualQuaternion q;
    // normalize rotation
    float n = std::sqrt(rx*rx+ry*ry+rz*rz+rw*rw); if(n<=0.f) n=1.f;
    rx/=n; ry/=n; rz/=n; rw/=n;
    q.real[0]=rx; q.real[1]=ry; q.real[2]=rz; q.real[3]=rw;
    // dual = 0.5 * t_quat * real ; t_quat=(tx,ty,tz,0)
    // compute t_quat * real quaternion
    float ax=tx, ay=ty, az=tz, aw=0.f;
    float bx=rx, by=ry, bz=rz, bw=rw;
    float qx = aw*bx + ax*bw + ay*bz - az*by;
    float qy = aw*by - ax*bz + ay*bw + az*bx;
    float qz = aw*bz + ax*by - ay*bx + az*bw;
    float qw = aw*bw - ax*bx - ay*by - az*bz;
    q.dual[0]=0.5f*qx; q.dual[1]=0.5f*qy; q.dual[2]=0.5f*qz; q.dual[3]=0.5f*qw;
    return q;
}
DualQuaternion normalizeDQ(const DualQuaternion& q){
    float n=0.f; for(int i=0;i<4;++i) n+=q.real[i]*q.real[i]; n=std::sqrt(n); if(n<=0.f) n=1.f;
    DualQuaternion r; float dn=0.f;
    for(int i=0;i<4;++i){ r.real[i]=q.real[i]/n; r.dual[i]=q.dual[i]/n; dn += r.real[i]*r.dual[i]; }
    // make real.dual orthogonal
    for(int i=0;i<4;++i) r.dual[i] -= r.real[i]*dn;
    return r;
}
DualQuaternion addDQ(const DualQuaternion&a,const DualQuaternion&b){
    DualQuaternion r; for(int i=0;i<4;++i){ r.real[i]=a.real[i]+b.real[i]; r.dual[i]=a.dual[i]+b.dual[i]; } return r;
}
DualQuaternion scaleDQ(const DualQuaternion&q,float s){
    DualQuaternion r; for(int i=0;i<4;++i){ r.real[i]=q.real[i]*s; r.dual[i]=q.dual[i]*s; } return r;
}
DualQuaternion blendDQ(const DualQuaternion* jointDQs, const SkinningInfluence* inf, uint32_t infCount){
    DualQuaternion acc{}; bool have=false; float sign=1.f;
    // reference first real for hemisphere
    float refx=1,refy=0,refz=0,refw=0;
    for(uint32_t i=0;i<infCount;++i){ if(inf[i].weight<=0.f) continue; auto&dq=jointDQs[inf[i].joint]; refx=dq.real[0];refy=dq.real[1];refz=dq.real[2];refw=dq.real[3]; break; }
    for(uint32_t i=0;i<infCount;++i){
        float w=inf[i].weight; if(w<=0.f) continue; auto&dq=jointDQs[inf[i].joint];
        float dot = refx*dq.real[0]+refy*dq.real[1]+refz*dq.real[2]+refw*dq.real[3];
        sign = dot < 0.f ? -1.f : 1.f;
        DualQuaternion s = scaleDQ(dq, w*sign);
        acc = have ? addDQ(acc,s) : s; have=true;
    }
    return normalizeDQ(acc);
}
void dqsTransformPoint(const DualQuaternion& q, const float in[3], float out[3]){
    // point as quaternion p=(x,y,z,0); p' = q * p * q^-1 (dual quaternion trick: out = real*x + dual...)
    float rx=q.real[0],ry=q.real[1],rz=q.real[2],rw=q.real[3];
    // rotate in by real
    float tx=2.f*(ry*in[2]-rz*in[1]);
    float ty=2.f*(rz*in[0]-rx*in[2]);
    float tz=2.f*(rx*in[1]-ry*in[0]);
    float ox=in[0]+rw*tx+ry*tz-rz*ty;
    float oy=in[1]+rw*ty+rz*tx-rx*tz;
    float oz=in[2]+rw*tz+rx*ty-ry*tx;
    // translation = 2 * dual * real_conj ; real_conj=(-rx,-ry,-rz,rw)
    float dx=q.dual[0],dy=q.dual[1],dz=q.dual[2],dw=q.dual[3];
    float cx=-rx, cy=-ry, cz=-rz, cw=rw;
    float ttx = 2.f*(dw*cx + dx*cw + dy*cz - dz*cy);
    float tty = 2.f*(dw*cy - dx*cz + dy*cw + dz*cx);
    float ttz = 2.f*(dw*cz + dx*cy - dy*cx + dz*cw);
    out[0]=ox+ttx; out[1]=oy+tty; out[2]=oz+ttz;
}

// ---- weight quantization ----
std::vector<uint16_t> quantizeWeightsU16(const float* w, uint32_t n){
    std::vector<uint16_t> q(n,0); if(n==0) return q;
    double sum=0; for(uint32_t i=0;i<n;++i) sum += (w[i]>0.f?w[i]:0.f);
    if(sum<=0){ return q; }
    uint32_t total=65535;
    uint64_t allocated=0; uint32_t maxIdx=0; uint16_t maxVal=0;
    for(uint32_t i=0;i<n;++i){ uint16_t v=uint16_t(std::floor(double(w[i]>0.f?w[i]:0.f)/sum*65535.0 + 0.5)); q[i]=v; allocated+=v; if(v>=maxVal){maxVal=v;maxIdx=i;} }
    // fix sum to exactly 65535
    long diff = long(65535) - long(allocated);
    if(diff != 0){ long nv = long(q[maxIdx]) + diff; if(nv<0) nv=0; if(nv>65535) nv=65535; q[maxIdx]=uint16_t(nv); }
    return q;
}
std::vector<float> dequantizeWeightsU16(const uint16_t* q, uint32_t n){
    std::vector<float> w(n,0.f); for(uint32_t i=0;i<n;++i) w[i]=float(q[i])/65535.0f; return w;
}

// ---- serialization ----
std::vector<uint8_t> serializeSkinningV2(const SkinningV2& s){
    std::vector<uint8_t> b;
    put16(b,kSkinningV2Magic); b.push_back(uint8_t(s.mode)); b.push_back(uint8_t(s.weightFormat));
    put32(b,s.maxInfluences); put32(b,s.jointCount);
    put32(b,uint32_t(s.vertexOffsets.size()));
    for(uint32_t o:s.vertexOffsets) put32(b,o);
    put32(b,uint32_t(s.influences.size()));
    // need original order + per-vertex weights; store influences sorted per vertex (already)
    // capture per-vertex weights to quantize
    for(size_t v=0; v+1<s.vertexOffsets.size(); ++v){
        uint32_t a=s.vertexOffsets[v], c=s.vertexOffsets[v+1];
        std::vector<float> ws;
        for(uint32_t i=a;i<c;++i) ws.push_back(s.influences[i].weight);
        if(s.weightFormat==WeightFormat::UInt16){
            auto q=quantizeWeightsU16(ws.data(),uint32_t(ws.size()));
            for(uint32_t i=a;i<c;++i){ put16(b,s.influences[i].joint); }
            for(uint16_t x:q) put16(b,x);
        } else {
            for(uint32_t i=a;i<c;++i){ put16(b,s.influences[i].joint); }
            for(uint32_t i=a;i<c;++i) putF(b,s.influences[i].weight);
        }
    }
    return b;
}

SkinningV2 deserializeSkinningV2(const std::vector<uint8_t>& b, bool* ok){
    SkinningV2 s; if(ok)*ok=false;
    if(b.size()<14) return s;
    const uint8_t* p=b.data(); size_t n=b.size(); size_t off=0;
    if(get16(p+off)!=kSkinningV2Magic) return s; off+=2;
    s.mode=SkinningMode(p[off++]); s.weightFormat=WeightFormat(p[off++]);
    s.maxInfluences=get32(p+off); off+=4; s.jointCount=get32(p+off); off+=4;
    uint32_t vo=get32(p+off); off+=4;
    if(off + size_t(vo)*4 + 4 > n) return s;
    s.vertexOffsets.resize(vo); for(uint32_t i=0;i<vo;++i){ s.vertexOffsets[i]=get32(p+off); off+=4; }
    uint32_t inf=get32(p+off); off+=4;
    uint32_t vcount = vo? vo-1 : 0;
    s.influences.clear();
    // per-vertex reconstruct in same layout
    for(uint32_t v=0; v<vcount; ++v){
        uint32_t a=s.vertexOffsets[v], c=s.vertexOffsets[v+1]; uint32_t cnt=c-a;
        if(off + size_t(cnt)*2 > n) return s;
        std::vector<uint16_t> joints(cnt); for(uint32_t i=0;i<cnt;++i){ joints[i]=get16(p+off); off+=2; }
        std::vector<float> ws(cnt);
        if(s.weightFormat==WeightFormat::UInt16){
            if(off + size_t(cnt)*2 > n) return s;
            std::vector<uint16_t> q(cnt); for(uint32_t i=0;i<cnt;++i){ q[i]=get16(p+off); off+=2; }
            ws=dequantizeWeightsU16(q.data(),cnt);
            // renormalize after quantization
            double sum=0; for(float x:ws) sum+=x; if(sum>0) for(float&x:ws) x=float(x/sum);
        } else {
            if(off + size_t(cnt)*4 > n) return s;
            for(uint32_t i=0;i<cnt;++i){ ws[i]=getF(p+off); off+=4; }
        }
        for(uint32_t i=0;i<cnt;++i) s.influences.push_back({joints[i],ws[i]});
    }
    (void)inf;
    if(ok)*ok=true; return s;
}

SkinningStats analyzeSkinningV2(const SkinningV2& s){
    SkinningStats st; st.vertexCount = s.vertexOffsets.size()? s.vertexOffsets.size()-1 : 0;
    st.influenceCount=s.influences.size(); st.jointsUsed=0; std::vector<char> used(s.jointCount,0);
    st.maxInfluencesPerVertex=0; st.minInfluencesPerVertex=0;
    for(size_t v=0; v+1<s.vertexOffsets.size(); ++v){
        uint32_t cnt=s.vertexOffsets[v+1]-s.vertexOffsets[v];
        st.maxInfluencesPerVertex=std::max(st.maxInfluencesPerVertex,cnt);
        st.minInfluencesPerVertex = v==0? cnt : std::min(st.minInfluencesPerVertex,cnt);
        double sum=0; for(uint32_t i=s.vertexOffsets[v]; i<s.vertexOffsets[v+1]; ++i){ sum+=s.influences[i].weight; if(s.influences[i].joint<s.jointCount) used[s.influences[i].joint]=1; else st.invalidJoints++; }
        if(std::fabs(sum-1.0)>1e-4) st.nonNormalizedVertices++;
    }
    for(char u:used) if(u) st.jointsUsed++;
    st.avgInfluencesPerVertex = st.vertexCount? double(st.influenceCount)/double(st.vertexCount):0.0;
    st.estimatedBinaryBytes = 14 + st.vertexCount*4 + 4 + st.influenceCount*(s.weightFormat==WeightFormat::UInt16?4:6);
    return st;
}

} // namespace unify
