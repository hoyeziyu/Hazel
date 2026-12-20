# Platform — 平台与图形 API 实现

Windows 窗口/输入/对话框/脚本编译 + OpenGL 渲染后端。应用层与 `Hazel/Renderer` 不应直接包含本目录。

上级索引：**[`../../AGENTS.md`](../../AGENTS.md)**

---

## 目录结构

```
Platform/
├── Windows/
│   ├── WindowsWindow.cpp
│   ├── WindowsInput.cpp
│   ├── WindowsPlatformUtils.cpp
│   └── WindowsScriptBuilder.cpp   # npx tsc 编译工程脚本
└── OpenGL/
    ├── OpenGLContext / RendererAPI / Shader / Buffer
    ├── OpenGLVertexArray / Texture / Framebuffer
```

---

## 对应关系

| 抽象 | 实现 |
|------|------|
| `GraphicsContext::Create` | `OpenGLContext` |
| `RendererAPI` | `OpenGLRendererAPI` |
| `Shader` / Buffer / VAO / Texture / FBO | `OpenGL*` |
| `Window::Create` | `WindowsWindow` |
| `Input::*` | `WindowsInput` |
| `ScriptBuilder::BuildScripts` | `WindowsScriptBuilder.cpp` |

脚本编译命令：`npx --yes -p typescript@5.7.2 tsc -p <tsconfig>`。需要本机 Node.js。没有 `Scripts/tsconfig.json` 时返回失败，Fragile 这类无脚本工程会打日志，Play 仍可继续。

---

## 修改时注意

- OpenGL 头：先 `glad/glad.h`，再 `GLFW/glfw3.h`
- stb 实现只在 `OpenGLTexture.cpp`
- 当前仅 `HZ_PLATFORM_WINDOWS`
- 新 OpenGL 类型：Platform 实现 + Renderer 工厂分支
