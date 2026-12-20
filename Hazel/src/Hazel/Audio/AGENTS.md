# Audio — miniaudio 播放

CMake：`HZ_AUDIO`（默认 ON）。`Application` 构造时 `AudioEngine::Init()`，每帧 `Update()`。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-17-miniaudio.md`、`module-20-soundbank.md`

---

## 文件

| 文件 | 职责 |
|------|------|
| `AudioEngine.*` | 播放 wav / SoundConfig、Stop、SoundBank |
| `SoundBank.*` | `assets/SoundBank.hsb` |
| `AudioCommandRegistry.*` | `AudioCommandsRegistry.hzr`：事件名 → SoundConfig |
| `AudioFileUtils.*` | 路径与格式辅助 |

Windows.h 会把 `PlaySound` 宏成 `PlaySoundA`。`AudioEngine.h` 在声明前 `#undef PlaySound`。

---

## 资产

- `.wav` → Audio
- `.hsoundc` → SoundConfig（引用 wav）
- 场景 `AudioComponent`：`SoundConfig` 或 `FilePath`，`PlayOnAwake` / `Loop` / `Volume`
- 脚本：`Hazel.Audio.PostEvent("Click")` 走 CommandRegistry

Build Asset Pack 时若有 SoundConfig 引用 wav，会生成 SoundBank。Forest 没有音频资产，日志里 “SoundBank build skipped” 是正常的。

---

## 修改时注意

- Pack 声明需要 SoundBank 时，Runtime 缺 `.hsb` 会启动失败。
- 单测：`tests/AudioTests.cpp`。
