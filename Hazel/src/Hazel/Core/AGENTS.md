# Core — 应用运行时核心

应用生命周期、窗口、Layer 栈、日志、输入抽象与全局宏。客户端（Sandbox / Hazelnut / Runtime / Launcher）通过 Layer 驱动逻辑。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 根文档 **[`../../../../AGENTS.md`](../../../../AGENTS.md)**

---

## 目录与职责

| 文件 | 职责 |
|------|------|
| `Application.h/.cpp` | 主循环、`LayerStack`、可选 `ImGuiLayer`、脚本 host、音频 |
| `Layer.h/.cpp` | `OnAttach/OnUpdate/OnImGuiRender/OnEvent` |
| `LayerStack.h/.cpp` | Layer 顺序；Overlay 在末尾 |
| `Window.h/.cpp` | 窗口抽象；`Window::Create()` |
| `EntryPoint.h` | `main` → `Log::Init` → `CreateApplication()` → `Run()` |
| `Log.h/.cpp` | spdlog：`HZ_CORE_*` / `HZ_*` |
| `Core.h` | `Ref`/`Scope`、断言、平台宏 |
| `Timestep.h` / `Time.h` | 帧间隔；`Time::SetTimeScale` 供慢动作 |
| `Input.h` | 静态输入 API |
| `UUID.h` / `Hash.h` / `Buffer.h` | 实体 ID、哈希、脚本字段缓冲 |
| `KeyCodes.h` / `MouseCodes.h` | 键鼠常量 |

---

## 主循环

```
main (EntryPoint.h)
  → Log::Init()
  → CreateApplication()
  → Application::Run()
       while (m_Running)
         ├─ glfwPollEvents
         ├─ LayerStack::OnUpdate(timestep)
         ├─ AudioEngine::Update()
         ├─ 若启用 ImGui：Begin → OnImGuiRender → End
         └─ Window::OnUpdate()
```

构造时：`Window`、`Renderer::Init()`、可选 ImGui Overlay、`ScriptEngine::InitializeHost()`、`AudioEngine::Init()`。

`Application(name, enableImGui=false)` 给 Hazel-Runtime 用，跳过 ImGui。

**事件：** GLFW 回调 → `Application::OnEvent` → 从栈顶 Layer 向下，直到 `e.Handled`。

---

## 修改时注意

- 新游戏逻辑放客户端 `Layer`，不要轻易改 `Application` 循环。
- `CreateApplication()` 只在各客户端 `*App.cpp` 定义。
- 日志严重级别用 **`critical()`**。
- 非 Windows 当前 `#error`。
