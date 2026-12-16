# M14 — Jolt 3D 刚体

> 对照：HazelEngine `PhysicsScene` / `RigidBodyComponent` / `BoxColliderComponent`  
> 依赖：vcpkg `joltphysics`（Jolt 5.5），目标 `Jolt::Jolt`

缩小版只做箱体刚体。角色控制器、网格碰撞、约束和查询都没有做。

## 组件

| 组件 | 字段 |
|------|------|
| `RigidBodyComponent` | BodyType（Static / Dynamic / Kinematic）、Mass、DisableGravity、LinearDamping |
| `BoxColliderComponent` | HalfSize、Offset、Friction。半尺寸再乘实体 Scale |

运行时的 Jolt `BodyID` 存在 `RuntimeBodyID`，不写入场景。

## 步进

`PhysicsScene` 在 `OnRuntimeStart` 里建世界。没有刚体组件时不创建。`OnUpdateRuntime` 调 `PhysicsSystem::Update`，再把 Dynamic / Kinematic 的位置和欧拉角写回 `TransformComponent`。重力是 `(0, -9.81, 0)`。

Sample 场景在相机前方放了一块静态地面和一个从 y=3 落下的方块。Play 读的是 AssetPack，改场景后要重新跑 `BuildSamplePack`。
