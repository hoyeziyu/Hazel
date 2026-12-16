# M15 — TypeScript 脚本（QuickJS）

原先的 C# / Coral 宿主已换成精简版。Play 模式运行 `tsc` 编出的 JavaScript，运行时是嵌入的 QuickJS。

## 依赖

- Node.js（构建时 `npx` 调用 `typescript`）
- `vendor/quickjs`（quickjs-ng，只编译运行时 C 源）
- CMake 选项 `HZ_SCRIPTING`（默认 ON）

## 脚本

示例在 `Hazelnut/SampleProject/assets/Scripts/`：

| 文件 | 作用 |
|------|------|
| `Source/Rotator.ts` | 绕 Y 轴旋转，字段 `Speed` |
| `Source/Mover.ts` | WASD 平移，字段 `Speed` |
| `Source/hazel.d.ts` | `Hazel.Entity` / `Log` / `Input` 声明 |
| `tsconfig.json` | `module: none`，输出 `Binaries/Sample.js` |

脚本类继承 `Hazel.Entity`，实现 `OnCreate` / `OnUpdate`。没有运行时反射，类在文件末尾调用 `Hazel.register(name, ctor, fields)` 登记名字和检查器字段。

## 绑定

精简版只保留：

- `Translation` / `Rotation` / `Scale` / `ID`
- `Input.IsKeyPressed` 与 `KeyCode` 的 W A S D
- `Log.Info`
- Float / Int / Bool 字段（写入现有 `ScriptStorage`，YAML 和检查器沿用）

组件访问、刚体加力、预制体、动画、音频、文字和 HUD 的旧 C# 调用不在这一版里。

## 编辑器

1. 打开 SampleProject
2. 给实体加 **Script**，类名选 `Sample.Rotator` 或 `Sample.Mover`
3. **Build → Build TypeScript**，再 **Reload Scripts**
4. Play。Sample 里原点的棋盘格方块挂了 `Sample.Rotator`，会绕 Y 轴转

场景里 `ScriptID: 0` 且写了 `ScriptName` 时，脚本加载后按名字解析。

## 自测

```powershell
cmake --preset=windows-msvc-debug
cmake --build --preset=debug --target Hazelnut HazelTests
ctest -C Debug --test-dir build\msvc-debug -R "Script"
```

- [ ] 日志有 `QuickJS host initialized` 和 `Registered Sample.Rotator`
- [ ] Play 时棋盘格方块的朝向相对编辑模式发生变化
- [ ] `ScriptRuntimeTest.TypeScriptRotatorTurnsTheEntity` 通过
