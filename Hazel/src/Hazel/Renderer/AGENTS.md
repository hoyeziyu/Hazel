# Renderer — 2D 合批与 3D 场景渲染

渲染 API 抽象、资源工厂、`Renderer2D` 合批、`SceneRenderer` 前向 3D。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 平台实现 **[`../../Platform/AGENTS.md`](../../Platform/AGENTS.md)**

---

## 目录结构

```
Renderer/
├── Renderer2D.*             # 2D 合批
├── SceneRenderer.*          # 3D 网格 / 蒙皮 / 网格线 / 光照
├── SceneEnvironment.h       # 方向光等环境
├── Renderer / RenderCommand / RendererAPI / GraphicsContext
├── Shader / Buffer / VertexArray / Texture / SubTexture2D / Framebuffer
└── Camera / OrthographicCamera*
```

Shader 源在客户端 `assets/shaders/`：`Texture.glsl`、`FlatColor.glsl`、`Mesh.glsl`、`SkinnedMesh.glsl`、`Grid.glsl`。

---

## 分层

```
Scene / Layer
  → Renderer2D（Sprite、HUD）
  → SceneRenderer（StaticMesh / SkinnedMesh / MeshRenderer）
  → RenderCommand → OpenGLRendererAPI
```

资源：`X::Create(...)` 按 `Renderer::GetAPI()` 分发到 `Platform/OpenGL`。

---

## SceneRenderer

- `Init()` 加载 Mesh / SkinnedMesh / Grid shader
- `BeginScene` 传入 VP 与 `SceneEnvironmentData`（方向光）
- `SubmitMesh` / `SubmitSkinnedMesh`：材质含 Albedo 颜色与纹理
- 编辑器 Viewport 画到 Framebuffer；Runtime 画到默认 FB

`Renderer2D` 仍负责 2D：CPU staging → 动态 VBO；Quad ≥ 20000 或纹理种类过多时拆批。

---

## 修改时注意

- 解绑方法名 **`UnBind`**
- OpenGL 头顺序在 Platform 层
- 改 `MaxTextureSlots` 须同步 `Texture.glsl`
- 蒙皮走 `SkinnedMesh.glsl` 与 `AnimationSystem` 算出的骨骼矩阵
