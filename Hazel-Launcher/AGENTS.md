# Hazel-Launcher — 项目选择器

ImGui 小窗口：显示项目目录，Browse 选 `.hzproj`，Play 用 `CreateProcess` 启动**同目录**的 `Hazel-Runtime.exe`。

上级索引：**[`../AGENTS.md`](../AGENTS.md)** · Runtime 见 [`../Hazel-Runtime/AGENTS.md`](../Hazel-Runtime/AGENTS.md)

---

## 构建与运行

```powershell
cmake --build --preset=debug --target Hazel-Launcher

cd .\bin\Debug-windows-x86_64\Hazel-Launcher
.\Hazel-Launcher.exe
```

- 开关：`HAZEL_BUILD_LAUNCHER`
- POST_BUILD 复制字体、`Hazel-Runtime.exe`、SampleProject、shader
- 默认项目路径：exe 旁 `SampleProject`
- Browse 选中 `.hzproj` 后，取其父目录作为项目根
- 工作目录是 Launcher exe 目录

源文件：`src/LauncherApp.cpp`、`src/LauncherLayer.*`。

若 Debug 输出目录里没有 `Hazel-Launcher.exe`，先重新 build 该目标。Release 产物在 `bin/Release-windows-x86_64/Hazel-Launcher/`。
