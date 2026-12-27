# Asset — 资产系统

用 `AssetHandle` 引用资源。编辑器扫磁盘并写 `AssetRegistry.hzr`；Hazel-Runtime 从 `AssetPack.hap` 取。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-05-asset-system.md`

---

## 目录与职责

| 路径 | 职责 |
|------|------|
| `Asset.h` / `AssetTypes.h` / `AssetExtensions.h` | Handle、类型、扩展名映射 |
| `AssetRegistry.*` | `.hzr` 注册表 |
| `AssetManager.*` | 按 `Project::IsRuntimeActive()` 路由 |
| `AssetManager/EditorAssetManager.*` | 扫 `assets/`、导入、懒加载 |
| `AssetManager/RuntimeAssetManager.*` | 从 Pack 加载 |
| `AssetImporter` / `AssetSerializer` | 各类型导入与序列化 |
| `MeshImportService` / `AssimpMeshImporter` | 模型 → `.hmesh` |
| `AssimpAnimationImporter` | 骨骼与动画 |
| `StaticMesh` / `MeshSource` / `MaterialAsset` / `TextureAsset` | 渲染资产 |
| `SkeletonAsset` / `AnimationAsset` / `AnimationControllerAsset` | 动画资产 |
| `AudioFile` / `SoundConfigAsset` | 音频资产 |

---

## 扩展名

| 扩展名 | 类型 |
|--------|------|
| `.hazel` | Scene |
| `.hprefab` | Prefab |
| `.hmesh` / `.hsm` | MeshSource / StaticMesh |
| `.hmaterial` | Material |
| `.png` `.jpg` `.jpeg` | Texture |
| `.hskel` `.hanim` `.hanimc` | Skeleton / Animation / AnimationController |
| `.wav` / `.hsoundc` | Audio / SoundConfig |
| `.glsl` / `.ttf` | Shader / Font |

源模型（gltf/obj 等）由 `MeshImportService` 转成 `.hmesh` 再注册。

---

## 流程

```
Edit / Editor Play：ImportAsset / ScanAndRegisterAssets → EditorAssetManager::GetAsset
Hazel-Runtime：AssetPack::Load → RuntimeAssetManager::GetAsset
```

`AssetManager::GetAsset<T>(handle)` 是场景组件取网格、材质、音频的入口。

---

## 修改时注意

- 新资产类型：枚举、扩展名、Importer、Serializer、Pack 序列化、Content Browser。
- 场景 YAML 里存的是 handle，不是路径。
- Runtime 找不到 handle 时先查 Pack 是否在 Build 时重新生成。
