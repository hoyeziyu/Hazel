# Project — 项目系统

`.hzproj` 描述一个游戏/示例工程。编辑器与 Runtime 都通过 `Project::GetActive()` 取当前项目。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-01-project.md`

---

## 类型

| 类型 | 职责 |
|------|------|
| `ProjectConfig` | Name、AssetDirectory、AssetRegistryPath、ScriptModulePath、StartScene、StartSceneHandle |
| `Project` | 活动项目；Editor / Runtime 两套激活方式 |
| `ProjectSerializer` | `.hzproj` YAML；`Project.hdat` 运行时数据 |
| `ProjectRuntimeFormat.h` | HDAT：`StartScene` handle |

`.hzproj` 示例：

```yaml
Project:
  Name: Forest
  AssetDirectory: assets
  ScriptModulePath: assets/Scripts/Binaries
  StartScene: scenes/Main.hazel
```

---

## 激活方式

| API | 谁用 | 资产来源 |
|-----|------|----------|
| `SetActive` / `SetActiveEditor` | Hazelnut Edit / Play | `EditorAssetManager`，扫磁盘 `assets/` |
| `SetActiveRuntime` | Hazel-Runtime | `RuntimeAssetManager`，读 `AssetPack.hap` |
| `ClearActive` | 关闭项目 / Runtime 退出 | 清空 |

`IsRuntimeActive()` 为真时，`AssetManager::*` 走 Pack。

常用路径：

- `GetAssetDirectory()` → `{ProjectDir}/assets`
- `GetStartScenePath()` → `{ProjectDir}/assets/scenes/Main.hazel`
- `GetScriptModulePath()` → `{ProjectDir}/assets/Scripts/Binaries`
- `GetRuntimeDirectory()` → exe 所在目录（Hazelnut 旁的 SampleProject）

---

## 运行时文件

Runtime 启动需要：

```
MyGame/
├── MyGame.hzproj
└── assets/
    ├── AssetPack.hap
    ├── Project.hdat
    ├── SoundBank.hsb          # Pack 引用了 SoundConfig 时必需
    └── Scripts/Binaries/*.js  # 仍从磁盘加载，不进 hap
```

缺 Pack 或 hdat 时 Runtime 会报错并提示先 Build Asset Pack。

---

## 修改时注意

- 打开项目时编辑器会 `ScriptBuilder::BuildScripts` 再 `ScriptEngine::LoadProjectScripts`。
- 编辑器 Play 用 `CopyTo`，不调用 `SetActiveRuntime`。
- Stop 后重载脚本。`SetActiveRuntime` 只给 Hazel-Runtime 用。
