# UNIFY 材质/模型交换格式规范 v0.1

> 目标：几何 + BSDF 材质塞进一个文件；材质以 HLSL 风格着色源码保存，可手写、可 diff、可版本控制。
> 首版范围：几何 + 材质。骨骼/动画/DCC 插件见「二期」。

## 1. 容器布局

所有整数小端。文件末尾是整文件 CRC32（覆盖前面所有字节）。

```
offset 0   magic   8B  = "UNIFY\r\n\x1A"
offset 8   version u16 = 1
offset 10  flags   u16 = 0
offset 12  count   u32 段数量
offset 16  段表    count × 20B:
             id u16, reserved u16, offset u32, size u32, crc32 u32
随后       段数据（按段表顺序）
末尾        u32 整文件 CRC32
```

段 ID：`1=manifest`（文本清单），`2=geometry`（裸二进制），`3=material`，`4=resources`，`5=skeleton`（骨骼二进制），`6=animation`（动画二进制）。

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
| accessor | `type: float\|float2\|float3\|float4\|uint16\|uint32`、`count: N`、`offset: N` |
| material | `source: "red.hlsl"`、`param: NAME TYPE [values]`、`texture: NAME SEMANTIC RESOURCE`、`bsdf: <index>`（子子项 `type` / `weight` / `bind`） |

`param` 类型：`float/float2/float3/float4`（后跟 1~4 个浮点）、`int`、`bool`。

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

BSDF 类型：`1=diffuse, 2=glossy, 3=glass, 4=metal, 5=subsurface, 6=emissive, 7=transmission, 8=coat, 9=layered, 10=sheen, 11=anisotropic, 12=thinfilm, 13=specular`。每个 lobe 是层栈中的一层，`weight` ∈ [0,1]，`binds` 引用材质的 param 名或 texture semantic。HLSL 源码原样保留，BSDF 声明让目标端不必从源码猜结构。

`shader_source` 是 HLSL 文本**原样保存**，不做编译、不做重写。

## 4. 着色源码约定

约定入口函数（目标端据此生成具体着色器）：

```hlsl
void EvaluateSurface(in SurfaceData s, out BSDF bsdf);
```

- `SurfaceData` 承载插值后的表面数据（BaseColor / Roughness / Metallic / Normal 等）。
- `BSDF` 是目标端的 BSDF 输出结构；格式**不规定其内部字段**，只规定入口名与语义方向。
- uniform 参数由 manifest 的 `param` 声明，目标端按名字绑定。
- 源码字符串可含任意 HLSL 代码；`validate` 只检查非空与入口名警告，不做语法编译。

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

关键帧时间/值存在 geometry 段的 accessor 里：`time` 必须是 `float`；`translation` 为 `float3`，`rotation` 为 `float4`，`scale` 为 `float3`。

蒙皮权重同样走 accessor：每顶点 `jointsAccessor` 为 `uint16x4`（4 个 bone index），`weightsAccessor` 为 `float4`（4 个权重，前 4 个槽按权重降序）。`skin.joints` 把 bone index 映射到 `joint[]`。两套数据各自连续存放，不能交错。

manifest 对应语法（三级缩进）：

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

## 7. resources 段

```
u32 magic "RES\0" (0x00534552)
u32 resource_count
for each:
  str name, str semantic, str file, u32 format (1=raw, 2=PNG, 3=KTX2/ETC1S), u32 size, u32 crc32
  bytes[size]   // 紧跟条目，无需预先算偏移
```

manifest 对应：

```
resource: 0
  name: "albedo.png"
  semantic: "Albedo"
  file: "albedo.png"
  format: 1
```

材质里用 `texture: Albedo Albedo 0` 引用资源索引。`pack` 从 `textures/<file>` 读文件。

默认策略（PNG）：用 stb_image 解码 / stb_image_write 编码 PNG，**仅当严格小于原文件时才替换**（`format=2`，扩展名 `.png`），否则保留原始字节（`format=1`）——保证纹理永不增大。

可选策略（KTX2）：设环境变量 `UNIFY_TEX_CODEC=ktx2` 且 `UNIFY_TOKTX=<toktx.exe 路径>` 时，先用 toktx 编码 ETC1S KTX2（`--encode etc1s --clevel 1 --qlevel 128`）；仍只在更小时采用（`format=3`，扩展名 `.ktx2`），否则回退 PNG/原始。实测 4K JPG 2.01MB → KTX2 478KB（-76%）。

`unpack` 按 `format` 写回对应扩展名。每个资源独立 CRC32。KTX2 是 GPU 格式，Blender 导入器会用 `ktx.exe extract --transcode rgba8` 转回 PNG（`UNIFY_KTX` 可指定路径）。

## 8. 校验规则

- 容器 magic / version / 整文件 CRC / 各段 CRC 不符 → 拒绝加载。
- accessor：`offset + byteSize × count` 不得越出 geometry 段。
- mesh/node/primitive 的索引引用必须存在；indices accessor 必须是 `uint16` 或 `uint32`。
- material：源码非空；缺 `EvaluateSurface` 给警告。
- joint：`parent` 为 `-1` 或合法索引；skin 的 `root` / `joints` 索引合法。
- animation：sampler 的 time/value accessor 存在且 time 为 `float`；channel 的 `targetJoint` / `sampler` 索引合法。
- material 的 `texture` 引用的 resource 索引必须存在；每个资源的 CRC32 必须匹配。
- skin 的 `jointsAccessor` 必须是 `uint16x4`，`weightsAccessor` 必须是 `float4`，且索引存在。

## 9. CLI

```
unify example <dir>             生成示例工程
unify example-rig <dir>         生成骨骼+动画示例
unify pack <dir> <out.unify>    目录 → 容器
unify unpack <in.unify> <dir>   容器 → 目录
unify validate <file>           结构化校验
unify info <file>               摘要
```

## 10. 当前限制

- 不做 HLSL 编译器（只存源码 + 结构校验）。
- 蒙皮权重不交换（各物理/引擎实现不同），只交换骨架、逆绑定矩阵和动画通道。
- 纹理默认 PNG 无损压缩，可选 KTX2/ETC1S 有损 GPU 压缩；两者都只在不增大时采用。语义覆盖 Albedo/Roughness/Metallic/Normal，Blender 端 Normal 自动经 `ShaderNodeNormalMap` 接入 BSDF Normal。
- PNG 编解码用公共领域单头文件 `stb_image.h` / `stb_image_write.h`（`third_party/stb/`）；KTX2 用 KTX-Software 的 `toktx.exe` / `ktx.exe`（`third_party/ktx/bin/`），仅可选路径需要。
- 零第三方依赖，C++17，跨边界全部扁平 POD + 显式小端。

## 11. 集成层

- `integrations/blender/unify_export.py`：Blender Python 薄适配层，只负责采集 bpy 数据并调用 C++ CLI 打包，格式逻辑仍在核心库。
- `integrations/unreal/UnifyImporter/`：UE 5.x Editor 模块 C++ 骨架，含 `UUnifyAsset`、`UUnifyImportFactory`（`.unify` 导入）、`UUnifyBlueprintLibrary`（`ParseUnifyFile`）。需拷入 UE 项目的 `Plugins/` 目录编译。
