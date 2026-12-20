# Sandbox 应用

链接 `Hazel::Engine` 的客户端 exe，用于教程示例。

完整说明见 **[`../AGENTS.md`](../AGENTS.md)**。测试与基准见 [`../tests/AGENTS.md`](../tests/AGENTS.md)。

---

## 本目录结构

```
Sandbox/
├── CMakeLists.txt       # SANDBOX_SOURCES、POST_BUILD 复制 assets
├── src/
│   ├── SandboxApp.cpp   # CreateApplication()，PushLayer(ExampleLayer)
│   └── ExampleLayer.*   # 持有 Scene，演示 Layer 驱动世界
└── assets/
    ├── shaders/
    ├── fonts/opensans/
    └── textures/
```

---

## 要点

- 产物：`bin/<Config>-windows-x86_64/Sandbox/Sandbox.exe`
- 从 **exe 目录**启动
- 新增 `.cpp` 须写入 `SANDBOX_SOURCES`
- 当前入口是 `ExampleLayer`，会创建 Scene 并绘制，不再是空壳黑屏
- profile 日志：`./log/`（相对 cwd）

游戏工程不要往 Sandbox 里堆；用 Hazelnut 打开 `HazelCusGame` 下的 `.hzproj`。
