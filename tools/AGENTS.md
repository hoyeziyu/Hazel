# tools — BuildSamplePack

命令行给指定工程生成 `assets/AssetPack.hap`、`Project.hdat`，以及需要时的 `SoundBank.hsb`。需要 OpenGL 上下文（会创建隐藏窗口）。

上级索引：**[`../AGENTS.md`](../AGENTS.md)**

---

## 构建与运行

```powershell
cmake --build --preset=debug --target BuildSamplePack

.\bin\Debug-windows-x86_64\Tools\BuildSamplePack.exe C:\project\cherno\Hazel\Hazelnut\SampleProject
.\bin\Debug-windows-x86_64\Tools\BuildSamplePack.exe C:\project\cherno\HazelCusGame\Forest
```

- 开关：`HAZEL_BUILD_SAMPLE_PACK_TOOL`
- 参数：项目**目录**的绝对路径；省略则用 `Hazelnut/SampleProject`
- 进程会把 cwd 设到 exe 目录，以便找到 shader
- 产物写进该项目的 `assets/`，不是工具目录

编辑器里等价操作：**Build → Build Asset Pack**。Play 前也会自动打一次包。
