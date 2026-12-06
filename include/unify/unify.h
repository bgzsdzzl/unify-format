// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include "unify/skinning.h"
#include "unify/morph.h"

namespace unify {

constexpr uint16_t kVersion = 1;
constexpr uint16_t kSectionManifest = 1;
constexpr uint16_t kSectionGeometry = 2;
constexpr uint16_t kSectionMaterial = 3;
constexpr uint16_t kSectionResources = 4;
constexpr uint16_t kSectionSkeleton = 5;
constexpr uint16_t kSectionAnimation = 6;

enum class AccessorType : uint8_t { Float = 1, Float2, Float3, Float4, UInt16, UInt32, UInt16x4 };
enum class ParamType : uint8_t { Float = 1, Float2, Float3, Float4, Int, Bool };
enum class Topology : uint8_t { Triangles = 1, Lines, Points };

struct Accessor {
    AccessorType type = AccessorType::Float3;
    uint32_t count = 0;
    uint32_t offset = 0;
};

struct Attribute {
    std::string semantic;
    uint32_t accessor = 0;
};

struct Primitive {
    Topology topology = Topology::Triangles;
    uint32_t material = 0;
    std::vector<Attribute> attributes;
    uint32_t indices = 0;
};

struct Mesh {
    std::string name;
    std::vector<uint32_t> primitives;
};

struct Node {
    std::string name;
    float translation[3] = { 0, 0, 0 };
    float rotation[4] = { 0, 0, 0, 1 };
    float scale[3] = { 1, 1, 1 };
    int mesh = -1;
};

struct Joint {
    std::string name;
    int parent = -1;
    float inverseBind[16] = { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
};

struct Skin {
    std::string name;
    std::vector<uint32_t> joints;
    int root = -1;
    uint32_t jointsAccessor = 0xFFFFFFFFu;   // UInt16x4 per vertex (bone indices)
    uint32_t weightsAccessor = 0xFFFFFFFFu;  // Float4 per vertex (weights)
};

enum class Interpolation : uint8_t { Linear = 0, Step = 1, CubicSpline = 2 };
enum class AnimPath : uint8_t { Translation = 0, Rotation = 1, Scale = 2 };

struct Sampler {
    uint32_t timeAccessor = 0;
    uint32_t valueAccessor = 0;
    Interpolation interpolation = Interpolation::Linear;
};

struct Channel {
    uint32_t targetJoint = 0;
    AnimPath path = AnimPath::Translation;
    uint32_t sampler = 0;
};

struct Animation {
    std::string name;
    std::vector<Sampler> samplers;
    std::vector<Channel> channels;
};

struct Param {
    std::string name;
    ParamType type = ParamType::Float;
    std::vector<float> value;
    int intValue = 0;
    bool boolValue = false;
};

struct TextureRef {
    std::string name;
    std::string semantic;
    uint32_t resource = 0;
};

enum class BSDFType : uint8_t {
    Diffuse = 1, Glossy, Glass, Metal, Subsurface, Emissive, Transmission, Coat, Layered,
    Sheen, Anisotropic, ThinFilm, Specular
};

struct BSDFLobe {
    BSDFType type = BSDFType::Diffuse;
    float weight = 1.0f;
    std::vector<std::string> bindings;  // param/texture semantic names feeding this lobe
};

enum class ShaderPath : uint8_t { Raster = 1, RayTracing = 2 };

struct ShaderVariant {
    std::string name;
    ShaderPath path = ShaderPath::Raster;
    uint16_t lobeMask = 0;   // bit i = lobe i enabled (compile-time permutation key)
    std::string source;      // generated HLSL, verbatim
};

struct Material {
    std::string name;
    std::string source;        // relative path, e.g. "red.hlsl"
    std::string shaderSource;  // HLSL text, stored verbatim in the container
    std::vector<Param> params;
    std::vector<TextureRef> textures;
    std::vector<BSDFLobe> lobes;  // BSDF semantic declaration (layer stack)
    std::vector<ShaderVariant> variants;  // generated variants (raster + raytracing)
};

struct Resource {
    std::string name;      // logical name, also used as filename when unpacking
    std::string semantic;  // Albedo / Roughness / Metallic / Normal / ...
    std::string file;      // source filename inside textures/ (defaults to name)
    uint32_t format = 1;   // 1 = raw file bytes (png/jpg/bmp/tga)
    std::vector<uint8_t> data;
};

struct Document {
    std::string name;
    uint16_t version = kVersion;
    std::vector<Accessor> accessors;
    std::vector<Primitive> primitives;
    std::vector<Mesh> meshes;
    std::vector<Node> nodes;
    std::vector<Material> materials;
    std::vector<Joint> joints;
    std::vector<Skin> skins;
    std::vector<Animation> animations;
    std::vector<Resource> resources;
    std::vector<uint8_t> geometryBlob;
    std::vector<uint8_t> resourceBlob;
    // Skinning v2 (UNIFY 0.2.1): optional additive `kSectionSkinning=7`
    SkinningV2 skinningV2;
    bool hasSkinningV2 = false;
    // Morph targets (UNIFY 0.3): optional additive `kSectionMorph=8`
    MorphData morph;
    bool hasMorph = false;
};

struct Section {
    uint16_t id = 0;
    std::vector<uint8_t> data;
};

uint32_t crc32(const uint8_t* data, size_t len);
uint32_t crc32(const std::vector<uint8_t>& data);

bool writeContainer(const std::string& path, const std::vector<Section>& sections, std::string& err);
bool readContainer(const std::string& path, std::vector<Section>& sections, std::string& err);

bool parseManifest(const std::string& text, Document& doc, std::string& err);
std::string emitManifest(const Document& doc);

std::vector<uint8_t> encodeMaterials(const Document& doc);
bool decodeMaterials(const std::vector<uint8_t>& data, Document& doc, std::string& err);

std::vector<uint8_t> encodeSkeleton(const Document& doc);
bool decodeSkeleton(const std::vector<uint8_t>& data, Document& doc, std::string& err);
std::vector<uint8_t> encodeAnimation(const Document& doc);
bool decodeAnimation(const std::vector<uint8_t>& data, Document& doc, std::string& err);

std::vector<uint8_t> encodeResources(const Document& doc);
bool decodeResources(const std::vector<uint8_t>& data, Document& doc, std::string& err);

bool compressTextureIfSmaller(const std::vector<uint8_t>& src,
                              std::vector<uint8_t>& out, uint32_t& format);
bool compressTextureToKTX2(const std::vector<uint8_t>& src,
                           const std::string& srcExt, std::vector<uint8_t>& out);

bool generateShaderVariants(const Material& mat, std::vector<ShaderVariant>& out,
                            std::string& err);

constexpr uint16_t kCompressionLZMA = 1;
bool lzmaCompress(const uint8_t* in, size_t len, std::vector<uint8_t>& out,
                  std::vector<uint8_t>& propsOut);
bool lzmaDecompress(const uint8_t* in, size_t len, const uint8_t* props, size_t propsSize,
                    size_t origLen, std::vector<uint8_t>& out);

bool packDirectory(const std::string& dir, const std::string& out, std::string& err);
bool unpackContainer(const std::string& in, const std::string& dir, std::string& err);
bool validateDocument(const Document& doc, std::vector<std::string>& errors);
uint32_t basePositionCount(const Document& doc);  // base mesh POSITION accessor count (0 if none)
// morph + base-POSITION consistency: require base POSITION, consistent counts across all POSITION
// accessors, and morph vertexCount == base count; reject missing base. 
bool morphMatchesBasePoseDoc(const Document& doc, std::string& err);

bool generateExample(const std::string& dir, std::string& err);
bool generateRiggedExample(const std::string& dir, std::string& err);

size_t accessorByteSize(AccessorType type);

} // namespace unify
