// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "unify.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace unify {
namespace sdk {

// ---------- High-level file API (Document <-> .unify) ----------
Document load(const std::string& path, std::string& err);
bool save(const Document& doc, const std::string& path, std::string& err);
bool validate(const Document& doc, std::vector<std::string>& errors);

// ---------- Accessor helpers ----------
size_t accessorElementCount(AccessorType type);
bool readAccessorFloats(const Document& doc, uint32_t accessor,
                        std::vector<float>& out, std::string& err);
bool readAccessorU16(const Document& doc, uint32_t accessor,
                     std::vector<uint16_t>& out, std::string& err);
uint32_t addAccessorFloats(Document& doc, AccessorType type,
                           const std::vector<float>& values);
uint32_t addAccessorU16(Document& doc, const std::vector<uint16_t>& values);

// ---------- Specialization points ----------
struct ExportContext {
    Document& doc;
    std::string& err;
    std::string sourcePath;   // original file being exported
};

struct ImportContext {
    const Document& doc;
    std::string& err;
    std::string targetPath;   // destination file being written
};

/** Implement this to teach UNIFY about your own asset type. */
class IAssetAdapter {
public:
    virtual ~IAssetAdapter() = default;
    virtual std::string id() const = 0;                             // e.g. "myengine.mesh"
    virtual bool canExport(const std::string& src) const = 0;        // file -> Document
    virtual bool canImport(const std::string& dst) const = 0;        // Document -> file
    virtual bool exportAsset(const std::string& src, ExportContext& ctx) = 0;
    virtual bool importAsset(const std::string& dst, ImportContext& ctx) = 0;
};

/** Built-in adapter: directory layout (manifest.txt + geometry.bin + materials/ + textures/). */
std::shared_ptr<IAssetAdapter> makeDirectoryAdapter();

/**
 * Pipeline: registers adapters and converts between your assets and .unify.
 * Usage:
 *   auto pipe = makeDefaultPipeline();
 *   pipe.addAdapter(std::make_shared<MyAdapter>());
 *   pipe.convert("cube.mymesh", "cube.unify", err);       // export
 *   pipe.convert("cube.unify", "cube_out.mymesh", err);   // import
 */
class Pipeline {
public:
    void addAdapter(std::shared_ptr<IAssetAdapter> adapter);
    bool convert(const std::string& src, const std::string& dst, std::string& err);

private:
    std::vector<std::shared_ptr<IAssetAdapter>> adapters_;
};

inline std::shared_ptr<Pipeline> makeDefaultPipeline() {
    auto p = std::make_shared<Pipeline>();
    p->addAdapter(makeDirectoryAdapter());
    return p;
}

} // namespace sdk
} // namespace unify
