# UNIFY SDK 接入指南

把 UNIFY 接进你自己的项目：**核心库负责格式，你只实现「自己的资产 ↔ UNIFY Document」的转换**。

## 1. 集成方式（选一）

**A. CMake `add_subdirectory`（推荐）**

```cmake
add_subdirectory(path/to/unify)
target_link_libraries(my_app PRIVATE unify_sdk)   # alias to unify_core
```

**B. 直接加源码到你的 target**

```cmake
include(path/to/unify/cmake/unify.cmake)
target_sources(my_app PRIVATE ${UNIFY_SOURCES})
target_include_directories(my_app PRIVATE ${UNIFY_INCLUDE_DIR} ${UNIFY_THIRD_PARTY_DIR})
```

两种方式都只需要 C++17，无外部链接库（stb 是头文件，KTX2 是可选 CLI）。

## 2. 高层 API（不需要特化时直接用）

```cpp
#include "unify/sdk.h"`n// Skinning v2 (UNIFY 0.2): N-bone + DQS + repair + compact weights`n// #include "unify/skinning.h"`n// unify::kSectionSkinning=7; unify::SkinningV2 / buildSkinningV2 / serializeSkinningV2 / blendDQ / dqsTransformPoint

std::string err;
unify::Document doc = unify::sdk::load("scene.unify", err);   // 读
bool ok = unify::sdk::save(doc, "copy.unify", err);           // 写
std::vector<std::string> errors;
unify::sdk::validate(doc, errors);                            // 校验

// 读 accessor（无需手动算偏移/字节序）
std::vector<float> positions;
unify::sdk::readAccessorFloats(doc, 0, positions, err);

// 写 accessor
uint32_t acc = unify::sdk::addAccessorFloats(
    doc, unify::AccessorType::Float3, {0,0,0, 1,0,0, 0,1,0});
```

## 3. 特化点：让你的资产类型支持 UNIFY

实现 `IAssetAdapter` 的 4 个方法，注册进 `Pipeline`：

```cpp
class MyMeshAdapter : public unify::sdk::IAssetAdapter {
    std::string id() const override { return "myengine.mesh"; }
    bool canExport(const std::string& src) const override;   // 识别你的格式
    bool canImport(const std::string& dst) const override;   // 识别目标

    // 你的格式 -> UNIFY Document
    bool exportAsset(const std::string& src, unify::sdk::ExportContext& ctx) override {
        // 读你的资产，填 ctx.doc：
        //   doc.primitives / meshes / nodes / accessors（用 addAccessorFloats/U16）
        //   doc.materials（params + lobes + shaderSource）
        //   doc.joints / skins / animations（骨骼动画）
        //   doc.resources（贴图字节）
        return true;
    }

    // UNIFY Document -> 你的格式
    bool importAsset(const std::string& dst, unify::sdk::ImportContext& ctx) override {
        // 从 ctx.doc 读 accessor / material / skeleton，构造你的运行时资产
        return true;
    }
};
```

注册并使用：

```cpp
auto pipe = unify::sdk::makeDefaultPipeline();   // 已内置目录适配器
pipe->addAdapter(std::make_shared<MyMeshAdapter>());

std::string err;
pipe->convert("cube.mymesh", "cube.unify", err);          // 导出
pipe->convert("cube.unify", "cube_out.mymesh", err);      // 导入
```

`Pipeline::convert` 按扩展名自动判断方向：`.unify` 是源文件就是导入，目标文件就是导出。导出时会先跑 `validateDocument`，无效文档不会写出。

## 4. 内置目录适配器

`makeDirectoryAdapter()`（已由 `makeDefaultPipeline()` 注册）支持标准目录布局：

```
scene/
  manifest.txt
  geometry.bin
  materials/*.hlsl
  textures/*
```

`pipe->convert("scene/", "scene.unify", err)` 即可打包；反向即解包。

## 5. 示例

`examples/sdk_hello/` 是一个完整可编译的最小示例：`MyMeshAdapter` 把一个虚构的 `.mymesh` 三角形格式接入 UNIFY，演示 accessor 读写、Document 构造、Pipeline 双向转换。

## 6. 数据流

```
你的资产 --exportAsset--> Document --save--> .unify
你的资产 <--importAsset-- Document <--load-- .unify
```

Document 是唯一的中间表示；所有格式细节（CRC / 段表 / 字节序 / BSDF 语义 / 权重）都由核心库处理，适配器只关心自己的类型。
