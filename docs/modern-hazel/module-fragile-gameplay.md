# Fragile — 追踪导弹和第三人称相机

对照 `HazelGame/Fragile-main` 的 `Missile.cs` 和 `Player2.cs`，做成两个场景组件。行星重力还是原来的 `PlanetGravityComponent`。

## 导弹

`HomingMissileComponent` 每帧把实体平移向 `Target`，步长是 `Speed * dt`，并且把绕 Y 轴的旋转对准飞行方向。原作也是直接改 `Translation`，不是刚体加力。导弹不要再挂刚体，否则物理会把这一步写回去。

Sample 里橙色小方块（实体 11）从 `[4, 0.5, 0]` 飞向棋盘格方块（实体 3），速度 2.5。

## 第三人称相机

`ThirdPersonCameraComponent` 绕着目标放置相机。`Yaw` 和 `Pitch` 都是 0 时，眼睛在 `目标位置 + (0, Height, Distance)`，也就是目标的上方和 +Z 一侧，再让相机的本地 -Z 指向目标。Sample 的主相机改成透视（FOV 45，near 0.1，far 100），跟在棋盘格方块后面。原来的正交相机会把 z = 8 的相机裁掉。

## 鼠标转头

`ThirdPersonCameraComponent` 的 `Yaw` 和 `Pitch` 决定相机绕目标的位置。有窗口时，鼠标位移乘 `Sensitivity` 加到这两个角上，俯仰限制在 ±80 度。没有窗口时调用 `GameplayScene::ApplyMouseLook`。`Yaw` 为 0 时相机仍在目标的 +Z 一侧。

## 预制体子弹

`GunComponent` 指向一个 `.hprefab`。`Trigger` 为真，或窗口里按下鼠标左键，就 `Scene::Instantiate` 这个预制体，并给它一个 `ProjectileComponent`，速度沿持有者的前方。冷却时间内不会再生成。Sample 的棋盘格方块挂了这把枪，子弹预制体是 `assets/Prefabs/Bullet.hprefab`。

子弹生成后，持有者如果是动态刚体，会沿自己前方的反方向吃到 `RecoilImpulse`。瞄准它的第三人称相机同时把 `Pitch` 加上 `RecoilPitch`，仍然限制在 ±80 度。玩家身体的朝向下一帧会被行星向上对齐盖掉，所以可见的抬头在相机上。

## 行星上行走

`PlayerMoveComponent` 挂在动态刚体上。有窗口时，W A S D 按相机朝向合成 `WishDirection`。物理步进前把这个方向投影到行星切面再 `AddForce`，所以朝行星中心的分量不会把人推离地表。没有窗口时直接写 `WishDirection`。Sample 的棋盘格方块站在行星 +X 一侧，关掉了世界重力，改由 `PlanetGravityComponent` 拉向行星。方块上原来的 Rotator 脚本已去掉，避免和刚体抢旋转。

每步物理之后，玩家的本地 +Y 被转到离开行星中心的方向，绕这个轴的朝向保持原来的前方。方块不再在表面上翻滚。

Play 开始时鼠标锁定。Esc 解开，以便去点 Stop；在视口里再按左键会重新锁定。转头只在锁定时生效。

脚本里可以用 `Hazel.Scene.FindEntityByTag` 或检查器里的 Entity 字段拿到另一个实体，再读它的 `Translation`。

## 自测

```powershell
cmake --build --preset=debug --target Hazelnut HazelTests
ctest -C Debug --test-dir build\msvc-debug -R "Gameplay"
```

Play Sample 时，橙色方块应向原点的棋盘格方块靠近，视角从方块的后上方看过去。
