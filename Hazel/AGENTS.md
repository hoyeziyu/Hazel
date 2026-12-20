# Hazel 引擎库

本目录为 **hazel-engine** 静态库（CMake 别名 `Hazel::Engine`）。

完整结构、构建约定见仓库根目录 **[`../AGENTS.md`](../AGENTS.md)**。

---

## 源码布局

```
Hazel/
├── CMakeLists.txt
└── src/
    ├── Hazel.h / hzpch.h / hzpch.cpp
    ├── Hazel/                 ← 引擎逻辑（各子模块见下表）
    └── Platform/              ← Windows + OpenGL + TypeScript 编译
```

Include 根：`Hazel/src`（公开 API：`#include "Hazel/..."`）  
产物：`bin/<Config>-windows-x86_64/Hazel/hazel-engine.lib`

---

## 模块文档

| 模块 | 路径 | AGENTS.md |
|------|------|-----------|
| **Core** | `src/Hazel/Core/` | [Core/AGENTS.md](src/Hazel/Core/AGENTS.md) |
| **Events** | `src/Hazel/Events/` | [Events/AGENTS.md](src/Hazel/Events/AGENTS.md) |
| **Renderer** | `src/Hazel/Renderer/` | [Renderer/AGENTS.md](src/Hazel/Renderer/AGENTS.md) |
| **Scene** | `src/Hazel/Scene/` | [Scene/AGENTS.md](src/Hazel/Scene/AGENTS.md) |
| **Project** | `src/Hazel/Project/` | [Project/AGENTS.md](src/Hazel/Project/AGENTS.md) |
| **Asset** | `src/Hazel/Asset/` | [Asset/AGENTS.md](src/Hazel/Asset/AGENTS.md) |
| **Serialization** | `src/Hazel/Serialization/` | [Serialization/AGENTS.md](src/Hazel/Serialization/AGENTS.md) |
| **Script** | `src/Hazel/Script/` | [Script/AGENTS.md](src/Hazel/Script/AGENTS.md) |
| **Physics** | `src/Hazel/Physics/` | [Physics/AGENTS.md](src/Hazel/Physics/AGENTS.md) |
| **Physics2D** | `src/Hazel/Physics2D/` | [Physics2D/AGENTS.md](src/Hazel/Physics2D/AGENTS.md) |
| **Audio** | `src/Hazel/Audio/` | [Audio/AGENTS.md](src/Hazel/Audio/AGENTS.md) |
| **Animation** | `src/Hazel/Animation/` | [Animation/AGENTS.md](src/Hazel/Animation/AGENTS.md) |
| **Editor** | `src/Hazel/Editor/` | [Editor/AGENTS.md](src/Hazel/Editor/AGENTS.md) |
| **ImGui** | `src/Hazel/ImGui/` | [ImGui/AGENTS.md](src/Hazel/ImGui/AGENTS.md) |
| **Debug** | `src/Hazel/Debug/` | [Debug/AGENTS.md](src/Hazel/Debug/AGENTS.md) |
| **Utils** | `src/Hazel/Utils/` | [Utils/AGENTS.md](src/Hazel/Utils/AGENTS.md) |
| **Platform** | `src/Platform/` | [Platform/AGENTS.md](src/Platform/AGENTS.md) |

---

## 端到端一帧（编辑器 Play）

```
Application::Run
  → EditorLayer::OnUpdate
       Play：Scene::OnUpdateRuntime
         Physics2D → Physics → Animation → NativeScript → TypeScript → Gameplay
       Framebuffer::Bind → Scene::OnRenderRuntime(SceneRenderer) → Unbind
  → AudioEngine::Update
  → ImGuiLayer::Begin
  → EditorLayer::OnImGuiRender
  → ImGuiLayer::End
  → SwapBuffers
```

Edit 模式用 `EditorCamera` + `Scene::OnRenderEditor`，不跑物理和脚本。

---

## 修改引擎时注意

- 新 `Hazel/src/**/*.cpp` 由 GLOB 自动纳入 CMake；客户端新 cpp 须手动加入对应 `CMakeLists.txt`。
- PCH：`hzpch.h`；引擎 `.cpp` 首行 `#include "hzpch.h"`。
- 引擎库目标是 C++20。
- 遇 MSVC C1041 / PCH 占用：结束残留 `cl.exe` 后重试。
