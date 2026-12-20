# Editor — 编辑器相机

引擎侧只放 `EditorCamera`。面板、Play 工具栏、Gizmo 在 **Hazelnut**，见 [`../../../../Hazelnut/AGENTS.md`](../../../../Hazelnut/AGENTS.md)。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-04-editor-camera.md`

---

## 文件

| 文件 | 职责 |
|------|------|
| `EditorCamera.h/.cpp` | 透视编辑相机：轨道、平移、缩放、视口尺寸 |

Edit 模式：`EditorLayer` 调 `EditorCamera::OnUpdate/OnEvent`，`Scene::OnRenderEditor` 用它的 VP。  
Play 模式：改用场景 Primary Camera；`SetActive(false)` 避免编辑相机继续吃输入。

---

## 修改时注意

- 这是引擎库代码，Hazelnut 通过 `Hazel/Editor/EditorCamera.h` 使用。
- 不要把 ImGui 面板逻辑放进本目录。
