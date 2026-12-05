// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "unify/sdk.h"
#include <fstream>
#include <string>

/**
 * Minimal example: teach UNIFY about a fictional ".mymesh" asset type.
 * A real host project would parse/bake its own format here.
 */
class MyMeshAdapter : public unify::sdk::IAssetAdapter {
public:
    std::string id() const override { return "example.mymesh"; }

    bool canExport(const std::string& src) const override {
        return endsWith(src, ".mymesh");
    }
    bool canImport(const std::string& dst) const override {
        return endsWith(dst, ".mymesh");
    }

    // .mymesh -> UNIFY Document
    bool exportAsset(const std::string& src, unify::sdk::ExportContext& ctx) override {
        // Real host: read src into your runtime types, then fill ctx.doc.
        // Here we just build a tiny triangle so the example is self-contained.
        ctx.doc.name = "MyMeshExample";

        float pos[9] = { 0,0,0, 1,0,0, 0,1,0 };
        uint16_t idx[3] = { 0,1,2 };
        uint32_t posAcc = unify::sdk::addAccessorFloats(
            ctx.doc, unify::AccessorType::Float3, std::vector<float>(pos, pos + 9));
        uint32_t idxAcc = unify::sdk::addAccessorU16(
            ctx.doc, std::vector<uint16_t>(idx, idx + 3));

        unify::Primitive prim;
        prim.topology = unify::Topology::Triangles;
        prim.indices = idxAcc;
        prim.attributes.push_back({ "POSITION", posAcc });
        ctx.doc.primitives.push_back(prim);

        unify::Mesh mesh; mesh.name = "Triangle"; mesh.primitives.push_back(0);
        ctx.doc.meshes.push_back(mesh);
        unify::Node node; node.name = "TriangleNode"; node.mesh = 0;
        ctx.doc.nodes.push_back(node);

        // Minimal material with one diffuse lobe (satisfies validation)
        unify::Param p; p.name = "BaseColor"; p.type = unify::ParamType::Float4;
        p.value = { 1, 1, 1, 1 };
        unify::BSDFLobe lobe; lobe.type = unify::BSDFType::Diffuse; lobe.weight = 1.0f;
        lobe.bindings = { "BaseColor" };
        unify::Material m; m.name = "Plain"; m.source = "plain.hlsl";
        m.shaderSource = "// plain\nvoid EvaluateSurface() {}\n";
        m.params.push_back(p); m.lobes.push_back(lobe);
        ctx.doc.materials.push_back(m);
        return true;
    }

    // UNIFY Document -> .mymesh
    bool importAsset(const std::string& dst, unify::sdk::ImportContext& ctx) override {
        std::vector<float> pos;
        std::string err;
        if (ctx.doc.primitives.empty()) { ctx.err = "no primitives"; return false; }
        uint32_t posAcc = 0;
        for (const auto& a : ctx.doc.primitives[0].attributes)
            if (a.semantic == "POSITION") { posAcc = a.accessor; break; }
        if (!unify::sdk::readAccessorFloats(ctx.doc, posAcc, pos, err)) {
            ctx.err = err; return false;
        }
        std::ofstream f(dst, std::ios::binary);
        f << "# mymesh\nvertices " << (pos.size() / 3) << "\n";
        for (size_t i = 0; i + 2 < pos.size(); i += 3)
            f << pos[i] << " " << pos[i+1] << " " << pos[i+2] << "\n";
        return bool(f);
    }

private:
    static bool endsWith(const std::string& s, const std::string& suffix) {
        return s.size() >= suffix.size() &&
            s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
    }
};
