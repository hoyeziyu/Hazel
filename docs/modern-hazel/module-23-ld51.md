# M23 — LD51 Dichotomy 缩小版

> 工程在 `C:\project\cherno\HazelCusGame\LD51`。双 11×11 格子：玩家走沙盒（z = -11..-1），复制体走关卡区（z = 0..10）。10 秒一轮，先操作 Player，再由 PlayerReplicator 回放。

---

## 目标

| 项 | 说明 |
|----|------|
| 可玩闭环 | Hazelnut `--play` 与 Hazel-Runtime 都能加载关卡 A，走动、回放、切关、慢动作、踩刺重生 |
| 脚本 ID | 实体 UUID 以十进制字符串进 JS，避免 `Number` 丢掉 64 位精度 |
| 脚本更新 | `OnUpdate` 先快照实体，脚本里可以创建/销毁实体 |
| Runtime 打包 | `BuildSamplePack` 先 `LoadProjectScripts`，Pack 场景保留 `ScriptComponent` |

这是缩小版：动画、机关和原作仍有差距。验收标准是关卡能加载、能走、能切关。

---

## 打开

编辑器：

```powershell
cd C:\project\cherno\Hazel\bin\Debug-windows-x86_64\Hazelnut
.\Hazelnut.exe C:\project\cherno\HazelCusGame\LD51\LD51.hzproj --play
```

Runtime（先有 Pack）：

```powershell
cd C:\project\cherno\Hazel\bin\Debug-windows-x86_64\Hazel-Runtime
.\Hazel-Runtime.exe C:\project\cherno\HazelCusGame\LD51
```

操作：WASD / 方向键走格子，按住 F 慢动作，N 下一关。编辑器 HUD 显示倒计时、当前回合、关卡名。Hazel-Runtime 没有 ImGui，所以不画这层 HUD。

---

## 玩法脚本

| 文件 | 职责 |
|------|------|
| `Levels.ts` | 各关 tiles / items / traps |
| `LevelManager.ts` | 实例化 Prefab、显隐、桥、斧、死亡、切关 |
| `TimeManager.ts` | 10 秒换边、慢动作、FOV |
| `Player.ts` | 人类玩家格子移动 |
| `PlayerReplicator.ts` | 记录并回放移动 |

沙盒格子存在 `x,z+11`。`GetTileAt` 先查 `x,z`，再查 `x,z+11`。迷雾只挡关卡区（`z >= 0`），沙盒始终可走。

关卡 B 场景出生点 `[0,0,-5]` / `[0,0,5]` 落在刺上。`PlaceActorsOnSafeTiles` 把双方放到最近的安全草地；B 上玩家会到 `[0,0,-3]`。从这里按 S 会踩到刺，死亡后回到该出生点，回合计时重置。

`TimeManager.Reset` 只重置计时和慢动作，不清 HUD。切关或死亡后 Bridges / Axe / Level 行还在。

---

## 引擎侧为 LD51 修过的问题

**UUID 精度。** LD51 实体 ID 例如 `16876354252294603920`，超过 JS 安全整数。以前 `this.ID` / `Hazel._id()` 走 `Number`，脚本读到的变换会落到 `(0,0,0)`。现在实例写入字符串 `_id`，`ID` getter 也返回字符串。

**OnUpdate 迭代。** 按 N 切关会在脚本更新中创建/销毁实体。直接扫 EnTT `ScriptComponent` view 会让后续脚本停更，HUD 消失。`OnRuntimeStart` / `OnUpdateRuntime` 都先快照再调用。

**CLI 打包。** `SceneSerializer` 在 `ScriptEngine::IsValidScript` 为假时跳过脚本。`BuildSamplePack` 以前没加载项目脚本，打出来的 Runtime 场景只剩两个角色方块。现在打包前初始化并加载脚本，结束后 `ShutdownHost`。

---

## 验证

```powershell
cmake --build --preset=debug
ctest --preset debug --output-on-failure
```

真机：

- Hazelnut `--play`：关卡 A、HUD、走动、N 到 B、Stop 回编辑态、再 Play 回到关卡 A
- Hazel-Runtime：关卡 A、回合计时、走动、复制体回放、按住 F 后回合明显变慢、N 到 B、S 踩刺后计时重置

单测：`TranslationWorksWithLargeEntityId`、`LaterScriptStillUpdatesAfterEntityMutation`。

---

## 相关模块

- M15 TypeScript — [module-15-typescript-scripting.md](./module-15-typescript-scripting.md)
- M18 动画 — [module-18-animation.md](./module-18-animation.md)
- M22 Play / Pack — [module-22-play-from-pack.md](./module-22-play-from-pack.md)
- 工程说明 — `C:\project\cherno\HazelCusGame\LD51\AGENTS.md`
