# UNIFY Python binding (ctypes)

Thin Python layer over UNIFY's **stable C ABI** (`include/unify/c_api.h`, shared
`unify.dll` / `libunify.so` / `libunify.dylib`, CMake target `unify_c`). The asset
format stays authoritative and portable; no C++ types cross the boundary, nothing
is embedded, nothing is rewritten. Optional shader compilation still uses external
DXC as a restrained sidecar.

## Build the native library

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target unify_c
```

This produces `unify.dll` (Windows) / `libunify.so` (Linux) / `libunify.dylib` (macOS).

## Use

```python
import sys
sys.path.insert(0, "bindings/python")
import unify

unify.load()                       # auto-discovers, or set UNIFY_LIB=/path/to/unify.dll
print(unify.version(), unify.abi_version())

unify.pack("scene_dir", "scene.unify")          # pack (lossless container LZMA)
errs = unify.validate("scene.unify")            # [] if valid, else list of messages
info = unify.info("scene.unify")                # sections, counts, morph, skinningV2...
unify.unpack("scene.unify", "out_dir")

print(unify.morph_targets("scene.unify"))       # kSectionMorph=8 blend shapes

# optional restrained shader compilation (external DXC; asset unchanged)
print(unify.shader_check("scene.unify", dxc=r"C:\VulkanSDK\Bin\dxc.exe"))
print(unify.shader_spirv("scene.unify", "spv_out", dxc="dxc"))   # sidecar .spv files
```

Explicit path: `unify.load(r"build/Release/unify.dll")`, or env `UNIFY_LIB`.

## Test

```sh
UNIFY_LIB=build/Release/unify.dll python bindings/python/test_bind.py
```

No third-party Python packages required.
