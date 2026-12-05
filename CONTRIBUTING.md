# Contributing to UNIFY

Thanks for your interest. UNIFY is C++17, no required external link-time deps beyond the in-tree public-domain sources.

## CLA (required for PRs)

Before your first contribution is merged, you must sign the **UNIFY Contributor License Agreement**:

- repo copy: [`CLA.md`](CLA.md)
- CLA Assistant uses a **separate gist**: https://gist.github.com/bgzsdzzl/f733c99a3aa92f8c432ab7cb57722cf0

The `license/cla` check on your PR will prompt you. Core purpose: your contribution is covered by **LGPL-3.0-or-later + the repository-wide UNIFY Static Linking Exception**, while you keep your copyright. See `CLA.md §3`. Third-party bundled code stays under its own license.

## PR flow

1. Branch from `main`.
2. Make your change; keep style consistent.
3. **Update docs** if you change behavior or the on-disk format (`docs/spec.md`, `docs/SDK.md`, `README.md`).
4. On-disk format is **not back-compat guaranteed**; provide a migration note if you break it.
5. Open a PR using the template; CI must be green.
6. Sign CLA if prompted; `license/cla` must pass.
7. A `CODEOWNER` reviews; `main` requires CI + CLA before merge.

## Local checks

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
```

or CMake:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## License

UNIFY is `LGPL-3.0-or-later` + UNIFY Static Linking Exception. In-tree third-party: `stb` (public domain), `LZMA SDK` (public domain), `KTX-Software` (Apache-2.0, separate CLI). See `NOTICE`.
