<!-- SPDX-FileCopyrightText: 2026 bgzsdzzl -->
<!-- SPDX-License-Identifier: LGPL-3.0-or-later -->

# UNIFY 材质/模型交换格式规范

- **文档版本**：0.3（重写，与代码对齐）
- **容器格式版本**：`version = 1`（`kVersion`），**无向后兼容保证**
- **底层**：C++17，跨边界全部扁平 POD + 显式**小端**；核心零必需第三方运行时依赖
- **许可**：`LGPL-3.0-or-later` + **UNIFY Static Linking Exception**（见 `LICENSE` / `COPYING.LESSER` / `NOTICE`）

> 目标：**几何 + BSDF 材质 + 骨骼 + 蒙皮 + 动画 + 纹理** 塞进一个**可校验、可无损压缩、可嵌入**的单文件。
> 材质以 **HLSL 风格着色源码**保存，可手写、可 diff、可版本控制；**不做 HLSL 编译器**。
> 现状：骨骼 / 动画 / **蒙皮权重** / DCC（Blender）与引擎（Unreal）集成**均已在范围内**（见 §5 §6 §10 §11）。

---

## 1. 容器布局（字节级，权威以 `src/container.cpp` 为准）

所有整数**小端**。结构：

```
offset 0   magic   8B  = 'UNIFY' '\r' '\n' 0x1A
offset 8   version u16 = 1
offset 10  flags   u16 = 0            // 保留
offset 12  count   u32 段数量 (n)

offset 16  段表    n × 20B（**20 字节**，不是 16）：
              id        u16
              comp      u16   // 0 = raw；1 = LZMA (kCompressionLZMA)
              offset    u32   // 段数据起始（文件内绝对偏移）；首段 offset = 16 + 20*n
              size      u32   // **存储（打包后）字节数**；若 comp=LZMA 为压缩后长度
              crc32     u32   // **未压缩段数据**的 CRC32（IEEE，初值/终值 ~0）
              reserved  u32   = 0    // 第 5 字段，补足 20 字节

随后       段数据（按段表顺序；每段存储 size 字节）
末尾       u32 整文件 CRC32（覆盖**其前所有字节**，不含本字段）
```

### 1.1 无损 LZMA 压缩（每段独立，可逆）

- 写入时**逐段尝试 LZMA**（LZMA SDK，公共领域，C 源码内嵌 `third_party/lzma`，level 9 / dict 1<<24）。
- **仅当打包后严格小于原始时采用**（`comp=1`），否则 `comp=0` 原样存储。**完全无损可逆**。
- `comp=1` 的段数据布局：

```
  u32 origLen                      // 未压缩长度（小端）
  u8  lzmaProps[5]                 // LZMA_PROPS_SIZE=5
  u8  lzmaData[size - 4 - 5]       // 压缩流
```

- `crc32` 始终是**解压后**数据的 CRC32；读取时先解压再校验。
- **纹理内部**另有自己的 PNG/KTX2 编码（见 §7），与容器 LZMA **叠加、互不替代**。

### 1.2 段 ID

`1=manifest`（UTF-8 文本），`2=geometry`（裸二进制），`3=material`，`4=resources`，`5=skeleton`（骨骼二进制），`6=animation`（动画二进制），`7=skinning-v2`（**可选 additive**，见 §5.1；`unify::kSectionSkinning` + `Document::hasSkinningV2` + `sdk::load/save` + `unify pack/unpack` + `unify validate` + `unify skin-upgrade`），`8=morph`（**可选 additive**，见 §5.2 Morph targets；`unify::kSectionMorph` + `Document::morph/hasMorph` + `serializeMorph/deserializeMorph` + `unify pack/unpack`（`morph.bin`）+ `unify validate` + `unify morph`）。

---

## 2. manifest（文本清单）

UTF-8 行格式，缩进 2 空格表示子项，`#` 开头为注释。顶层键：

```
name: "场景名"
version: 1
node: <name> / mesh: <name> / primitive: <index> / accessor: <index> / material: <name>
```

子键按当前顶层项解释：

| 父项 | 子键 |
|---|---|
| node | `translation: x y z`、`rotation: x y z w`、`scale: x y z`、`mesh: <index>` |
| mesh | `primitive: <index>` |
| primitive | `topology: triangles\|lines\|points`、`material: <index>`、`indices: <accessor>`、`attribute: SEMANTIC <accessor>` |
| accessor | `type: float\|float2\|float3\|float4\|uint16\|uint32\|uint16x4`、`count: N`、`offset: N` |
| material | `source: "red.hlsl"`、`param: NAME TYPE [values]`、`texture: NAME SEMANTIC RESOURCE`、`bsdf: <index>`（子子项 `type` / `weight` / `bind`） |

`param` 类型：`float/float2/float3/float4`（后跟 1~4 个浮点）、`int`、`bool`。
蒙皮/动画扩展顶层键见 §5 §6。

---

## 3. material 段

```
u32 magic "MAT\0" (0x004D4154)
u32 material_count
for each:
  str name, str source, str shader_source   // str = u32 len + bytes
  u32 param_count
  for each: str name, u8 type, value bytes
  u32 texture_count
  for each: str name, str semantic, u32 resource
  u32 lobe_count
  for each: u8 type, f32 weight, u32 bind_count, str binds[]
```

**BSDF 类型**：`1=diffuse, 2=glossy, 3=glass, 4=metal, 5=subsurface, 6=emissive, 7=transmission, 8=coat, 9=layered, 10=sheen, 11=anisotropic, 12=thinfilm, 13=specular`。
每个 lobe 是层栈中的一层，`weight ∈ [0,1]`，`binds` 引用材质的 **param 名**或 **texture semantic**。

- `shader_source` 是 HLSL 文本**原样保存**，不做编译、不做重写。
- HLSL 源码原样保留 + BSDF 声明让目标端**不必从源码猜结构**。

---

## 4. 着色源码约定 + 着色器生成

约定入口函数（目标端据此生成具体着色器）：

```hlsl
void EvaluateSurface(in SurfaceData s, out BSDF bsdf);
```

- `SurfaceData` 承载插值后的表面数据（BaseColor / Roughness / Metallic / Normal 等）。
- `BSDF` 是目标端的 BSDF 输出结构；格式**不规定其内部字段**，只规定入口名与语义方向。
- uniform 参数由 manifest 的 `param` 声明，目标端按名字绑定。
- 源码字符串可含任意 HLSL；`validate` 只检查非空与入口名警告，**不做语法编译**。

**混合 shader 生成**（`src/shader_gen.cpp`，CLI `unify shaders`）：对每个材质生成两套 `.hlsl`——
`<name>_raster_full.hlsl` 与 `<name>_raytrace_full.hlsl`（raster/raytrace 双后端），保留原 BSDF 语义。

**可选、克制的预编译**（`src/shader_compile.cpp`，CLI `unify shader-check` / `unify shader-spirv`，头 `include/unify/shader_compile.h`）：
- **HLSL 源码 + 生成变体始终是权威、可移植表示**；**不向 `.unify` 资产嵌入任何编译后二进制**。资产本身不要求宿主编译过着色器。
- 仅当显式调用时，用**外部 DXC**（`UNIFY_DXC` / 参数 / PATH，像可选 KTX2 `toktx` 一样不静态链）对每个生成 variant 做**语法检查**（`shader-check`），或产出 **SPIR-V 旁车文件**到目录（`shader-spirv`，`.spv`，**不进资产**）。DXC 不可用时优雅降级，资产仍完全可用。
- `shader-check`/`shader-spirv` 只在生成 wrapper 之上追加一个平凡 `SV_Target` 入口，**不修改原着色源码**。

---

## 5. skeleton 段

```
u32 magic "SKL\0" (0x004C4B53)
u32 joint_count
for each joint:
  str name, i32 parent (-1 = root), f32 inverseBindMatrix[16]  // column-major
u32 skin_count
for each skin:
  str name, u32 joint_count, u32 joints[], i32 rootJoint
  u32 jointsAccessor, u32 weightsAccessor  // 0xFFFFFFFF = none
```

逆绑定矩阵精度可放宽（按目标引擎重算即可）。

### 蒙皮权重（已交换，不再“只交换骨架”）

- 走 **geometry accessor**：每顶点 `jointsAccessor` = **`uint16x4`**（4 个 bone index），`weightsAccessor` = **`float4`**（4 个权重，前 4 槽按权重降序）。
- `skin.joints` 把 bone index 映射到 `joint[]`；两套数据**各自连续存放，不能交错**。
- `jointsAccessor`/`weightsAccessor` 可为 `0xFFFFFFFF` 表示无。
- **保留** v1 4-bone 作为 baseline；v2 用 §5.1 加 N-bone + DQS + repair，不破坏 v1。

### 5.1 Skinning v2（`kSectionSkinning=7`，UNIFY 0.2）

**API**：`include/unify/skinning.h` + `src/skinning.cpp`（`unify_core`），`unify::SkinningV2`；**已接进 `unify::Document::skinningV2/hasSkinningV2` + `sdk::load/save` + `unify pack/unpack`（`skinning.bin`）+ `unify validate` + `unify skin-upgrade <in> <out> [N] [lbs|dqs] [f32|u16]`（v1→v2 + re-normalize + trim + DQS）**。

- **N-bone**：每顶点**任意 N 个** `SkinningInfluence{uint16 joint; float weight;}`，稀疏 `vertexOffsets` + 连续 `influences`；`maxInfluences=4` 兼容、`=N`、`=0` 不限；不再 `uint16x4` 硬限。`maxInfluencesPerVertex`/`min`/`avg`/`jointsUsed`。
- **蒙皮模式**：`SkinningMode::LBS` / `SkinningMode::DQS`（**双四元数** `unify::DualQuaternion`、`makeDualQuaternion`、`blendDQ`(hemisphere)、`dqsTransformPoint`；LBS 仍可用）。
- **权重修复 `sanitizeVertex`**：丢 `NaN/Inf/<=0`、丢非法 joint、合并重复 joint、按权重降序（tie joint 升序）、trim 到 N、**重归一化 sum=1**；空顶点保留。
- **尺寸可观**：`WeightFormat::Float32`（无损）或 `WeightFormat::UInt16`（**归一化 quantized `sum=65535`**，反归一化），叠加容器每段 LZMA。`serializeSkinningV2`/`deserializeSkinningV2`；`analyzeSkinningV2` `estimatedBinaryBytes`。v1 4-bone 24B/vertex baseline；v2 sparse 平均 <N 常更小；UInt16 比 Float32 省。
- **校验/修复**：`unify::buildSkinningV2` + `SkinningStats`（invalidJoints/droppedInfluences/zeroWeightsRemoved/renormalizedVertices/nonNormalizedVertices）。
- **测试**：`tests/skinning_v2_test.cpp`（N + sanitize + DQS identity/translation + quantization + serialize + size）。

manifest（三级缩进）：

```
joint: 0
  name: "Hips"
  parent: -1
  inverseBind: 1 0 0 0 ... (16 floats)
skin: 0
  name: "CharacterSkin"
  root: 0
  joints: 0 1 2
  jointsAccessor: 7
  weightsAccessor: 8
```

---

### 5.2 Morph targets（`kSectionMorph=8`，UNIFY 0.3 + Morph v2 0.4）

可选 additive 自包含段（**不破坏基础几何/蒙皮**；目标端可选读）。`unify::MorphData` / `MorphTarget`（`include/unify/morph.h`），权威源 `src/morph.cpp`。`pack` 读 `morph.bin`、`unpack` 写 `morph.bin`；`sdk::load/save` 对称；`unify validate` 校验；`unify morph <file>` 列出。

二进制（小端，与容器每段 LZMA/CRC 叠加）：

```
u16 magic "MO" (kMorphMagic=0x4F4D)
u16 version = 1 (kMorphVersion)
u32 targetCount
for each:
  str name (u32 len + UTF-8 bytes)
  u32 vertexCount                    // 必须等于基础网格 POSITION accessor count
  u32 channels                       // bit0 kMorphPosition=1, bit1 kMorphNormal=2, bit2 kMorphTangent=4 (Morph v2)
  f32 positionDeltas[3*vertexCount]  // if bit0; 每顶点 xyz 相对位移
  f32 normalDeltas[3*vertexCount]    // if bit1; 每顶点 xyz 法线位移
  f32 tangentDeltas[3*vertexCount]   // if bit2; 每顶点 xyz 切线位移（Morph v2，`kMorphTangent=4`）
```

校验：name 非空、`vertexCount>0`、delta 数量精确 `3*vertexCount`、**所有 float 有限**、channels 位一致、无 trailing bytes、`vertexCount == base POSITION count`。反序列化对恶意输入做边界检查（不越界、先校验再分配）。

---

## 6. animation 段

```
u32 magic "ANM\0" (0x004D4E41)
u32 clip_count
for each clip:
  str name
  u32 sampler_count
  for each: u32 timeAccessor, u32 valueAccessor, u8 interpolation (0=linear,1=step,2=cubic)
  u32 channel_count
  for each: u32 targetJoint, u8 path (0=translation,1=rotation,2=scale), u32 sampler
```

- 关键帧时间/值在 geometry accessor：`time` 必须 `float`；`translation`=`float3`，`rotation`=`float4`，`scale`=`float3`。
- manifest：

```
animation: "IdleWave"
  sampler: 0
    time: 4
    value: 5
    interpolation: linear
  channel: 0
    target: 2
    path: translation
    sampler: 0
```

---

## 7. resources 段（纹理）

```
u32 magic "RES\0" (0x00534552)
u32 resource_count
for each:
  str name, str semantic, str file, u32 format (1=raw, 2=PNG, 3=KTX2/ETC1S), u32 size, u32 crc32
  bytes[size]   // 紧跟条目，无需预先算偏移
```

manifest：

```
resource: 0
  name: "albedo.png"
  semantic: "Albedo"
  file: "albedo.png"
  format: 1
```

材质用 `texture: Albedo Albedo 0` 引用资源索引。`pack` 从 `textures/<file>` 读文件。每个资源独立 CRC32。

**纹理编码（与容器 LZMA 叠加）**：
- **默认 PNG 无损**：stb 解码/编码，**仅当严格小于原文件时替换**（`format=2` `.png`），否则保留原始字节（`format=1`）——**纹理永不增大**。
- **可选 KTX2/ETC1S（有损 GPU 压缩）**：`UNIFY_TEX_CODEC=ktx2` + `UNIFY_TOKTX=<toktx 路径>` 时用 `toktx --encode etc1s --clevel 1 --qlevel 128`；仍**只在更小时采用**（`format=3` `.ktx2`），否则回退 PNG/原始。
- 语义覆盖 `Albedo/Roughness/Metallic/Normal`；Blender 端 Normal 自动经 `ShaderNodeNormalMap` 接入 BSDF Normal。
- `unpack` 按 `format` 写回对应扩展名。KTX2 是 GPU 格式，Blender 导入用 `ktx extract --transcode rgba8` 转回 PNG（`UNIFY_KTX` 可指定路径）。

---

## 8. 校验规则（`unify validate`）

- 容器 magic / version / **整文件 CRC** / 各段 CRC 不符 → 拒绝加载；`comp=1` 解压失败 → 拒绝。
- accessor：`offset + byteSize × count` 不得越出 geometry 段。
- mesh/node/primitive 索引引用必须存在；indices accessor 必须 `uint16`/`uint32`。
- material：源码非空；缺 `EvaluateSurface` 给警告。
- joint：`parent` 为 `-1` 或合法索引；skin 的 `root`/`joints` 索引合法。
- animation：sampler time/value accessor 存在且 time 为 `float`；`targetJoint`/`sampler` 索引合法。
- material `texture` 引用的 resource 索引必须存在；每个资源 CRC32 匹配。
- skin 的 `jointsAccessor` 必须 `uint16x4`，`weightsAccessor` 必须 `float4`，且索引存在。
- `kSectionSkinning=7`（Skinning v2）：magic + mode + weightFormat + maxInfluences + jointCount + vertexOffsets + influences；joint < jointCount；sum=1（Float32）/ sum=65535 再归一化（UInt16）；N≤...；见 §5.1。

---

## 9. CLI

```
unify example <dir>             生成示例工程
unify example-rig <dir>         生成骨骼 + 动画 + 蒙皮示例
unify pack <dir> <out.unify>    目录 → 容器（逐段尝试无损 LZMA）
unify unpack <in.unify> <dir>   容器 → 目录
unify validate <file>           结构化校验
unify info <file>               摘要
unify shaders <file> <outdir>   导出 raster + raytrace 两套 HLSL
unify morph <file>              列出 morph targets（kSectionMorph=8）
unify shader-check <file> [dxc] 用外部 DXC 校验生成 HLSL（可选，不改资产）
unify shader-spirv <file> <dir> [dxc] 产出可选 SPIR-V 旁车（不进资产）
```

可嵌入 **C++17 SDK**：CMake target `unify_sdk`，头 `<unify/sdk.h>` + `<unify/unify.h>`；接入/特化见 `docs/SDK.md`。
**语言绑定**：稳定 **C ABI**（`include/unify/c_api.h`，共享库 CMake `unify_c`，`unify_abi_version`/`unify_validate_file`/`unify_file_info_json`/`unify_pack`/`unify_unpack`/`unify_morph_json`/`unify_shader_check`/`unify_shader_spirv`，扁平 POD+buffer，无 C++ 跨界）；**Python** ctypes 包 `bindings/python`（`unify.pack/validate/info/morph_targets/unpack/shader_check/shader_spirv`，见 `bindings/python/README.md`）。

---

## 10. 当前限制（如实）

- **不做 HLSL 编译器**（权威仍是源码 + 结构校验 + 生成双后端 `.hlsl`；编译/链接留给宿主引擎）。**可选且克制**地用外部 DXC 做语法检查 / 产出 SPIR-V 旁车（§4），**不向资产嵌入编译产物**、不要求预编译才能用，保持 UNIFY 资产通用。
- **容器 LZMA 无损，但纹理可选 KTX2/ETC1S 有损**；PNG 默认无损；两者都**仅在不增大时采用**；`format=1` 原始字节始终可选。**不要声称全文件纯无损**，要区分“容器无损”与“可选有损纹理”。
- **蒙皮权重已交换**：v1 每顶点 4 bone + 4 weight；**Skinning v2（UNIFY 0.2）N-bone + DQS + 修复 + uint16 可选**（§5.1）；**不保证跨引擎物理/绑定实现完全一致**，逆绑定矩阵可按目标重算。（旧 spec §10“蒙皮权重不交换”已废弃。）
- **Morph targets（UNIFY 0.3 + Morph v2 0.4，`kSectionMorph=8`）已交换**：可选 additive blend shapes（每顶点 **position/normal/tangent `kMorphTangent=4`** 相对位移，`vertexCount==base POSITION count`），§5.2。基础几何仍权威，目标端可选读。**pre-1.0 无向后兼容；不读新 `kMorphTangent` 的旧 reader 不保证读新数据，可 repack 修复。**
- **零必需第三方（核心）**；PNG 用公共领域 stb（`third_party/stb`）；容器压缩用公共领域 **LZMA SDK**（`third_party/lzma`）；KTX2 用 KTX-Software **独立二进制 `toktx`/`ktx`**（Apache-2.0，**不静态链进 UNIFY**，`third_party/ktx/bin`，仅可选路径需要）。
- C++17，跨边界全部扁平 POD + 显式小端；`version=1`，**无向后兼容保证**。
- spec §1 旧描述（16 字节表项 / 无 comp / 无 LZMA / `reserved u16`）已**与代码不符，本版更正**为 **20 字节表项 + comp u16 + reserved u32 + 每段 LZMA**。

---

## 11. 集成层

- `integrations/blender/unify_export.py` / `unify_import.py`：Blender Python 薄适配层，只采集 bpy / 写回，**格式逻辑仍在核心库**；`.unify` 导入导出。
- `integrations/unreal/UnifyImporter/`：UE 5.x Editor C++ 模块，含 `UUnifyAsset`、`UUnifyImportFactory`（`.unify`）、`UUnifyBlueprintLibrary`（`ParseUnifyFile`）；拷入 `Plugins/` 编译；**黑屏需 `-d3d11` 启动**。
- **语言绑定**：稳定 C ABI + Python `bindings/python`（§9）；Blender/UE 仍走各自集成。
- 许可：LGPL-3.0-or-later + UNIFY Static Linking Exception；贡献见 `CLA.md`；第三方见 `NOTICE`。
