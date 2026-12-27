# tests — Google Test

引擎逻辑单测，链接 `Hazel::Engine`。gtest 由 vcpkg 提供。

上级索引：**[`../AGENTS.md`](../AGENTS.md)**

---

## 构建与运行

```powershell
cmake --build --preset=debug --target HazelTests
ctest --preset debug --output-on-failure
.\bin\Debug-windows-x86_64\Tests\HazelTests.exe
```

- 开关：`HAZEL_BUILD_TESTS`
- 产物：`bin/<Config>-windows-x86_64/Tests/HazelTests.exe`
- 新文件：加入 `tests/`，并写入 `tests/CMakeLists.txt` 的 `add_executable(HazelTests ...)`

---

## 现有用例

| 文件 | 覆盖 |
|------|------|
| `SceneTests` / `TransformTests` / `HierarchyTests` | 场景、变换、父子 |
| `MaterialTests` / `LightTests` / `MeshImportTests` | 材质、灯光、网格导入 |
| `Physics2DTests` / `PhysicsTests` / `GameplayTests` | Box2D、Jolt、Fragile 组件 |
| `NativeScriptTests` / `TypeScriptTests` / `ScriptRuntimeTests` | 脚本 |
| `AudioTests` / `AnimationTests` / `RuntimeTests` | 音频、动画、Pack/Runtime、EditorAssetManager 复用 |

`HAZEL_REPO_ROOT` 指向仓库根，方便加载 SampleProject。

无 OpenGL 上下文时不要调 `Renderer::Init()` 或真正提交绘制。需要窗口/GPU 的路径放到编辑器手测。

性能基准在 `benchmarks/`，目标 `HazelBench`，不走 ctest。
