// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>

static bool getSection(const std::vector<unify::Section>& secs, uint16_t id, std::vector<uint8_t>& out) {
    for (const auto& s : secs) {
        if (s.id == id) { out = s.data; return true; }
    }
    return false;
}

static bool loadDocument(const std::string& path, unify::Document& doc,
                         std::vector<unify::Section>& secs, std::string& err) {
    if (!unify::readContainer(path, secs, err)) return false;
    std::vector<uint8_t> mf;
    if (!getSection(secs, unify::kSectionManifest, mf)) { err = "missing manifest section"; return false; }
    std::string text(mf.begin(), mf.end());
    if (!unify::parseManifest(text, doc, err)) return false;
    std::vector<uint8_t> tmp;
    if (getSection(secs, unify::kSectionGeometry, tmp)) doc.geometryBlob = tmp;
    if (getSection(secs, unify::kSectionResources, tmp)) doc.resourceBlob = tmp;
    if (getSection(secs, unify::kSectionMaterial, tmp) && !unify::decodeMaterials(tmp, doc, err)) return false;
    return true;
}

static void usage(const char* exe) {
    std::cout
        << "UNIFY v1 — unified asset exchange (C++17)\n"
        << "Usage:\n"
        << "  " << exe << " example <dir>            generate example project\n"
        << "  " << exe << " example-rig <dir>        generate rigged (skeleton+animation) example\n"
        << "  " << exe << " pack <dir> <out.unify>   pack directory into container\n"
        << "  " << exe << " unpack <in.unify> <dir>  unpack container to directory\n"
        << "  " << exe << " validate <file>          validate container and structure\n"
        << "  " << exe << " info <file>              print container summary\n"
        << "  " << exe << " shaders <file> [dir]     list/export generated shader variants\n";
}

int main(int argc, char** argv) {
    if (argc < 2) { usage(argv[0]); return 1; }
    std::string cmd = argv[1];
    std::string err;

    if (cmd == "example") {
        if (argc < 3) { usage(argv[0]); return 1; }
        if (!unify::generateExample(argv[2], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "generated example at " << argv[2] << "\n";
        return 0;
    }

    if (cmd == "example-rig") {
        if (argc < 3) { usage(argv[0]); return 1; }
        if (!unify::generateRiggedExample(argv[2], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "generated rigged example at " << argv[2] << "\n";
        return 0;
    }

    if (cmd == "pack") {
        if (argc < 4) { usage(argv[0]); return 1; }
        if (!unify::packDirectory(argv[2], argv[3], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "packed -> " << argv[3] << "\n";
        return 0;
    }

    if (cmd == "unpack") {
        if (argc < 4) { usage(argv[0]); return 1; }
        if (!unify::unpackContainer(argv[2], argv[3], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "unpacked -> " << argv[3] << "\n";
        return 0;
    }

    if (cmd == "validate") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc;
        std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::vector<std::string> errors;
        bool ok = unify::validateDocument(doc, errors);
        for (const auto& e : errors) std::cerr << "[ERROR] " << e << "\n";
        for (size_t i = 0; i < doc.materials.size(); ++i) {
            if (doc.materials[i].shaderSource.find("EvaluateSurface") == std::string::npos)
                std::cout << "[WARN] material " << i << ": no EvaluateSurface entry\n";
        }
        std::cout << (ok ? "VALID" : "INVALID") << " — " << argv[2] << "\n";
        return ok ? 0 : 1;
    }

    if (cmd == "shaders") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc;
        std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::string outDir = argc >= 4 ? argv[3] : "";
        for (size_t i = 0; i < doc.materials.size(); ++i) {
            const auto& m = doc.materials[i];
            std::cout << "material[" << i << "] " << m.name
                      << ": " << m.variants.size() << " variants\n";
            for (const auto& v : m.variants) {
                std::cout << "  " << v.name << " path="
                          << (v.path == unify::ShaderPath::Raster ? "raster" : "raytrace")
                          << " mask=0x" << std::hex << v.lobeMask << std::dec
                          << " bytes=" << v.source.size() << "\n";
                if (!outDir.empty()) {
                    std::filesystem::path p(outDir);
                    std::error_code ec;
                    std::filesystem::create_directories(p, ec);
                    std::ofstream f(p / (m.name + "_" + v.name + ".hlsl"), std::ios::binary);
                    f.write(v.source.data(), std::streamsize(v.source.size()));
                }
            }
        }
        return 0;
    }

    if (cmd == "info") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc;
        std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout
            << "UNIFY v" << doc.version << "\n"
            << "  name: " << doc.name << "\n"
            << "  sections: " << secs.size() << "\n";
        for (const auto& s : secs)
            std::cout << "    " << s.id << ": " << s.data.size() << " bytes\n";
        std::cout
            << "  nodes: " << doc.nodes.size()
            << ", meshes: " << doc.meshes.size()
            << ", primitives: " << doc.primitives.size()
            << ", accessors: " << doc.accessors.size()
            << ", materials: " << doc.materials.size()
            << ", joints: " << doc.joints.size()
            << ", skins: " << doc.skins.size()
            << ", animations: " << doc.animations.size()
            << ", resources: " << doc.resources.size() << "\n"
            << "  geometry: " << doc.geometryBlob.size() << " bytes"
            << ", resources: " << doc.resourceBlob.size() << " bytes\n";
        for (size_t i = 0; i < doc.materials.size(); ++i)
            std::cout << "  material[" << i << "]: " << doc.materials[i].name
                      << ", params=" << doc.materials[i].params.size()
                      << ", lobes=" << doc.materials[i].lobes.size()
                      << ", variants=" << doc.materials[i].variants.size()
                      << ", hlsl=" << doc.materials[i].shaderSource.size() << " bytes\n";
        return 0;
    }

    usage(argv[0]);
    return 1;
}
