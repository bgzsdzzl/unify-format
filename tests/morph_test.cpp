// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include "unify/sdk.h"
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

static int failures = 0;
#define CHECK(cond, msg) do { if(!(cond)) { std::cerr << "FAIL: " << msg << "\n"; ++failures; } } while(0)

int main() {
    using namespace unify;

    // makeMorphTarget success + sizing rejection
    MorphTarget t;
    std::string err;
    CHECK(makeMorphTarget("smile", 3, {0,0,0, 1,0,0, 0,1,0}, nullptr, t, err), "makeMorphTarget basic");
    CHECK(t.vertexCount == 3 && t.channels == kMorphPosition, "morph fields");
    CHECK(t.positionDeltas.size() == 9, "morph pos size");
    CHECK(!makeMorphTarget("bad", 3, {0,0,0, 1,0,0}, nullptr, t, err), "morph reject short positions");
    CHECK(!makeMorphTarget("", 1, {0,0,0}, nullptr, t, err), "morph reject empty name");
    CHECK(!makeMorphTarget("z", 0, {}, nullptr, t, err), "morph reject zero verts");
    std::vector<float> nrm(9, 0.0f);
    CHECK(makeMorphTarget("n", 3, {0,0,0,0,0,0,0,0,0}, &nrm, t, err), "morph with normals");
    CHECK(t.channels == (kMorphPosition | kMorphNormal), "morph normal channel bit");

    // Morph v2: tangent deltas channel
    {
        MorphTarget t3; t3.name = "tangent"; t3.vertexCount = 1; t3.channels = kMorphPosition | kMorphTangent;
        t3.positionDeltas = {0,0,0}; t3.tangentDeltas = {1,0,0};
        MorphData md; md.targets = {t3};
        std::string terr; CHECK(validateMorph(md, terr), "morph tangent validate");
        std::vector<uint8_t> tb; { std::string e0; serializeMorphChecked(md, tb, e0); }
        bool tok = false;
        MorphData trt = deserializeMorph(tb, &tok, nullptr);
        CHECK(tok, "morph tangent roundtrip ok");
        CHECK(trt.targets.size() == 1 && (trt.targets[0].channels & kMorphTangent), "morph tangent channel bit");
        CHECK(trt.targets[0].tangentDeltas.size() == 3 && trt.targets[0].tangentDeltas[0] == 1.0f, "morph tangent delta");
        CHECK(trt.targets[0].positionDeltas.size() == 3, "morph position kept with tangent");
        // non-finite tangent rejected
        t3.tangentDeltas[0] = std::numeric_limits<float>::quiet_NaN();
        MorphData bad; bad.targets = {t3};
        CHECK(!validateMorph(bad, terr), "morph reject NaN tangent");
    }

    // serialize / deserialize round trip
    MorphData m;
    MorphTarget a; a.name = "A"; a.vertexCount = 2; a.channels = kMorphPosition;
    a.positionDeltas = {0.1f,0.2f,0.3f, -0.4f,0.5f,0.6f};
    MorphTarget b; b.name = "B"; b.vertexCount = 2; b.channels = kMorphPosition | kMorphNormal;
    b.positionDeltas = {1,1,1, 2,2,2}; b.normalDeltas = {0,0,1, 0,0,1};
    m.targets = {a, b};
    std::vector<uint8_t> blob; { std::string e1; serializeMorphChecked(m, blob, e1); }
    bool ok = false;
    MorphData rt = deserializeMorph(blob, &ok, &err);
    CHECK(ok, "morph roundtrip ok");
    CHECK(rt.targets.size() == 2, "morph roundtrip count");
    CHECK(rt.targets[0].name == "A" && rt.targets[1].name == "B", "morph roundtrip names");
    CHECK(rt.targets[1].channels == (kMorphPosition | kMorphNormal), "morph roundtrip channels");
    CHECK(rt.targets[1].normalDeltas.size() == 6, "morph roundtrip normal size");
    CHECK(std::fabs(rt.targets[0].positionDeltas[1] - 0.2f) < 1e-6, "morph roundtrip value");

    // robustness: bad magic, truncation, trailing bytes
    {
        std::vector<uint8_t> bad = blob; bad[0] ^= 0xFF;
        deserializeMorph(bad, &ok, nullptr);
        CHECK(!ok, "morph reject bad magic");
    }
    {
        std::vector<uint8_t> trunc(blob.begin(), blob.end() - 3);
        deserializeMorph(trunc, &ok, nullptr);
        CHECK(!ok, "morph reject truncated");
    }
    {
        std::vector<uint8_t> extra = blob; extra.push_back(0xAB);
        deserializeMorph(extra, &ok, nullptr);
        CHECK(!ok, "morph reject trailing bytes");
    }
    // non-finite delta rejected
    {
        MorphData nf; MorphTarget t2; t2.name = "x"; t2.vertexCount = 1;
        t2.channels = kMorphPosition; t2.positionDeltas = {0, 0, std::numeric_limits<float>::quiet_NaN()};
        nf.targets = {t2};
        std::string verr; CHECK(!validateMorph(nf, verr), "morph reject NaN");
    }

    // full Document + SDK save/load round trip; morph section id 8
    Document doc;
    doc.name = "morph_doc";
    // minimal single triangle POSITION accessor so base vertex count = 3
    std::vector<float> pos = {0,0,0, 1,0,0, 0,1,0};
    sdk::addAccessorFloats(doc, AccessorType::Float3, pos);
    Primitive prim; prim.topology = Topology::Triangles; prim.attributes.push_back({"POSITION", 0});
    // indices
    std::vector<uint16_t> idx = {0,1,2};
    prim.indices = sdk::addAccessorU16(doc, idx);
    prim.material = 0;
    doc.primitives.push_back(prim);
    Mesh mesh; mesh.name = "m"; mesh.primitives.push_back(0); doc.meshes.push_back(mesh);
    doc.morph.targets.push_back([&]{ MorphTarget t2; t2.name="grow"; t2.vertexCount=3;
        t2.channels=kMorphPosition; t2.positionDeltas={0,0,1,0,0,1,0,0,1}; return t2; }());
    doc.hasMorph = true;

    auto tmp = std::filesystem::temp_directory_path() / "unify_morph_test.unify";
    CHECK(sdk::save(doc, tmp.string(), err), "sdk save morph doc");
    {
        std::vector<Section> secs; std::string lerr;
        CHECK(readContainer(tmp.string(), secs, lerr), "readContainer");
        bool hasMorphSection = false;
        for (auto& s : secs) if (s.id == kSectionMorph) hasMorphSection = true;
        CHECK(hasMorphSection, "kSectionMorph=8 present in container");
    }
    std::string lerr;
    Document loaded = sdk::load(tmp.string(), lerr);
    CHECK(lerr.empty(), "sdk load morph doc");
    CHECK(loaded.hasMorph && loaded.morph.targets.size() == 1, "loaded morph");
    CHECK(loaded.morph.targets[0].name == "grow", "loaded morph name");
    CHECK(loaded.morph.targets[0].vertexCount == 3, "loaded morph vertexCount");
    CHECK(loaded.morph.targets[0].positionDeltas.size() == 9, "loaded morph deltas");

    // full packDirectory -> unpackContainer -> packDirectory round trip preserves morph.bin
    namespace fs = std::filesystem;
    fs::path base = fs::temp_directory_path() / "unify_morph_rt";
    fs::remove_all(base); fs::create_directories(base);
    fs::path unpackedDir = base / "unpacked";
    CHECK(unpackContainer(tmp.string(), unpackedDir.string(), err), "unpackContainer");
    CHECK(fs::exists(unpackedDir / "morph.bin"), "morph.bin written by unpack");
    fs::path repacked = base / "repacked.unify";
    CHECK(packDirectory(unpackedDir.string(), repacked.string(), err), "repack packDirectory");
    std::string lerr2;
    Document re = sdk::load(repacked.string(), lerr2);
    CHECK(lerr2.empty(), "reload repacked");
    CHECK(re.hasMorph && re.morph.targets.size() == 1 && re.morph.targets[0].name == "grow",
          "morph preserved through unpack+repack");
    CHECK(re.morph.targets[0].positionDeltas.size() == 9, "morph deltas preserved");
    fs::remove_all(base);

    // makeMorphTarget can create tangent targets (appended optional arg)
    {
        MorphTarget tt; std::string terr;
        std::vector<float> zero(3, 0.0f), tan(3, 0.0f); tan[0]=1.0f;
        CHECK(makeMorphTarget("with_tangent", 1, zero, nullptr, tt, terr, &tan), "makeMorphTarget tangent");
        CHECK((tt.channels & kMorphTangent) && tt.tangentDeltas.size() == 3 && tt.tangentDeltas[0] == 1.0f, "makeMorphTarget tangent fields");
        std::vector<float> badTan(2, 0.0f);
        CHECK(!makeMorphTarget("bad_tan", 1, zero, nullptr, tt, terr, &badTan), "makeMorphTarget reject short tangent");
    }

    // serializeMorphChecked: no silent truncation / no short output; invalid -> false
    {
        MorphTarget ct; ct.name="c"; ct.vertexCount=1; ct.channels=kMorphPosition|kMorphTangent;
        ct.positionDeltas={0,0,0};
        ct.tangentDeltas={1,0,0, 9,9,9};   // oversized
        MorphData cm; cm.targets={ct};
        std::vector<uint8_t> cout; std::string cerr2;
        CHECK(!serializeMorphChecked(cm, cout, cerr2) && cout.empty(), "serializeMorphChecked reject oversized tangent");
        ct.tangentDeltas={1,0};            // short
        cm.targets={ct};
        CHECK(!serializeMorphChecked(cm, cout, cerr2) && cout.empty(), "serializeMorphChecked reject short tangent");
        ct.tangentDeltas={1,0,0};
        cm.targets={ct};
        CHECK(serializeMorphChecked(cm, cout, cerr2) && !cout.empty(), "serializeMorphChecked valid");
        // positive check must verify payload, not just non-empty: round-trip back
        {
            bool rok=false; std::string rerr;
            MorphData back = deserializeMorph(cout, &rok, &rerr);
            CHECK(rok, "serializeMorphChecked output reloads");
            CHECK(back.targets.size()==cm.targets.size(), "roundtrip target count");
            CHECK(back.targets[0].channels==cm.targets[0].channels, "roundtrip channels");
            CHECK(back.targets[0].positionDeltas==cm.targets[0].positionDeltas, "roundtrip position arrays match");
            CHECK(back.targets[0].tangentDeltas==cm.targets[0].tangentDeltas, "roundtrip tangent arrays match");
        }
    }

    // sdk::save rejects invalid morph data (no malformed kSectionMorph written)
    {
        Document bad = doc; std::string serr;
        bad.hasMorph = true; bad.morph.targets.clear();
        MorphTarget bt; bt.name = "x"; bt.vertexCount = 3; bt.channels = kMorphPosition | kMorphTangent;
        bt.positionDeltas = std::vector<float>(9, 0.0f);
        bt.tangentDeltas = std::vector<float>(4, 0.0f);   // wrong size with kMorphTangent bit
        bad.morph.targets.push_back(bt);
        auto badOut = std::filesystem::temp_directory_path() / "unify_morph_bad_save.unify";
        { std::error_code ec; std::filesystem::remove(badOut, ec); }   // clear stale output first
        CHECK(!sdk::save(bad, badOut.string(), serr), "sdk::save rejects invalid morph");
        CHECK(!std::filesystem::exists(badOut), "no malformed file written");
        { std::error_code ec; std::filesystem::remove(badOut, ec); }   // clean up after

        // vertexCount != base POSITION count is rejected (morphMatchesBasePose)
        Document badVc = doc; std::string verr;
        badVc.hasMorph = true; badVc.morph.targets.clear();
        MorphTarget vt; vt.name = "x"; vt.vertexCount = 4; vt.channels = kMorphPosition;
        vt.positionDeltas = std::vector<float>(12, 0.0f);   // valid internally, but base has 3 verts
        badVc.morph.targets.push_back(vt);
        auto badVcOut = std::filesystem::temp_directory_path() / "unify_morph_bad_vc.unify";
        { std::error_code ec; std::filesystem::remove(badVcOut, ec); }
        CHECK(!sdk::save(badVc, badVcOut.string(), verr), "sdk::save rejects vertexCount != base POSITION");
        CHECK(!std::filesystem::exists(badVcOut), "no file written for vertexCount mismatch");
        { std::error_code ec; std::filesystem::remove(badVcOut, ec); }
    }

    std::error_code ec; std::filesystem::remove(tmp, ec);

    if (failures == 0) { std::cout << "morph_test OK\n"; return 0; }
    std::cerr << failures << " checks failed\n"; return 1;
}
