# Debug — 性能分析与运行时 HUD

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)**

---

## 文件

| 文件 | 职责 |
|------|------|
| `Instrumentor.h` | Chrome trace：`HZ_PROFILE_*` |
| `RuntimeHUD.h/.cpp` | Play / Runtime 屏幕文字与世界标签 |

---

## Instrumentor

| 宏 | 作用 |
|----|------|
| `HZ_PROFILE_BEGIN_SESSION` / `END_SESSION` | 会话起止 |
| `HZ_PROFILE_FUNCTION()` | 以函数签名为 scope |
| `HZ_PROFILE_SCOPE(name)` | 手动命名 |

开关：`Instrumentor.h` 内 `#define HZ_PROFILE 0`。输出 `./log/HazelProfile-*.json`。

---

## RuntimeHUD

- 最多 8 行屏幕文字：`SetLine(index, text)`。脚本侧 `Hazel.RuntimeHUD.SetLine`。
- 最多 16 个世界标签：`TextComponent` 由 Scene 同步到 slot 8 之后。
- `OnRuntimeStart` 时 `Clear()`。

Forest / LD51 用 HUD 显示操作提示、倒计时、关卡名。

---

## 修改时注意

- 用 profiling 宏的客户端文件需能见到 `Instrumentor.h`。
- HUD 只存字符串；真正绘制在 Scene / Runtime 渲染路径。
