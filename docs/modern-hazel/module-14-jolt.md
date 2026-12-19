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

`PhysicsScene` 在 `OnRuntimeStart` 里建世界。没有刚体组件时不创建。`OnUpdateRuntime` 调 `PhysicsSystem::Update`，再把 Dynamic / Kinematic 的位置和欧拉角写回 `TransformComponent`。世界重力是 `(0, -9.81, 0)`。动态刚体用连续碰撞，过长的帧最多拆成 8 个 1/60 秒子步，避免穿透薄地面。

`PlanetGravityComponent` 把动态刚体拉向另一个实体，并关掉该刚体的世界重力。Fragile 的玩家用的就是这个方向，而不是一直朝下。

脚本和玩法组件还可以对动态刚体 `AddForce`、`AddImpulse`，以及读写线速度。

Sample 的 Play 相机是正交相机，可见深度大约 ±1。地面和落下的方块放在红方块右侧；行星和 Orbiter 放在绿方块左侧，Orbiter 关掉世界重力，朝行星中心移动。Play 会重新打包 AssetPack。
