// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include <sstream>
#include <algorithm>

namespace unify {

size_t accessorByteSize(AccessorType t) {
    switch (t) {
    case AccessorType::Float:  return 4;
    case AccessorType::Float2: return 8;
    case AccessorType::Float3: return 12;
    case AccessorType::Float4: return 16;
    case AccessorType::UInt16: return 2;
    case AccessorType::UInt32: return 4;
    case AccessorType::UInt16x4: return 8;
    }
    return 0;
}

static std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}
static std::string unquote(const std::string& s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') return s.substr(1, s.size() - 2);
    return s;
}
static std::vector<std::string> split(const std::string& s) {
    std::istringstream is(s);
    std::vector<std::string> r;
    std::string t;
    while (is >> t) r.push_back(t);
    return r;
}
static bool splitKV(const std::string& line, std::string& k, std::string& v) {
    size_t p = line.find(':');
    if (p == std::string::npos) return false;
    k = trim(line.substr(0, p));
    v = trim(line.substr(p + 1));
    return !k.empty();
}
static bool parseFloatN(const std::string& v, float* out, int n) {
    auto t = split(v);
    if ((int)t.size() < n) return false;
    for (int i = 0; i < n; ++i) out[i] = std::stof(t[i]);
    return true;
}
static AccessorType parseAccessorType(const std::string& s) {
    if (s == "float")  return AccessorType::Float;
    if (s == "float2") return AccessorType::Float2;
    if (s == "float3") return AccessorType::Float3;
    if (s == "float4") return AccessorType::Float4;
    if (s == "uint16") return AccessorType::UInt16;
    if (s == "uint32") return AccessorType::UInt32;
    if (s == "uint16x4") return AccessorType::UInt16x4;
    return AccessorType::Float3;
}
static const char* accessorTypeName(AccessorType t) {
    switch (t) {
    case AccessorType::Float:  return "float";
    case AccessorType::Float2: return "float2";
    case AccessorType::Float3: return "float3";
    case AccessorType::Float4: return "float4";
    case AccessorType::UInt16: return "uint16";
    case AccessorType::UInt32: return "uint32";
    case AccessorType::UInt16x4: return "uint16x4";
    }
    return "float3";
}
static ParamType parseParamType(const std::string& s) {
    if (s == "float")  return ParamType::Float;
    if (s == "float2") return ParamType::Float2;
    if (s == "float3") return ParamType::Float3;
    if (s == "float4") return ParamType::Float4;
    if (s == "int")    return ParamType::Int;
    if (s == "bool")   return ParamType::Bool;
    return ParamType::Float;
}
static const char* paramTypeName(ParamType t) {
    switch (t) {
    case ParamType::Float:  return "float";
    case ParamType::Float2: return "float2";
    case ParamType::Float3: return "float3";
    case ParamType::Float4: return "float4";
    case ParamType::Int:    return "int";
    case ParamType::Bool:   return "bool";
    }
    return "float";
}
static int paramFloatCount(ParamType t) {
    switch (t) {
    case ParamType::Float:  return 1;
    case ParamType::Float2: return 2;
    case ParamType::Float3: return 3;
    case ParamType::Float4: return 4;
    default: return 0;
    }
}
static Topology parseTopology(const std::string& s) {
    if (s == "lines")  return Topology::Lines;
    if (s == "points") return Topology::Points;
    return Topology::Triangles;
}
static BSDFType parseBSDFType(const std::string& s) {
    if (s == "glossy") return BSDFType::Glossy;
    if (s == "glass") return BSDFType::Glass;
    if (s == "metal") return BSDFType::Metal;
    if (s == "subsurface") return BSDFType::Subsurface;
    if (s == "emissive") return BSDFType::Emissive;
    if (s == "transmission") return BSDFType::Transmission;
    if (s == "coat") return BSDFType::Coat;
    if (s == "layered") return BSDFType::Layered;
    if (s == "sheen") return BSDFType::Sheen;
    if (s == "anisotropic") return BSDFType::Anisotropic;
    if (s == "thinfilm") return BSDFType::ThinFilm;
    if (s == "specular") return BSDFType::Specular;
    return BSDFType::Diffuse;
}
static const char* bsdfTypeName(BSDFType t) {
    switch (t) {
    case BSDFType::Glossy: return "glossy";
    case BSDFType::Glass: return "glass";
    case BSDFType::Metal: return "metal";
    case BSDFType::Subsurface: return "subsurface";
    case BSDFType::Emissive: return "emissive";
    case BSDFType::Transmission: return "transmission";
    case BSDFType::Coat: return "coat";
    case BSDFType::Layered: return "layered";
    case BSDFType::Sheen: return "sheen";
    case BSDFType::Anisotropic: return "anisotropic";
    case BSDFType::ThinFilm: return "thinfilm";
    case BSDFType::Specular: return "specular";
    default: return "diffuse";
    }
}
static const char* topologyName(Topology t) {
    switch (t) {
    case Topology::Lines:  return "lines";
    case Topology::Points: return "points";
    default: return "triangles";
    }
}
static Interpolation parseInterpolation(const std::string& s) {
    if (s == "step") return Interpolation::Step;
    if (s == "cubic" || s == "cubicspline") return Interpolation::CubicSpline;
    return Interpolation::Linear;
}
static const char* interpolationName(Interpolation i) {
    switch (i) {
    case Interpolation::Step: return "step";
    case Interpolation::CubicSpline: return "cubic";
    default: return "linear";
    }
}
static AnimPath parseAnimPath(const std::string& s) {
    if (s == "rotation") return AnimPath::Rotation;
    if (s == "scale") return AnimPath::Scale;
    return AnimPath::Translation;
}
static const char* animPathName(AnimPath p) {
    switch (p) {
    case AnimPath::Rotation: return "rotation";
    case AnimPath::Scale: return "scale";
    default: return "translation";
    }
}

bool parseManifest(const std::string& text, Document& doc, std::string& err) {
    enum class Kind { None, Node, Mesh, Primitive, Accessor, Material, Joint, Skin, Animation, Resource };
    enum class SubKind { None, Sampler, Channel, Lobe };
    Kind kind = Kind::None;
    SubKind subKind = SubKind::None;
    size_t cur = 0, subCur = 0;
    std::istringstream is(text);
    std::string line;
    int lineNo = 0;

    while (std::getline(is, line)) {
        ++lineNo;
        size_t ind = 0;
        while (ind < line.size() && (line[ind] == ' ' || line[ind] == '\t')) ++ind;
        std::string t = trim(line);
        if (t.empty() || t[0] == '#') continue;

        std::string k, v;
        if (!splitKV(t, k, v)) { err = "line " + std::to_string(lineNo) + ": expected key: value"; return false; }

        if (ind == 0) {
            if (k == "name") { doc.name = unquote(v); }
            else if (k == "version") { doc.version = uint16_t(std::stoul(v)); }
            else if (k == "node") {
                Node n; n.name = unquote(v);
                doc.nodes.push_back(n); kind = Kind::Node; cur = doc.nodes.size() - 1;
            } else if (k == "mesh") {
                Mesh m; m.name = unquote(v);
                doc.meshes.push_back(m); kind = Kind::Mesh; cur = doc.meshes.size() - 1;
            } else if (k == "primitive") {
                uint32_t idx = uint32_t(std::stoul(v));
                if (doc.primitives.size() <= idx) doc.primitives.resize(idx + 1);
                kind = Kind::Primitive; cur = idx;
            } else if (k == "accessor") {
                uint32_t idx = uint32_t(std::stoul(v));
                if (doc.accessors.size() <= idx) doc.accessors.resize(idx + 1);
                kind = Kind::Accessor; cur = idx;
            } else if (k == "material") {
                Material m; m.name = unquote(v);
                doc.materials.push_back(m); kind = Kind::Material; cur = doc.materials.size() - 1;
            } else if (k == "resource") {
                uint32_t idx = uint32_t(std::stoul(v));
                if (doc.resources.size() <= idx) doc.resources.resize(idx + 1);
                kind = Kind::Resource; cur = idx;
            } else if (k == "joint") {
                uint32_t idx = uint32_t(std::stoul(v));
                if (doc.joints.size() <= idx) doc.joints.resize(idx + 1);
                kind = Kind::Joint; cur = idx;
            } else if (k == "skin") {
                uint32_t idx = uint32_t(std::stoul(v));
                if (doc.skins.size() <= idx) doc.skins.resize(idx + 1);
                kind = Kind::Skin; cur = idx;
            } else if (k == "animation") {
                Animation a; a.name = unquote(v);
                doc.animations.push_back(a);
                kind = Kind::Animation; cur = doc.animations.size() - 1;
                subKind = SubKind::None;
            } else {
                err = "line " + std::to_string(lineNo) + ": unknown key '" + k + "'";
                return false;
            }
            continue;
        }

        if (kind == Kind::Material && ind >= 4) {
            if (subKind != SubKind::Lobe) {
                err = "line " + std::to_string(lineNo) + ": unexpected nested material line";
                return false;
            }
            BSDFLobe& lobe = doc.materials[cur].lobes[subCur];
            if (k == "type") lobe.type = parseBSDFType(v);
            else if (k == "weight") lobe.weight = std::stof(v);
            else if (k == "bind") lobe.bindings.push_back(v);
            else { err = "line " + std::to_string(lineNo) + ": unknown bsdf key"; return false; }
            continue;
        }

        if (kind == Kind::Animation && ind >= 4) {
            Animation& a = doc.animations[cur];
            if (subKind == SubKind::Sampler) {
                Sampler& s = a.samplers[subCur];
                if (k == "time") s.timeAccessor = uint32_t(std::stoul(v));
                else if (k == "value") s.valueAccessor = uint32_t(std::stoul(v));
                else if (k == "interpolation") s.interpolation = parseInterpolation(v);
                else { err = "line " + std::to_string(lineNo) + ": unknown sampler key"; return false; }
            } else if (subKind == SubKind::Channel) {
                Channel& c = a.channels[subCur];
                if (k == "target") c.targetJoint = uint32_t(std::stoul(v));
                else if (k == "path") c.path = parseAnimPath(v);
                else if (k == "sampler") c.sampler = uint32_t(std::stoul(v));
                else { err = "line " + std::to_string(lineNo) + ": unknown channel key"; return false; }
            } else {
                err = "line " + std::to_string(lineNo) + ": unexpected nested line";
                return false;
            }
            continue;
        }

        switch (kind) {
        case Kind::Node: {
            Node& n = doc.nodes[cur];
            if (k == "translation") parseFloatN(v, n.translation, 3);
            else if (k == "rotation") parseFloatN(v, n.rotation, 4);
            else if (k == "scale") parseFloatN(v, n.scale, 3);
            else if (k == "mesh") n.mesh = int(std::stoi(v));
            else { err = "line " + std::to_string(lineNo) + ": unknown node key"; return false; }
            break;
        }
        case Kind::Mesh: {
            doc.meshes[cur].primitives.push_back(uint32_t(std::stoul(v)));
            break;
        }
        case Kind::Primitive: {
            Primitive& p = doc.primitives[cur];
            if (k == "topology") p.topology = parseTopology(v);
            else if (k == "material") p.material = uint32_t(std::stoul(v));
            else if (k == "indices") p.indices = uint32_t(std::stoul(v));
            else if (k == "attribute") {
                auto tt = split(v);
                if (tt.size() < 2) { err = "line " + std::to_string(lineNo) + ": bad attribute"; return false; }
                Attribute a; a.semantic = tt[0]; a.accessor = uint32_t(std::stoul(tt[1]));
                p.attributes.push_back(a);
            } else { err = "line " + std::to_string(lineNo) + ": unknown primitive key"; return false; }
            break;
        }
        case Kind::Accessor: {
            Accessor& a = doc.accessors[cur];
            if (k == "type") a.type = parseAccessorType(v);
            else if (k == "count") a.count = uint32_t(std::stoul(v));
            else if (k == "offset") a.offset = uint32_t(std::stoul(v));
            else { err = "line " + std::to_string(lineNo) + ": unknown accessor key"; return false; }
            break;
        }
        case Kind::Material: {
            Material& m = doc.materials[cur];
            if (k == "source") { m.source = unquote(v); }
            else if (k == "param") {
                auto tt = split(v);
                if (tt.size() < 2) { err = "line " + std::to_string(lineNo) + ": bad param"; return false; }
                Param p; p.name = tt[0]; p.type = parseParamType(tt[1]);
                if (paramFloatCount(p.type) > 0) {
                    auto vals = split(v);
                    int n = paramFloatCount(p.type);
                    if ((int)vals.size() < 2 + n) { err = "line " + std::to_string(lineNo) + ": param values missing"; return false; }
                    for (int i = 0; i < n; ++i) p.value.push_back(std::stof(vals[2 + i]));
                } else if (p.type == ParamType::Int) {
                    if (tt.size() < 3) { err = "line " + std::to_string(lineNo) + ": int value missing"; return false; }
                    p.intValue = std::stoi(tt[2]);
                } else if (p.type == ParamType::Bool) {
                    if (tt.size() < 3) { err = "line " + std::to_string(lineNo) + ": bool value missing"; return false; }
                    p.boolValue = (tt[2] == "true" || tt[2] == "1");
                }
                m.params.push_back(p);
            } else if (k == "texture") {
                auto tt = split(v);
                if (tt.size() < 3) { err = "line " + std::to_string(lineNo) + ": bad texture"; return false; }
                TextureRef r; r.name = tt[0]; r.semantic = tt[1]; r.resource = uint32_t(std::stoul(tt[2]));
                m.textures.push_back(r);
            } else if (k == "bsdf") {
                uint32_t idx = uint32_t(std::stoul(v));
                while (m.lobes.size() <= idx) m.lobes.push_back(BSDFLobe{});
                subKind = SubKind::Lobe; subCur = idx;
            } else { err = "line " + std::to_string(lineNo) + ": unknown material key"; return false; }
            break;
        }
        case Kind::Joint: {
            Joint& j = doc.joints[cur];
            if (k == "name") j.name = unquote(v);
            else if (k == "parent") j.parent = std::stoi(v);
            else if (k == "inverseBind") {
                if (!parseFloatN(v, j.inverseBind, 16)) {
                    err = "line " + std::to_string(lineNo) + ": inverseBind needs 16 floats";
                    return false;
                }
            } else { err = "line " + std::to_string(lineNo) + ": unknown joint key"; return false; }
            break;
        }
        case Kind::Skin: {
            Skin& s = doc.skins[cur];
            if (k == "name") s.name = unquote(v);
            else if (k == "root") s.root = std::stoi(v);
            else if (k == "joints") {
                auto tt = split(v);
                for (const auto& x : tt) s.joints.push_back(uint32_t(std::stoul(x)));
            } else if (k == "joint") s.joints.push_back(uint32_t(std::stoul(v)));
            else if (k == "jointsAccessor") s.jointsAccessor = uint32_t(std::stoul(v));
            else if (k == "weightsAccessor") s.weightsAccessor = uint32_t(std::stoul(v));
            else { err = "line " + std::to_string(lineNo) + ": unknown skin key"; return false; }
            break;
        }
        case Kind::Animation: {
            Animation& a = doc.animations[cur];
            if (k == "sampler") {
                uint32_t idx = uint32_t(std::stoul(v));
                if (a.samplers.size() <= idx) a.samplers.resize(idx + 1);
                subKind = SubKind::Sampler; subCur = idx;
            } else if (k == "channel") {
                uint32_t idx = uint32_t(std::stoul(v));
                if (a.channels.size() <= idx) a.channels.resize(idx + 1);
                subKind = SubKind::Channel; subCur = idx;
            } else { err = "line " + std::to_string(lineNo) + ": unknown animation key"; return false; }
            break;
        }
        case Kind::Resource: {
            Resource& r = doc.resources[cur];
            if (k == "name") r.name = unquote(v);
            else if (k == "semantic") r.semantic = unquote(v);
            else if (k == "file") r.file = unquote(v);
            else if (k == "format") r.format = uint32_t(std::stoul(v));
            else { err = "line " + std::to_string(lineNo) + ": unknown resource key"; return false; }
            break;
        }
        default:
            err = "line " + std::to_string(lineNo) + ": unexpected indented line";
            return false;
        }
    }
    return true;
}

std::string emitManifest(const Document& doc) {
    std::ostringstream o;
    o << "# UNIFY manifest v" << doc.version << "\n";
    o << "name: \"" << doc.name << "\"\n";
    o << "version: " << doc.version << "\n\n";

    for (uint32_t i = 0; i < doc.accessors.size(); ++i) {
        const auto& a = doc.accessors[i];
        o << "accessor: " << i << "\n";
        o << "  type: " << accessorTypeName(a.type) << "\n";
        o << "  count: " << a.count << "\n";
        o << "  offset: " << a.offset << "\n";
    }
    if (!doc.accessors.empty()) o << "\n";

    for (uint32_t i = 0; i < doc.primitives.size(); ++i) {
        const auto& p = doc.primitives[i];
        o << "primitive: " << i << "\n";
        o << "  topology: " << topologyName(p.topology) << "\n";
        o << "  material: " << p.material << "\n";
        o << "  indices: " << p.indices << "\n";
        for (const auto& a : p.attributes)
            o << "  attribute: " << a.semantic << " " << a.accessor << "\n";
    }
    if (!doc.primitives.empty()) o << "\n";

    for (const auto& m : doc.meshes) {
        o << "mesh: \"" << m.name << "\"\n";
        for (uint32_t p : m.primitives) o << "  primitive: " << p << "\n";
    }
    if (!doc.meshes.empty()) o << "\n";

    for (const auto& n : doc.nodes) {
        o << "node: \"" << n.name << "\"\n";
        o << "  translation: " << n.translation[0] << " " << n.translation[1] << " " << n.translation[2] << "\n";
        o << "  rotation: " << n.rotation[0] << " " << n.rotation[1] << " " << n.rotation[2] << " " << n.rotation[3] << "\n";
        o << "  scale: " << n.scale[0] << " " << n.scale[1] << " " << n.scale[2] << "\n";
        o << "  mesh: " << n.mesh << "\n";
    }
    if (!doc.nodes.empty()) o << "\n";

    for (const auto& m : doc.materials) {
        o << "material: \"" << m.name << "\"\n";
        o << "  source: \"" << m.source << "\"\n";
        for (const auto& p : m.params) {
            o << "  param: " << p.name << " " << paramTypeName(p.type);
            if (paramFloatCount(p.type) > 0) {
                for (float f : p.value) o << " " << f;
            } else if (p.type == ParamType::Int) {
                o << " " << p.intValue;
            } else if (p.type == ParamType::Bool) {
                o << " " << (p.boolValue ? "true" : "false");
            }
            o << "\n";
        }
        for (const auto& t : m.textures)
            o << "  texture: " << t.name << " " << t.semantic << " " << t.resource << "\n";
        for (uint32_t i = 0; i < m.lobes.size(); ++i) {
            const auto& l = m.lobes[i];
            o << "  bsdf: " << i << "\n";
            o << "    type: " << bsdfTypeName(l.type) << "\n";
            o << "    weight: " << l.weight << "\n";
            for (const auto& b : l.bindings) o << "    bind: " << b << "\n";
        }
    }
    if (!doc.materials.empty()) o << "\n";

    for (uint32_t i = 0; i < doc.resources.size(); ++i) {
        const auto& r = doc.resources[i];
        o << "resource: " << i << "\n";
        o << "  name: \"" << r.name << "\"\n";
        o << "  semantic: \"" << r.semantic << "\"\n";
        o << "  file: \"" << r.file << "\"\n";
        o << "  format: " << r.format << "\n";
    }
    if (!doc.resources.empty()) o << "\n";

    for (uint32_t i = 0; i < doc.joints.size(); ++i) {
        const auto& j = doc.joints[i];
        o << "joint: " << i << "\n";
        o << "  name: \"" << j.name << "\"\n";
        o << "  parent: " << j.parent << "\n";
        o << "  inverseBind:";
        for (float f : j.inverseBind) o << " " << f;
        o << "\n";
    }
    if (!doc.joints.empty()) o << "\n";

    for (uint32_t i = 0; i < doc.skins.size(); ++i) {
        const auto& s = doc.skins[i];
        o << "skin: " << i << "\n";
        o << "  name: \"" << s.name << "\"\n";
        o << "  root: " << s.root << "\n";
        o << "  joints:";
        for (uint32_t j : s.joints) o << " " << j;
        o << "\n";
        if (s.jointsAccessor != 0xFFFFFFFFu)
            o << "  jointsAccessor: " << s.jointsAccessor << "\n";
        if (s.weightsAccessor != 0xFFFFFFFFu)
            o << "  weightsAccessor: " << s.weightsAccessor << "\n";
    }
    if (!doc.skins.empty()) o << "\n";

    for (const auto& a : doc.animations) {
        o << "animation: \"" << a.name << "\"\n";
        for (uint32_t i = 0; i < a.samplers.size(); ++i) {
            const auto& s = a.samplers[i];
            o << "  sampler: " << i << "\n";
            o << "    time: " << s.timeAccessor << "\n";
            o << "    value: " << s.valueAccessor << "\n";
            o << "    interpolation: " << interpolationName(s.interpolation) << "\n";
        }
        for (uint32_t i = 0; i < a.channels.size(); ++i) {
            const auto& c = a.channels[i];
            o << "  channel: " << i << "\n";
            o << "    target: " << c.targetJoint << "\n";
            o << "    path: " << animPathName(c.path) << "\n";
            o << "    sampler: " << c.sampler << "\n";
        }
    }
    return o.str();
}

} // namespace unify
