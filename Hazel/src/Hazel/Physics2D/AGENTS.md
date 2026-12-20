# Physics2D — Box2D 2D 物理

Play 时为 `RigidBody2DComponent` + `BoxCollider2DComponent` 创建 Box2D 世界。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-13-physics2d.md`

---

## 文件

| 文件 | 职责 |
|------|------|
| `Physics2DScene.h/.cpp` | Init / Step / Shutdown；冲量、速度、GravityScale |

`OnUpdateRuntime` 里 **先** `Physics2DScene::Step`，再 `PhysicsScene::Step`。

脚本：`entity.GetRigidBody2D()`。

---

## 修改时注意

- Runtime body/shape handle 只存在运行时，不序列化。
- 单测：`tests/Physics2DTests.cpp`。无窗口也可测纯物理步进。
