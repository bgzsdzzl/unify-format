# UNIFY

统一资产交换格式 v0.1：**几何 + BSDF 材质**装进一个文件，材质以 HLSL 风格源码保存（可手写、可 diff、可版本控制）。零第三方依赖，C++17。

当前范围内不碰 DCC 插件、不做 HLSL 编译器、不做骨骼动画。

## 目录

```
docs/spec.md                格式规范（几何/材质/骨骼/蒙皮权重/动画/段布局）
include/unify/              公共头
src/                        容器 / manifest / 材质 / 骨骼 / 动画 / 打包 / 示例
cli/                        CLI 入口
scripts/build.ps1           MSVC 构建 + 端到端自检
examples/simple_mesh/       基础示例（mesh + HLSL 材质）
examples/skinned_character/ 骨骼 + 蒙皮权重 + 动画示例
integrations/blender/       Blender Python 薄导入/导出器（含纹理）
integrations/unreal/        UE 5.x C++ 导入器插件骨架
build/                      unify.exe 与自检产物
```

## 构建

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts\build.ps1
```

脚本自动探测 VS 工具链，编译后依次跑 `example → pack → validate → unpack → info`。

## 使用

```powershell
build\unify.exe example    examples\simple_mesh
build\unify.exe example-rig examples\skinned_character
build\unify.exe pack       examples\skinned_character build\rigged.unify
build\unify.exe validate   build\rigged.unify
build\unify.exe unpack     build\rigged.unify build\unpacked
build\unify.exe info       build\rigged.unify
```

## 材质约定

源码原样存进容器，目标端按入口 `EvaluateSurface(in SurfaceData, out BSDF)` 编译：

```hlsl
void EvaluateSurface(in SurfaceData s, out BSDF bsdf) {
    bsdf = PrincipledBSDF(s.BaseColor, s.Roughness, s.Metallic, s.Normal);
}
```

参数在 manifest 里以 `param: NAME TYPE value...` 声明，目标端按名字绑定。**BSDF 语义直接写在材质里**（`bsdf: <index>` + `type` / `weight` / `bind` 子项），可声明 diffuse / glossy / glass / metal / subsurface / emissive / transmission / coat / layered 的层栈与目标端绑定；HLSL 源码仍原样保留。

纹理走 `resources` 段：`texture: Albedo Albedo 0` 引用 `resource: 0`。打包时默认转 PNG（stb 单头库），**只在更小时替换**，否则保留原格式——保证不会变大。

可选 KTX2/ETC1S GPU 压缩（实测 4K JPG 2MB → 478KB）：

```powershell
$env:UNIFY_TEX_CODEC = 'ktx2'
$env:UNIFY_TOKTX = 'F:\UNIFY\third_party\ktx\bin\toktx.exe'
build\unify.exe pack <dir> <out.unify>
```

KTX2 只在更小时采用，否则回退 PNG。Blender 端从 Principled BSDF 的 Image Texture（含经 NormalMap 接入的 Normal）抓贴图，导入时若有 KTX2 会用 `ktx.exe` 转回 PNG 再还原节点。

详见 `docs/spec.md`。
