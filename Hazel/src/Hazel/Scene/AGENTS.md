# Scene — ECS 游戏世界

基于 EnTT 的实体–组件–系统。`Scene` 持有 registry；`Entity` 是带组件操作的轻量句柄。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)**

---

## 目录与职责

| 文件 | 职责 |
|------|------|
| `Scene.h/.cpp` | 世界容器；Edit / Runtime 更新与渲染；Prefab 实例化 |
| `Entity.h/.cpp` | 组件增删查、父子层级 |
| `Components.h` | 全部组件定义 |
| `SceneCamera.h/.cpp` | 场景相机（正交/透视） |
| `ScriptableEntity.h` | C++ NativeScript 基类 |
| `SceneSerializer.h/.cpp` | `.hazel` YAML |
| `Prefab.h/.cpp` | `.hprefab` |
| `GameplayScene.h/.cpp` | Fragile 玩法：第三人称、导弹、枪、行星行走 |

---

## 主要组件

`ID` / `Tag` / `Transform` / `Hierarchy` / `Prefab`  
`SpriteRenderer` / `MeshRenderer` / `StaticMesh` / `SkinnedMesh` / `Text`  
`Camera` / `DirectionalLight`  
`RigidBody2D` + `BoxCollider2D`（Box2D）  
`RigidBody` + `BoxCollider`（Jolt）  
`PlanetGravity` / `HomingMissile` / `ThirdPersonCamera` / `Gun` / `Projectile` / `PlayerMove`（Fragile）  
`NativeScript` / `Script`（TypeScript）  
`Audio` / `Animation`

创建实体会自动加 `ID`、`Tag`、`Transform`、`Hierarchy`。

---

## 更新流程

**Edit：** `OnUpdateEditor` 当前为空，只渲染。

**Play / Runtime：** `OnRuntimeStart` → 每帧 `OnUpdateRuntime`：

```
TimeScale
  → Physics2DScene::Step
  → PhysicsScene::Step
  → AnimationSystem::Update
  → NativeScript OnCreate / OnUpdate
  → TypeScript OnUpdate（先快照实体，脚本里可以创建/销毁实体）
  → GameplayScene::Update
  → TextComponent → RuntimeHUD 世界标签
```

渲染：`OnRenderEditor` / `OnRenderRuntime` 走 `SceneRenderer`（3D）和 `Renderer2D`（Sprite / 文字）。

---

## 序列化与 Prefab

- 场景：`assets/scenes/*.hazel`
- Prefab：`assets/**/*.hprefab`；`Scene::Instantiate` / `InstantiateChild`
- 脚本字段写在 `ScriptComponent.Fields`

---

## 修改时注意

- 新组件：`Components.h` + `OnComponentAdded` 特化 + `SceneSerializer` + Hazelnut 检查器。
- EnTT：`#include <entt/entt.hpp>`。
- 单测可测 Scene 纯逻辑；无 GL 上下文时不要走渲染。
- Fragile 导弹不要再挂刚体，否则物理会盖掉 `Translation`。
