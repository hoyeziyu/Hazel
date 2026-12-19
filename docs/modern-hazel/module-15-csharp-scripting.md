# M15 — C++ 和 TypeScript 怎么接在一起

游戏脚本用 TypeScript 写，引擎是 C++。两边不共享类型系统，中间隔着一层 JavaScript。这篇笔记按当前代码把这条路走完：文件怎么变成一个可调用的对象，C++ 函数怎么出现在脚本里，检查器里的数字怎么写回脚本字段。

## 三层各自干什么

| 层 | 谁 | 干什么 |
|----|----|--------|
| TypeScript | 你写的 `Rotator.ts`、`Mover.ts` | 类、字段、编辑器补全。`hazel.d.ts` 只给 `tsc` 看，不进游戏 |
| JavaScript | `tsc` 打出的 `Sample.js` | QuickJS 真正执行的文本 |
| C++ | `ScriptEngine` + QuickJS | 创建解释器、挂 C 函数、按实体调用 `OnCreate` / `OnUpdate` / `OnDestroy` |

TypeScript 不会在运行时存在。`tsc` 把类型擦掉，留下普通的 JavaScript 类。QuickJS 是嵌进进程里的解释器，静态库 `qjs`，源码在 `vendor/quickjs`（quickjs-ng 0.10.1）。引擎只编译 `cutils.c`、`libregexp.c`、`libunicode.c`、`quickjs.c`、`xsum.c`，不用上游那份会改构建类型的 CMake。

CMake 选项 `HZ_SCRIPTING` 默认打开。关掉之后脚本相关函数是空的，场景仍能跑。

## 从一次按键到方块转起来

以 Sample 里挂了 `Sample.Rotator` 的棋盘格方块为例。

1. 构建时 `HazelTypeScriptBuild` 在 `Hazelnut/SampleProject/assets/Scripts` 里执行 `tsc -p tsconfig.json`，得到 `Binaries/Sample.js`。
2. 打开工程时 `EditorLayer::OpenProject` 再编一次，然后 `ScriptEngine::LoadProjectAssembly` 把目录里的每个 `.js` 读进 QuickJS。
3. `Sample.js` 末尾调用 `Hazel.register("Sample.Rotator", Rotator, fields)`。C++ 记下构造函数，并用类名的 FNV-1a 哈希当作脚本 ID。
4. 场景 YAML 里这个方块的 `ScriptName` 是 `Sample.Rotator`。反序列化时用同一个哈希填上 `ScriptComponent.ScriptID`。
5. Play 开始，`Scene::OnRuntimeStart` 用构造函数做出一个 JS 对象，把检查器里的 `Speed` 写到对象上，再调用 `OnCreate`。
6. 每一帧 `Scene::OnUpdateRuntime` 调用 `OnUpdate(dt)`。脚本读 `this.Rotation`，改 `y`，再写回去。读和写都是 C++ 函数，直接改这个实体的 `TransformComponent`。

```
Rotator.ts
  └─ tsc ─► Sample.js
              └─ QuickJS 执行 Hazel.register
                    └─ C++ 保存构造函数和字段元数据
                          └─ Play：JS_CallConstructor
                                └─ OnUpdate ─► JsGetRotation / JsSetRotation
                                      └─ TransformComponent.Rotation
```

## TypeScript 这边约定什么

示例在 `Hazelnut/SampleProject/assets/Scripts/`。

| 文件 | 作用 |
|------|------|
| `Source/Rotator.ts` | 绕 Y 轴转，字段 `Speed` |
| `Source/Mover.ts` | W A S D 平移，字段 `Speed` |
| `Source/hazel.d.ts` | `Hazel.Entity`、场景、物理、动画、音频、HUD、`register` 的声明 |
| `tsconfig.json` | `module: none`，`outFile` 指向 `Binaries/Sample.js` |

`module: none` 配 `outFile` 会把列出的文件收成**一个**脚本，类都落在全局作用域。QuickJS 按全局脚本执行（`JS_EVAL_TYPE_GLOBAL`），没有模块加载器，所以不要写成 `import` / `export`。

`hazel.d.ts` 用 `declare namespace Hazel`。它不生成运行时代码，只让 `tsc` 知道 `this.Rotation` 和 `Hazel.Log.Info` 的形状。运行时的 `Hazel` 是 C++ 在执行脚本之前放进解释器的。

每个类在文件末尾自己登记：

```ts
Hazel.register("Sample.Rotator", Rotator, [
  { name: "Speed", type: "Float", default: 1.5 }
]);
```

名字、构造函数、检查器字段都在这一次调用里交给 C++。QuickJS 看不到 TypeScript 的类型，也没有 C# 那种反射，所以字段必须手写在 `register` 里。漏登记的字段不会出现在检查器里，场景也不会保存它。

## C++ 先放好 Hazel 这个对象

`ScriptEngine::InitializeHost` 创建 `JSRuntime` 和 `JSContext`。接着 `InstallBindings` 做两件事。

第一件是执行一段写死在 `ScriptEngine.cpp` 里的前言 `kPrelude`。它定义：

- `Hazel.Entity`：空类，脚本用 `extends Hazel.Entity`
- `Hazel.Log`、`Hazel.Input`、`Hazel.KeyCode`、`Hazel.MouseButton`、`Hazel.Time`
- `Hazel.Scene`、`Hazel.Audio`、`Hazel.RuntimeHUD`、`Hazel.RuntimeWorldLabel`
- `Hazel.register`、`Hazel.wrap`
- `ID`、`Tag`、`Translation`、`Rotation`、`Scale`、`Parent`、`Children` 的 getter / setter
- `HasComponent`、`FindEntityByTag`、`Destroy`，以及刚体、动画、音频、相机、文字的访问器

这些 JS 函数自己不碰引擎，它们转去调 `Hazel._log`、`Hazel._getRotation` 这种下划线函数。

第二件是把 C 函数挂到 `Hazel` 对象上。`JS_NewCFunction` 把一个 C 函数指针包成 JS 函数，`JS_SetPropertyStr` 把它放进对象。对应关系：

| JS | C++ |
|----|-----|
| `Hazel._id` | `JsId` |
| `Hazel._getTranslation` / `_setTranslation` | `JsGetTranslation` / `JsSetTranslation` |
| `Hazel._getRotation` / `_setRotation` | `JsGetRotation` / `JsSetRotation` |
| `Hazel._getScale` / `_setScale` | `JsGetScale` / `JsSetScale` |
| `Hazel._log` / `_warn` | `JsLog` / `JsWarn` |
| `Hazel._key` / `_mouse` / `_mousePos` | 键盘、鼠标键、鼠标位置 |
| `Hazel._findEntityByTag` / `_createEntity` / `_destroyEntity` / `_getEntities` | 场景实体查找、创建、销毁 |
| `Hazel._getTag` / `_setTag` / `_hasComponent` / `_getParent` / `_setParent` / `_getChildren` | 标签、组件、层级 |
| `Hazel._getVelocity2D` 等 | 2D / 3D 刚体速度、冲量、力、重力缩放 |
| `Hazel._getAnimState` 等 | 动画状态、时间、是否播放 |
| `Hazel._playSoundConfig` / `_postEvent` | SoundConfig 与音频事件 |
| `Hazel._instantiatePrefab` | 实例化预制体 |
| `Hazel._getFov` / `_getText` 等 | 相机 FOV 与文字 |
| `Hazel._hudSetLine` / `_worldLabelSet` | HUD 与世界标签 |
| `Hazel._getTimeScale` / `_setTimeScale` | 时间缩放 |
| `Hazel._register` | `JsRegister` |

`KeyCode` 的数字和 GLFW 一致：W = 87，A = 65，S = 83，D = 68。没有窗口时 `Application::HasInstance()` 为假，`JsKey` 一律返回没按下，这样单元测试里调用 `Mover` 不会去碰 GLFW。

`JS_SetContextOpaque` 把 `ScriptEngine*` 藏在 context 里。`JsRegister` 用 `JS_GetContextOpaque` 拿回来，才能改 C++ 里的表。

## 当前实体：C 函数看不见 JS 的 this

`JsGetRotation` 的签名是 QuickJS 规定的 `(context, this, argc, argv)`。脚本写 `this.Rotation` 时，这个 `this` 是 JS 对象，C++ 的 `TransformComponent` 不在里面。

引擎用一个全局的 `s_CurrentEntity` 记住“现在正在跑谁”。

- `Instantiate` 在 `JS_CallConstructor` 之前把它设成实体的 UUID。
- `CallMethod` 在 `JS_Call` 之前再设一次。
- getter / setter 用 `ScriptEngine` 的当前场景，按这个 UUID 找到 `Entity`，再改 `TransformComponent`。

所以变换不是复制进 JS 的。每次读都现做一个 `{x, y, z}` 普通对象，每次写都把这个对象的三个数解析回 `glm::vec3`。

这也是 `Mover` 不能写成 `this.Translation.x += ...` 的原因。`+=` 改的是刚拿出来的那个临时对象，C++ 侧的平移还是旧的。正确写法是取出、改分量、再整体赋回去：

```ts
const translation = this.Translation;
translation.x += x * this.Speed * ts;
this.Translation = translation;
```

`Rotator` 对 `Rotation` 同样处理。

`this.ID` 仍用数字交出去，旧测试按数字比较。JS 的数字是双精度，超过 2^53 的整数不能精确表示。`FindEntityByTag`、`CreateEntity` 和检查器里的 Entity 字段走字符串 ID，脚本用 `Hazel.wrap(id)` 得到另一个实体，再读它的 `Translation`。不要用 `this.ID` 去比较一个完整的 64 位随机 UUID。

## 登记和两个哈希

`JsRegister` 收到名字、构造函数，以及可选的字段数组。

脚本 ID 是类全名的 FNV-1a，放进 `UUID`：

```text
GetScriptIDByFullName("Sample.Rotator")
  = FNV-1a("Sample.Rotator")
```

`Hash::GenerateFNVHash` 还会把结尾的 `'\0'` 算进去。登记和场景解析必须走同一个函数，两边才对得上。

字段 ID 是 `FNV-1a(全名 + "." + 字段名)`，例如 `Sample.Rotator.Speed`。YAML 里每个字段存的是这个 32 位 ID。

构造函数用 `JS_DupValue` 多留一份引用，放进 `Host::Constructors`。QuickJS 的 `JS_SetPropertyStr` 会吃掉传入的引用，取出来的值用完要 `JS_FreeValue`。这个所有权是接 C API 时最容易错的地方。

登记之后 `ScriptMetadata` 里有类名，以及每个字段的名字、`DataType` 和默认值缓冲。检查器遍历 `GetAllScripts()` 填下拉框。

## 字段怎么从检查器进到脚本

C++ 不把字段存在 JS 里。每个实体一份 `EntityScriptStorage`，字段值是一块 `Buffer`（Float 4 字节，Int 4 字节，Bool 用 `uint32_t` 的 0 / 1）。

Play 创建实例的顺序：

1. `InitializeEntityStorage` 按元数据建缓冲，默认值从 `register` 的 `default` 拷进来。
2. `JS_CallConstructor` 跑类的字段初始化（`Speed = 1.5` 会在构造函数里再赋一次）。
3. `ApplyFields` 用缓冲里的值覆盖 JS 对象上的同名属性。检查器里改过的 `Speed` 在这一步赢过类里的初始值。
4. 然后才调用 `OnCreate`。

脚本在 `OnUpdate` 里读的 `this.Speed` 是普通 JS 数字，这一帧里改它不会写回 `Buffer`。下一帧也不会自动从 JS 读回来。要让改动留下来，得在 C++ 侧改存储，或者以后再加“脚本写回字段”的绑定。当前精简版是检查器 → 缓冲 → 进入 Play 时灌进 JS。

场景保存时 `SceneSerializer` 把 `ScriptID`、`ScriptName` 和字段写进 YAML。读回来时，ID 为 0 或者对不上已加载脚本，就用 `ScriptName` 再哈希一次。所以场景里可以先写：

```yaml
ScriptComponent:
  ScriptID: 0
  ScriptName: Sample.Rotator
```

脚本先加载、场景后加载时，ID 会被填上。Sample 的棋盘格方块就是这样挂上 `Sample.Rotator` 的。

## 生命周期落在场景循环的哪

`ScriptComponent::Instance` 的类型名叫 `CSharpObject`，这是换语言时留下的名字。里面是一个 `JsHandle`：实体 UUID，加上那个 JS 对象。

| 时机 | 调用 |
|------|------|
| `Scene::OnRuntimeStart` | 先给所有脚本 `Instantiate`，再逐个 `Invoke("OnCreate")` |
| `Scene::OnUpdateRuntime` | `Invoke("OnUpdate", dt)`。`dt` 已经乘过 `Time::GetTimeScale()` |
| `Scene::OnRuntimeStop` | `Invoke("OnDestroy")`，然后 `DestroyInstance` 释放 JS 对象 |

`OnCreate` 放在第二个循环，是为了创建实例时别的实体已经在场景里。`Hazel.Scene.FindEntityByTag` 这时能读到另一个实体的变换。

`CallMethod` 找不到函数就直接返回。只有 `OnUpdate` 的类不会因为没有 `OnCreate` 而失败。JS 抛异常时 `DumpException` 打到 `HZ_CORE_ERROR`，同一帧里后面的实体继续跑。

停止 Play 时编辑器先 `OnRuntimeStop`，再把当前场景设成空。`DestroyInstance` 还要靠当前场景找到组件，所以顺序不能反。

## 重新加载为什么要换一个 Context

`class Rotator` 在全局作用域里不能声明第二次。打开工程会加载一次 `Sample.js`，进入 Play 时 `Project::SetActiveRuntime` 又加载一次。

`LoadProjectAssembly` 因此不只是再 `eval` 一遍。它丢掉旧的构造函数引用，`JS_FreeContext`，再建一个新 context，重新执行前言和绑定，然后读 `.js`。全局的类声明从空白开始，`Rotator` 可以再声明一次。

热重载看的是 `Sample.js` 的写入时间（`EditorLayer::CheckScriptAssemblyHotReload`）。菜单是 **Build → Build TypeScript**，然后 **Reload Scripts**。

## 文件地图

| 文件 | 职责 |
|------|------|
| `cmake/HazelQuickJS.cmake` | 把 QuickJS 编成 `qjs` |
| `cmake/HazelScripting.cmake` | `tsc` 自定义目标；编辑器、Runtime、Launcher 依赖它 |
| `Hazel/src/Hazel/Script/ScriptEngine.cpp` | 前言、C 绑定、登记、实例化、调用 |
| `Hazel/src/Hazel/Script/ScriptEngine.h` | 元数据、加载、实例化的接口 |
| `Hazel/src/Hazel/Script/CSharpObject.h` | 一个 JS 实例的句柄，`Invoke` 两个重载 |
| `Hazel/src/Hazel/Script/ScriptEntityStorage.hpp` | 每实体字段缓冲 |
| `Hazel/src/Platform/Windows/WindowsScriptBuilder.cpp` | 编辑器里再调一次 `tsc` |
| `Hazel/src/Hazel/Project/Project.cpp` | 脚本路径是 `{工程}/{ScriptModulePath}/{工程名}.js` |
| `Hazel/src/Hazel/Scene/Scene.cpp` | Play 开始、每帧、停止时调用脚本 |
| `Hazel/src/Hazel/Scene/SceneSerializer.cpp` | `ScriptID`、`ScriptName`、字段 |
| `tests/ScriptRuntimeTests.cpp` | 旋转、字段、重载、异常、Sample.js |
| `benchmarks/ScriptBench.cpp` | 每帧更新 1 / 32 / 256 个实体 |

`ScriptGlue.cpp` 是旧的 C# InternalCall 表，已经从构建里拿掉。`vendor/Coral` 还在仓库里，当前 CMake 不再编译它。

## 脚本现在能做什么

对照旧 C# InternalCall，TypeScript 这边已经接上：

- 变换、`ID`、`Tag`、父子层级
- `FindEntityByTag`、`CreateEntity`、`DestroyEntity`、`GetEntities`
- `HasComponent`，以及 2D / 3D 刚体、动画、音频、相机、文字
- `Log.Info` / `Warn`，键盘、鼠标，时间缩放
- 检查器字段 Float、Int、Bool、Entity、Prefab
- 预制体实例化、SoundConfig、音频事件、HUD、世界标签

没有：完整 SoundGraph、网格碰撞、Vulkan。这些仍按缩小版引擎的范围停在外面。

## 自己加一个 C++ 函数给脚本

以“把日志多一个 Warn”为例，要动的是同一条缝，不是新开一种机制。

1. 在 `hazel.d.ts` 里给 `Hazel.Log` 加上 `Warn`，`tsc` 才认。
2. 在 `kPrelude` 里写 `Warn: function(message) { Hazel._warn(String(message)); }`。
3. 写一个符合 `JSCFunction` 的 C 函数，内部调用 `HZ_CORE_WARN` 或 `HZ_WARN`。
4. 在 `InstallBindings` 里 `JS_SetPropertyStr(..., "_warn", JS_NewCFunction(...))`。
5. 如果函数要改某个实体，先依赖 `s_CurrentEntity`，不要从 JS 传一个 C++ 指针进来。

字段类型如果超出 Float / Int / Bool，要同时改 `JsRegister` 的默认值读取、`ApplyFields`，以及 `SceneSerializer` 的 YAML。只改一边的话，检查器能看到，Play 时灌不进去。

## 自测

```powershell
cmake --preset=windows-msvc-debug
cmake --build --preset=debug --target Hazelnut HazelTests HazelBench
ctest -C Debug --test-dir build\msvc-debug -R "Script"
.\bin\Debug-windows-x86_64\Benchmarks\HazelBench.exe --benchmark_filter=BM_Script --benchmark_min_time=0.2s
```

打开 SampleProject 再 Play。日志里应有 `QuickJS host initialized`、`Registered Sample.Rotator`、`Rotator attached to entity 3`。原点棋盘格方块的 `Speed` 默认 1.5，大约每秒转 1.5 弧度。

回归测试锁住的行为：平移和缩放能写回组件，检查器覆盖默认值，`OnCreate` / `OnDestroy` 会跑，缺方法和 JS 异常不会拆掉宿主，同一份脚本加载两次仍然能创建实例，未知脚本名在反序列化时被跳过，`FindEntityByTag` 能读到另一个实体的平移，Entity 字段、文字、HUD 和时间缩放能从脚本写回。
