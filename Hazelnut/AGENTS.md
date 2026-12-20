# Hazelnut（编辑器）

Hazel 编辑器，链接 `Hazel::Engine`。打开 `.hzproj`，编辑场景，Play 时走 AssetPack。

上级索引：**[`../AGENTS.md`](../AGENTS.md)**

---

## 构建与运行

```powershell
cmake --preset=windows-msvc-debug
cmake --build --preset=debug --target Hazelnut

cd .\bin\Debug-windows-x86_64\Hazelnut
.\Hazelnut.exe SampleProject\Sample.hzproj
.\Hazelnut.exe C:\project\cherno\HazelCusGame\Forest\Forest.hzproj --play
```

- 开关：`HAZEL_BUILD_HAZELNUT`（默认 ON）
- 产物：`bin/<Config>-windows-x86_64/Hazelnut/Hazelnut.exe`
- POST_BUILD 复制 `Hazelnut/assets/`（shader）和 `SampleProject/`
- **必须在 exe 目录启动**，否则找不到 `assets/shaders/`
- 无参数时打开 exe 旁 `SampleProject/Sample.hzproj`
- 命令行：`.hzproj` 路径，可选 `--play`

新 `.cpp` 必须写入 `Hazelnut/CMakeLists.txt` 的 `HAZELNUT_SOURCES`。当前源文件：

- `src/HazelnutApp.cpp` — `CreateApplication`，解析命令行
- `src/EditorLayer.*` — 视口、项目、Play、打包
- `src/Panels/SceneHierarchyPanel.*`
- `src/Panels/ContentBrowserPanel.*`
- `src/Panels/ScriptFieldDrawer.*`

---

## 功能

- DockSpace：Hierarchy、Properties、Viewport、Stats、Project、Content Browser
- 项目：New / Open / Save / Close（`.hzproj`）
- 场景：New / Open / Save As（`.hazel`）
- Content Browser 浏览工程 `assets/`
- Edit：`EditorCamera` + ImGuizmo（Q/W/E/R）
- Play：`Alt+P` 或视口 Play/Stop。Play 前自动 Build Asset Pack，从 Pack 加载
- Build 菜单：Asset Pack、SoundBank、TypeScript
- 打开工程时编译 `assets/Scripts/tsconfig.json`（若存在）并加载 `Binaries/*.js`

---

## Play 流程

```
OnScenePlay
  保存当前场景
  AssetPack::CreateFromActiveProject
  SetActiveRuntime
  LoadScene → OnRuntimeStart

OnSceneStop
  OnRuntimeStop
  SetActive（回到 Editor 资产）
  重载脚本
```

Fragile Play 会锁定鼠标；**Esc** 解锁以便点 Stop。

---

## 示例与游戏工程

- 内置：`Hazelnut/SampleProject/`
- 游戏：`C:\project\cherno\HazelCusGame\{Forest,Fragile,LD51}\*.hzproj`

ImGui 来自 `vendor/imgui`（docking）+ `vendor/ImGuizmo`。
