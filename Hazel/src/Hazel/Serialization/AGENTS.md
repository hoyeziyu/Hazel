# Serialization — AssetPack 与二进制流

把工程资产打成 `assets/AssetPack.hap`，供 Hazel-Runtime 加载。编辑器 Play 用 `CopyTo`，不走 Pack。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-06-prefab-assetpack.md`、`module-22-play-from-pack.md`

---

## 文件

| 文件 | 职责 |
|------|------|
| `AssetPack.*` | `CreateFromActiveProject` / `Load` / `LoadScene` |
| `AssetPackFile.h` | Pack 索引结构 |
| `AssetPackSerializer.*` | 写入/读出各资产类型 |
| `StreamWriter` / `StreamReader` / `FileStream` | 二进制流 |

同时写出 `assets/Project.hdat`（StartScene handle）。若工程有 SoundConfig，还会建 `SoundBank.hsb`。

---

## 流程

```
Hazelnut Build Asset Pack
  → AssetPack::CreateFromActiveProject
  → assets/AssetPack.hap + Project.hdat [+ SoundBank.hsb]

Hazel-Runtime
  → AssetPack::Load
  → Project::SetActiveRuntime
  → RuntimeAssetManager::LoadScene(StartSceneHandle)
```

脚本 `.js` **不进** Pack，仍从 `assets/Scripts/Binaries/` 读。

`RequiresSoundBank()`：Pack 内含 SoundConfig 时，Runtime 必须成功加载 SoundBank。

---

## 修改时注意

- Pack 路径固定为 `{ProjectDir}/assets/AssetPack.hap`。
- CLI 工具见 [`../../../../tools/AGENTS.md`](../../../../tools/AGENTS.md)。
- 改资产二进制布局时同步 Serializer 与 Runtime 加载。
