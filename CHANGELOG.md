<!-- SPDX-FileCopyrightText: 2026 bgzsdzzl -->
<!-- SPDX-License-Identifier: LGPL-3.0-or-later -->
# Changelog

All notable changes. UNIFY is pre-1.0 (`0.x`): **no backward-compatibility guarantee**; container `version=1`; sections additive. Released per **one area per version**; docs updated in lockstep. See `docs/spec.md`, `docs/SDK.md`, `README.md`. Feature branch + PR; releases triggered by `v*` tag after PR merge (not direct Releases API); **not 1.0**. Earlier `0.3.x` history not exhaustively restated here.

## [Unreleased]

## [0.4.0] — Morph v2 (tangent deltas)
### Added
- `kMorphTangent = 4` (`unify::MorphChannel`): per-vertex **tangent deltas** in `kSectionMorph=8`, additive; serialized after position/normal; safe deserialize + `validateMorph` finite/size checks; `unify morph` shows `tan=`.
- (`kSectionMorph=8`, `kMorphVersion=1`, `serializeMorph`/`deserializeMorph`, `morph.bin`, `unify pack/unpack`, `sdk::load/save`, `unify validate`.)
### Docs
- `docs/spec.md` §5.2 `kMorphTangent=4` + `tangentDeltas`; `README` Morph v2 0.4; this `CHANGELOG.md`.
### Fixed (PR review, Sourcery + human)
- `serializeMorph` clamps `tangentDeltas` to `3*vertexCount`; `sdk::save` + `packDirectory` **`validateMorph` before serializing and return error on invalid morph** (no malformed `kSectionMorph` written).
- C API `unify_morph_json` now emits **`"tangent"`** alongside `position`/`normal`.
- `makeMorphTarget` can create tangent targets (**appended optional `tangentDeltas` arg, backward-compatible**) + sets `kMorphTangent`.
- Docs no longer conflict: `README` v0.4; `docs/spec.md` §5.2 + §10 Morph v2 0.4 + `kMorphTangent`; UNIFY 0.3→0.4.
- **`cli/version.rc` `0.2.1`→`0.4.0`** (`FILEVERSION`/`PRODUCTVERSION`/`FileVersion`/`ProductVersion`); **`installer/unify.nsi` `PRODUCT_VERSION` default `0.2`→`0.4.0`**; matches C API `UNIFY 0.4.0`. (Ideally share one version value; CI passes `-DPRODUCT_VERSION`.)
### Fixed (2nd PR review round, Sourcery)
- **`morphMatchesBasePose`** + `unify::basePositionCount`: `sdk::save`, `packDirectory`, `DirectoryAdapter::writeDocumentToDirectory`, and `validateDocument` now require **`morph.vertexCount == base POSITION accessor count`** before writing; `sdk::save`/`packDirectory`/directory-adapter **return error, no malformed `kSectionMorph`**. (`validateMorph` alone checks target-internal sizes only.)
- **`DirectoryAdapter::writeDocumentToDirectory`** validates morph before serialization + returns error.
- **`unify.nsi` `VIProductVersion`/`VIFileVersion`**: `VI_VERSION` now defaults to `${PRODUCT_VERSION}.0`, synced with `PRODUCT_VERSION` (no stale `0.2.1.0`).
- **`unify_morph_json`** (C API) `buffer-too-small` on large valid summaries: **Python `morph_targets` retries with a growing output buffer** (C callers pass a bigger `jsonCap`); C API itself cannot grow a caller's buffer.
- `morph_test`: removes stale `badOut` before/after; tests `vertexCount != base POSITION` rejection.
- **`serializeMorph` itself returns `std::vector` and cannot report error**; safety is `validateMorph`+`morphMatchesBasePose` before calling + clamping; standalone misuse can still emit invalid bytes (pre-1.0 no-compat). C API `unify_morph_json` now includes `tangent`.
### Versioning
- minor `0.3.6 -> 0.4.0`; `version=1` unchanged; **not 1.0**; pre-1.0 no backward-compat.

## [0.3.x] — (prior; summarized, not per-patch)
- `kSectionMorph=8` Morph targets; `kSectionSkinning=7` Skinning v2 (N-bone + DQS + repair + f32/u16); restrained shader-chain `shader-check` + SPIR-V sidecar (no embedded compiled output; HLSL authoritative); stable **C ABI `unify_c`, `unify_abi_version=1`** + **Python `bindings/python`**; Blender + UE integration; C++17 + additive sections; `version=1`, pre-1.0.
- Real fixes: `b.IOR`, raytrace `EvaluateSurfaceRT` nesting/`}` order, CLI skinning-v2 load; container CRC/LZMA hardening.
- Distribution/signing hardened to `v0.3.6`: **`osslsigncode` 2.16** (`mtrojnar/osslsigncode`, not old choco), **built-in RFC3161 TSA, no remote timestamp, no hang** (`-TSA-key/-TSA-certs`, `Kill`, `timeout-minutes`, `UNIFY_CODESIGN_PFX_*` + `UNIFY_TSA_*`, offline UNIFY Root CA + EKU=timeStamping TSA cert, root trust), CI YAML no duplicate keys, `UNIFY_CODESIGN_PFX_PASS`, CI download `mtrojnar` zip + `UNIFY_OSSLSIGNCODE`. (`signtool+Kill` also works.) Details in `docs/spec.md` + `installer/`.
