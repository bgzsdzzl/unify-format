<p align="center">
  <img src="assets/unify_logo.svg" alt="UNIFY" width="520" />
</p>

统一资产交换格式 v0.3：**几何 + BSDF 材质 + 骨骼 + 蒙皮权重 + Morph targets + 动画 + 纹理**装进一个文件；材质以 HLSL 风格源码保存（可手写、可 diff、可版本控制），BSDF 语义直接声明成层栈，目标端不必从源码猜。C++17，可嵌入主项目；并提供稳定 **C ABI** + **Python** 绑定。

## 特性

- **几何**：共享顶点、accessor 存裸 float/uint16，Blender 导出按 (顶点/法线/UV) 焊接，避免 loop 展开的 3 倍膨胀
- **材质**：HLSL 源码原样存 + 参数表 + 纹理 + **BSDF 层栈**（diffuse/glossy/glass/metal/subsurface/emissive/transmission/coat/layered/sheen/anisotropic/thinfilm/specular）
- **混合着色器**：按层栈生成能量守恒的 HLSL，编译期 permutation（full/lite × raster/raytrace），零权重层静态剔除
- **纹理**：默认 PNG（只在更小时替换），可选 KTX2/ETC1S
- **骨骼动画**：joints + 逆绑定矩阵 + 关键帧通道；**v1 每顶点 4 权重** + **Skinning v2（0.2）N-bone + 双四元数 DQS + 权重诊断/修复 + Float32 无损/UInt16 量化 + LZMA**（见 docs/spec.md §5.1；`include/unify/skinning.h`，`kSectionSkinning=7 + sdk::load/save + pack/unpack + validate + `unify skin-upgrade``）
- **Morph targets（0.3 + Morph v2 0.4）**：可选 additive `kSectionMorph=8` blend shapes（每顶点 position/normal/**tangent `kMorphTangent=4`** 相对位移，`morph.bin`，见 docs/spec.md §5.2；`include/unify/morph.h`，`unify morph`）
- **可选克制着色链**：HLSL 源码 + 生成变体始终权威；可选外部 **DXC** 语法检查 `unify shader-check` + SPIR-V **旁车** `unify shader-spirv`，**不向资产嵌入编译产物**，资产仍通用（docs/spec.md §4）
- **语言绑定**：稳定 **C ABI**（`include/unify/c_api.h`，共享库 `unify_c`→`unify.dll`/`libunify.so`）+ **Python** ctypes（`bindings/python`，`unify.pack/validate/info/morph_targets/shader_check/shader_spirv`）
- **SDK**：`IAssetAdapter` 四个回调即可让自有资产类型进/出 UNIFY，CMake `add_subdirectory` 直接嵌入

## 目录

```
docs/spec.md                  格式规范（段布局/材质/骨骼/蒙皮/动画）
docs/SDK.md                   SDK 接入指南
include/unify/unify.h         核心 API + 数据结构
include/unify/sdk.h           SDK 高层 API + 特化点
src/                          容器/manifest/材质/骨骼/动画/纹理/着色器生成/打包/SDK
cli/                          CLI 入口
CMakeLists.txt / cmake/       CMake 嵌入（add_subdirectory 或 include）
scripts/build.ps1             MSVC 构建 + 端到端自检（obj 统一输出到 build/）
examples/simple_mesh/         基础示例
examples/skinned_character/   骨骼 + 蒙皮权重 + 动画示例
examples/sdk_hello/           SDK 适配器最小示例（.mymesh ↔ .unify）
integrations/blender/         Blender Python 薄导入/导出器（含高级 BSDF 层）
integrations/unreal/          UE 5.x C++ 导入器插件骨架
bindings/python/              Python ctypes 绑定（稳定 C ABI，unify.dll/libunify.so）
third_party/stb/              PNG 编解码（公共领域单头）
third_party/ktx/              KTX2 CLI（可选）
build/                        unify.exe 与自检产物（含生成的 shader 变体）
```

## 构建

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
```

脚本自动探测 VS 工具链，编译后依次跑示例打包/校验/解包、SDK 双向转换、shader 变体导出。中间 `.obj` 统一落在 `build/`，不污染根目录。

## CLI

```powershell
build\unify.exe example     examples\simple_mesh
build\unify.exe example-rig  examples\skinned_character
build\unify.exe pack        examples\skinned_character build\rigged.unify
build\unify.exe validate    build\rigged.unify
build\unify.exe unpack      build\rigged.unify build\unpacked
build\unify.exe info        build\rigged.unify
build\unify.exe shaders     build\rigged.unify build\shaders   # 列出/导出生成的着色器变体
build\unify.exe morph       build\rigged.unify                 # 列出 morph targets（kSectionMorph=8）
build\unify.exe shader-check build\rigged.unify dxc.exe        # 可选：外部 DXC 语法检查（不改资产）
build\unify.exe shader-spirv build\rigged.unify build\spv dxc.exe  # 可选：SPIR-V 旁车
```

## 材质约定

HLSL 源码原样存进容器，入口 `EvaluateSurface(in SurfaceData, out BSDF)`。BSDF 语义在 manifest 里显式声明：

```
material: "AdvancedPBR"
  bsdf: 0
    type: diffuse
    weight: 0.4
    bind: BaseColor
  bsdf: 1
    type: coat
    weight: 0.8
    bind: CoatWeight
```

基础层按权重归一化（能量守恒），覆盖层用 `over*f + base*(1-f)` 层叠，emissive 加法贡献。`unify shaders` 会生成 `raster_full` / `raytrace_full`（必要时加 `lite` 变体），全部 `#ifdef` 静态门控。

纹理走 `resources` 段：`texture: Albedo Albedo 0` 引用 `resource: 0`。打包时默认转 PNG（stb 单头库），**只在更小时替换**，否则保留原格式——保证不会变大。可选 KTX2/ETC1S：

```powershell
$env:UNIFY_TEX_CODEC = 'ktx2'
$env:UNIFY_TOKTX = 'F:\UNIFY\third_party\ktx\bin\toktx.exe'
build\unify.exe pack <dir> <out.unify>
```

Blender 端从 Principled BSDF 抓取贴图与全部高级层（coat/emissive/transmission/subsurface/sheen/anisotropic/thinfilm/specular），导入时若有 KTX2 用 `ktx.exe` 转回 PNG 再还原节点。

## SDK 接入

```cmake
add_subdirectory(path/to/unify)
target_link_libraries(my_app PRIVATE unify_sdk)
```

实现 `IAssetAdapter` 的四个方法注册进 `Pipeline`，或用高层 API `sdk::load/save/validate`。详见 `docs/SDK.md`。

## 与 glTF / FBX 对比（实测 Suzanne + 9 层材质 + 3 张 512² 贴图，含内嵌贴图）

| | GLB | FBX (embedded) | UNIFY (+LZMA) |
|---|---|---|---|
| 大小 | 1,616,656 B | 930,044 B | **713,662 B** |
| subsurface / thinfilm 层 | 无标准扩展，丢失 | 非标准属性，跨工具不保证 | 完整保留 |
| 层栈/权重 | 固定 PBR 模型 | 非 BSDF 语义 | 任意层栈 + 权重 + 编译期 shader 变体 |
| 着色源码 | 无 | 无 | HLSL 原样 + 生成变体 |

FBX 尺寸取 `embed_textures=True + path_mode=COPY` 内嵌版本；不内嵌贴图时 FBX 仅 408,172 B，但纹理留外部文件。

详见 `docs/spec.md`、`scripts/make_compare_model.py`、`scripts/fbx_compare.py`。
