# Physics — Jolt 3D 刚体

Play / Runtime 时为带 `RigidBodyComponent` + `BoxColliderComponent` 的实体创建 Jolt 世界。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-14-jolt.md`

---

## 文件

| 文件 | 职责 |
|------|------|
| `PhysicsScene.h/.cpp` | Init / Step / Shutdown；力、冲量、速度 |

组件在 `Scene/Components.h`：`RigidBodyComponent`（Static / Dynamic / Kinematic）、`BoxColliderComponent`。

Fragile 额外逻辑也在 `PhysicsScene::Step` 里：

- `ApplyPlanetGravity`：`PlanetGravityComponent` 拉向目标
- `ApplyPlayerMove`：`PlayerMoveComponent` 的 WishDirection 投到行星切面再加力
- `AlignPlayers`：玩家本地 +Y 对齐离开行星中心

---

## 流程

```
Scene::OnRuntimeStart → PhysicsScene::Init
Scene::OnUpdateRuntime → PhysicsScene::Step(ts)
  写回 Transform
Scene::OnRuntimeStop → Shutdown
```

脚本：`entity.GetRigidBody()` → `AddForce` / `AddImpulse` / `Get/SetLinearVelocity`。Forest 玩家用速度驱动移动。

---

## 修改时注意

- `DisableGravity` 用于行星场景，改由 `PlanetGravityComponent` 提供加速度。
- HomingMissile / Projectile 是运动学改 `Translation`，不要再挂动态刚体。
- 单测见 `tests/PhysicsTests.cpp`、`GameplayTests.cpp`。
