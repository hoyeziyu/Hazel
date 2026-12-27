# Script — TypeScript 与 NativeScript

游戏脚本默认用 TypeScript，经 `tsc` 变成 JS，由进程内 QuickJS 执行。C++ NativeScript 用于内置控制器。

上级索引：**[`../../../AGENTS.md`](../../../AGENTS.md)** · 笔记 `docs/modern-hazel/module-15-typescript-scripting.md`

---

## 文件

| 文件 | 职责 |
|------|------|
| `ScriptEngine.*` | QuickJS host、加载 JS、实例化、字段元数据 |
| `ScriptObject.h` | 单个脚本实例 |
| `ScriptEntityStorage.*` | 实体 UUID → 脚本实例 |
| `ScriptBuilder.h` | 调平台 `tsc` |
| `NativeScriptFactory` / `NativeScriptRegistry` | 按类名绑定 C++ 脚本 |
| `FlyCameraControllerScript` / `JumpControllerScript` | 内置 NativeScript |

CMake：`HZ_SCRIPTING`（默认 ON）。关掉后脚本 API 为空实现。

---

## TypeScript 约定

工程目录：

```
assets/Scripts/
├── tsconfig.json          # module: none，outFile → Binaries/<Name>.js
├── Source/*.ts
├── Source/hazel.d.ts      # 仅给 tsc，不进运行时
└── Binaries/<Name>.js
```

- 不要 `import` / `export`。类挂在全局，文件末尾 `Hazel.register("Game.Class", Class, fields)`。
- 脚本 ID 是类全名的 FNV-1a 哈希，场景 YAML 写 `ScriptName`。
- 打开工程或菜单 Build TypeScript 时编译；Runtime 只加载已有 `.js`。

Play：`OnRuntimeStart` 构造 JS 对象、写入 `_id` 与检查器字段、调 `OnCreate`；每帧 `OnUpdate(dt)`。

实体 UUID 是 64 位整数，超过 JS `Number` 安全整数范围。脚本侧 `this.ID` / `Hazel._id()` 一律用十进制字符串，不要转成 `Number`。

`hazel.d.ts` 暴露 Entity 变换、刚体、动画、音频、相机、文字，以及 `Hazel.Input` / `Scene` / `Audio` / `RuntimeHUD` / `Time`。

---

## NativeScript

`NativeScriptComponent.ClassName` 在 `OnRuntimeStart` 由 `NativeScriptFactory::BindSceneScripts` 绑定。也可在 C++ 里 `Bind<T>()`。

---

## 修改时注意

- 新脚本 API：C++ 注册 JS 函数 + 更新各工程的 `hazel.d.ts`。
- `tsconfig.json` 的 `files` 必须列出新 `.ts`。
- 无 `tsconfig.json` 的工程（如 Fragile）会打 “TypeScript project not found”，这是预期。
