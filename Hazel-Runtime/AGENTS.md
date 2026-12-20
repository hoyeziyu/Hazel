# Hazel-Runtime — 独立运行时

无 ImGui 的播放器。从项目目录读取 `.hzproj`、`Project.hdat`、`AssetPack.hap`，加载 Start Scene 并进入主循环。

上级索引：**[`../AGENTS.md`](../AGENTS.md)** · 笔记 `docs/modern-hazel/module-19-runtime-launcher.md`

---

## 构建与运行

```powershell
cmake --build --preset=debug --target Hazel-Runtime

cd .\bin\Debug-windows-x86_64\Hazel-Runtime
.\Hazel-Runtime.exe
.\Hazel-Runtime.exe C:\project\cherno\HazelCusGame\Forest
```

- 开关：`HAZEL_BUILD_RUNTIME`
- 无参数：exe 旁 `SampleProject`
- 参数：含一个 `.hzproj` 的**项目目录**（不是 `.hzproj` 文件本身）
- POST_BUILD 复制 shader 与 SampleProject
- **Esc** 关闭窗口
- 必须在 exe 目录启动（shader 相对 cwd）

源文件：`src/RuntimeApp.cpp`、`src/RuntimeLayer.*`。新 cpp 写入 `CMakeLists.txt`。

`RuntimeApp` 使用 `Application("Hazel Runtime", false)`，不创建 ImGui。

---

## 启动流程

```
解析项目目录
  → 读 *.hzproj
  → 读 assets/Project.hdat
  → 加载 AssetPack.hap
  → 若需要则加载 SoundBank.hsb
  → SetActiveRuntime
  → LoadScene(StartSceneHandle)
  → OnRuntimeStart
  → 每帧 OnUpdateRuntime + OnRenderRuntime
```

缺 Pack / hdat 时打错误并退出。先在 Hazelnut 里 Build Asset Pack，或跑 `BuildSamplePack`。

脚本仍从 `assets/Scripts/Binaries/*.js` 加载。
