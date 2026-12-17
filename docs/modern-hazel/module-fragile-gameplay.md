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

后坐力和脚本里直接引用别的实体还没有。

## 自测

```powershell
cmake --build --preset=debug --target Hazelnut HazelTests
ctest -C Debug --test-dir build\msvc-debug -R "Gameplay"
```

Play Sample 时，橙色方块应向原点的棋盘格方块靠近，视角从方块的后上方看过去。
