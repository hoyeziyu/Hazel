# Hazel 项目 — Agent 指南

本文档供 AI Agent 与协作者快速理解仓库结构、构建方式与代码约定。项目基于 Cherno Hazel 教程与 StudioCherno Hazel 2024.1 工作流，使用 **CMake + vcpkg manifest**，当前仅 **Windows + OpenGL**。

工作区还包含旁边的游戏工程 **`C:\project\cherno\HazelCusGame`**（Forest / Fragile / LD51）。引擎文档在本仓库；游戏工程见该目录下的 `AGENTS.md`。

---

## 1. 仓库总览

| 组件 | 路径 | CMake 目标 | 说明 |
|------|------|------------|------|
| **引擎库** | `Hazel/` | `hazel-engine`（别名 `Hazel::Engine`） | 静态库，核心运行时 |
| **沙盒应用** | `Sandbox/` | `Sandbox` | 链接引擎的示例 exe |
| **编辑器** | `Hazelnut/` | `Hazelnut` | 场景编辑、Play、打 AssetPack |
| **独立运行时** | `Hazel-Runtime/` | `Hazel-Runtime` | 无 ImGui，从 Pack 跑 Start Scene |
| **启动器** | `Hazel-Launcher/` | `Hazel-Launcher` | 选项目后启动旁边的 Runtime |
| **打包工具** | `tools/` | `BuildSamplePack` | CLI 生成 `.hap` / `.hdat` / SoundBank |
| **测试** | `tests/` | `HazelTests` | Google Test |
| **基准** | `benchmarks/` | `HazelBench` | Google Benchmark，不走 ctest |
| **构建脚本** | `cmake/` | — | 输出目录、ImGui、QuickJS、打包 |
| **依赖** | `vendor/vcpkg` + `vcpkg.json` | — | vcpkg 子模块 + manifest |

根目录 `CMakeLists.txt` 用 `HAZEL_BUILD_*` 开关控制各目标，默认全部 ON。`HZ_SCRIPTING` / `HZ_AUDIO` 默认 ON。

---

## 2. 目录结构

```
Hazel/                          # 仓库根
├── AGENTS.md                   # 本文件
├── README.md                   # 人类可读：依赖、构建、运行
├── CMakeLists.txt
├── CMakePresets.json           # windows-msvc-debug / release
├── vcpkg.json
├── cmake/                      # HazelOutputDirs、HazelImGui、HazelQuickJS、HazelScripting、HazelPackaging
├── Hazel/                      # 引擎源码，见 Hazel/AGENTS.md
├── Sandbox/
├── Hazelnut/                   # 编辑器 + SampleProject
├── Hazel-Runtime/
├── Hazel-Launcher/
├── tools/
├── tests/
├── benchmarks/
├── docs/modern-hazel/          # M1–M22 模块笔记
├── vendor/                     # vcpkg、imgui、ImGuizmo、quickjs；勿改 vcpkg_installed
├── build/                      # CMake 生成文件
├── bin/<Config>-windows-x86_64/<ProjectName>/
└── bin-int/<Config>-windows-x86_64/<ProjectName>/
```

### 构建产物路径

- 可执行文件 / 库：`bin/<Config>-windows-x86_64/<ProjectName>/`
- 中间对象：`bin-int/<Config>-windows-x86_64/<ProjectName>/`
- CMake 缓存：`build/msvc-debug/` 或 `build/msvc-release/`

运行时以 **exe 所在目录为工作目录**。shader 按 `assets/shaders/` 相对 cwd 查找，所以要从 exe 目录启动。

---

## 3. 引擎源码

模块索引见 **[`Hazel/AGENTS.md`](Hazel/AGENTS.md)**。

| 模块 | 路径 | 职责 |
|------|------|------|
| Core / Events / ImGui / Debug / Utils | `Hazel/src/Hazel/` | 应用循环、事件、UI、性能、对话框 |
| Renderer | `Renderer/` | 2D 合批、3D `SceneRenderer`、资源工厂 |
| Scene | `Scene/` | EnTT ECS、Prefab、Gameplay 组件、序列化 |
| Project | `Project/` | `.hzproj`、Editor / Runtime 活动项目 |
| Asset | `Asset/` | 注册表、Editor/Runtime 资产管理、Assimp 导入 |
| Serialization | `Serialization/` | `AssetPack.hap`、流读写 |
| Script | `Script/` | TypeScript→QuickJS、NativeScript |
| Physics / Physics2D | `Physics/`、`Physics2D/` | Jolt 3D、Box2D 2D |
| Audio | `Audio/` | miniaudio、SoundConfig、SoundBank |
| Animation | `Animation/` | 骨骼、片段、蒙皮矩阵 |
| Editor | `Editor/` | `EditorCamera` |
| Platform | `Hazel/src/Platform/` | Windows 窗口/输入/脚本编译 + OpenGL 实现 |

### 应用生命周期

1. `EntryPoint.h` 中 `main` → `Log::Init()` → `CreateApplication()`（客户端定义）
2. `Application` 构造：窗口、`Renderer::Init()`、可选 `ImGuiLayer`、`ScriptEngine` host、`AudioEngine`
3. `Run()`：`LayerStack::OnUpdate` → `AudioEngine::Update` → 可选 ImGui → `Window::OnUpdate`
4. 事件从顶层 Layer 向下分发

Hazel-Runtime 用 `Application(name, false)` 跳过 ImGui。

### 关键约定

- `Ref<T>` / `Scope<T>` 定义于 `Core/Core.h`
- 渲染资源用 `X::Create()` 工厂，不要在 Core 里直接调 GL
- 解绑方法名 **`UnBind`**
- EnTT：`#include <entt/entt.hpp>`
- 日志：`HZ_CORE_*` / `HZ_*`；spdlog 用 **`critical()`**
- 引擎库 CMake 为 **C++20**；Hazelnut / Runtime / Sandbox 目标仍写 `cxx_std_17`
- OpenGL：先 `glad/glad.h`，再 `GLFW/glfw3.h`
- stb 实现只在 `OpenGLTexture.cpp`
- `glGetString` 返回值传给 spdlog 时转成 `const char*`

---

## 4. 客户端

| 客户端 | 文档 | 默认行为 |
|--------|------|----------|
| Sandbox | [`Sandbox/AGENTS.md`](Sandbox/AGENTS.md) | `ExampleLayer` 驱动 Scene |
| Hazelnut | [`Hazelnut/AGENTS.md`](Hazelnut/AGENTS.md) | 打开 `SampleProject` 或命令行 `.hzproj` |
| Hazel-Runtime | [`Hazel-Runtime/AGENTS.md`](Hazel-Runtime/AGENTS.md) | 读项目目录的 Pack 并进入 Play |
| Hazel-Launcher | [`Hazel-Launcher/AGENTS.md`](Hazel-Launcher/AGENTS.md) | Browse + Play 启动 Runtime |

Hazelnut 命令行：

```powershell
.\Hazelnut.exe SampleProject\Sample.hzproj
.\Hazelnut.exe C:\project\cherno\HazelCusGame\Forest\Forest.hzproj --play
```

---

## 5. 依赖

vcpkg：`spdlog`、`glfw3`、`glad`、`entt`、`glm`、`stb`、`yaml-cpp`、`gtest`、`box2d`、`assimp`（关默认特性）、`miniaudio`、`joltphysics`。

不在 vcpkg：`vendor/imgui`（docking）、`vendor/ImGuizmo`、`vendor/quickjs`。脚本编译需要本机 **Node.js**，用 `npx` 调 `typescript@5.7.2`。

---

## 6. 构建与运行

```powershell
cmake --preset=windows-msvc-debug
cmake --build --preset=debug

cd .\bin\Debug-windows-x86_64\Hazelnut
.\Hazelnut.exe SampleProject\Sample.hzproj
```

测试：`ctest --preset debug --output-on-failure`。详见 `README.md`。

---

## 7. Agent 修改代码时

### 应做

- 新引擎 `.cpp/.h` 放 `Hazel/src/`，GLOB 自动收录
- Sandbox / Hazelnut / Runtime / Launcher 的新 `.cpp` 必须写入对应 `CMakeLists.txt`
- 需要 `Ref` 时包含 `Hazel/Core/Core.h`
- 改 Hazelnut / Sandbox 资源后 rebuild 对应目标以复制 assets
- 新组件：`Components.h` + `Scene.cpp` 的 `OnComponentAdded` + 序列化 + 检查器

### 应避免

- 改 `vendor/vcpkg_installed/`、`build/`、`bin/`、`bin-int/`
- 把 `COMPILE_PDB_OUTPUT_DIRECTORY` 重定向到共享目录
- 头文件写 `entt.hpp`、spdlog `fatal()`、错误的 glad/GLFW 包含顺序
- 无 OpenGL 上下文时在测试里调 `Renderer::Init()`

### MSVC

C1041：检查 `cmake/HazelOutputDirs.cmake` 是否误设编译 PDB 目录。PCH 被占用：结束残留 `cl.exe` 后重试。

---

## 8. 架构简图

```
Hazelnut.exe / Hazel-Runtime.exe / Sandbox.exe
    └── Hazel::Engine
            ├── Core / Events / ImGui
            ├── Project ──► EditorAssetManager 或 RuntimeAssetManager
            ├── Asset / Serialization (AssetPack)
            ├── Scene (EnTT) ──► Physics / Script / Audio / Animation / Gameplay
            ├── Renderer / SceneRenderer ──► OpenGL
            └── Platform (Windows + OpenGL + ScriptBuilder)
```

---

## 9. 相关文档

| 文件 | 内容 |
|------|------|
| `README.md` | 依赖、构建、运行、打包 |
| `Hazel/AGENTS.md` | 引擎模块索引 |
| `docs/modern-hazel/` | M1–M22 与 Fragile 玩法笔记 |
| `../HazelCusGame/AGENTS.md` | Forest / Fragile / LD51 |

---

## 10. 常见任务

| 任务 | 做法 |
|------|------|
| 打开游戏工程 | Hazelnut 传入 `.hzproj`，Play 用 `Alt+P` 或 `--play` |
| 2D 绘制 | `Renderer2D::BeginScene` / `DrawQuad` / `EndScene` |
| 3D 场景 | `SceneRenderer` + `StaticMeshComponent` |
| 新 TypeScript | 工程 `assets/Scripts/Source/*.ts`，写入 `tsconfig.json` 的 `files`，`Hazel.register` |
| 打运行包 | 编辑器 **Build → Build Asset Pack**，或 `BuildSamplePack.exe <项目目录>` |
| 新 vcpkg 依赖 | 改 `vcpkg.json` + `Hazel/CMakeLists.txt`，重新 `cmake --preset` |
