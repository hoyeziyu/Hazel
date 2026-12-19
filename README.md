Hazel Game Engine

Windows + OpenGL 的 C++17 引擎。静态库是 `hazel-engine`，旁边有沙盒 `Sandbox`、编辑器 `Hazelnut`、独立运行时 `Hazel-Runtime` 和项目选择器 `Hazel-Launcher`。模块笔记在 [docs/modern-hazel/](docs/modern-hazel/README.md)。

## 依赖管理

第三方库主要通过 **vcpkg manifest**（`vcpkg.json`）管理；ImGui / ImGuizmo 为 **git submodule**（docking 版 UI）。

目录约定：

```
vendor/
├── vcpkg/              # vcpkg 工具（git submodule）
├── vcpkg_installed/    # 已安装的包（自动生成，勿提交）
├── imgui/              # ocornut/imgui docking 分支（git submodule）
├── ImGuizmo/           # Viewport Gizmo（git submodule）
└── Coral/              # 旧 C# 宿主子模块，当前构建不再使用
```

ImGui / ImGuizmo 由 `cmake/HazelImGui.cmake` 编译，不在 vcpkg 中。

当前 vcpkg 依赖：

- `spdlog` — 日志库
- `glfw3` — 窗口与输入
- `glad` — OpenGL 加载器
- `entt` — ECS 实体组件系统
- `glm` — 数学库
- `stb` — stb_image 等单头文件库
- `yaml-cpp` — YAML 序列化
- `gtest` — Google Test 单元测试（`tests/HazelTests`）
- `box2d` — 2D 物理
- `assimp` — 模型导入（关闭默认特性）
- `miniaudio` — 音频播放
- `joltphysics` — 3D 刚体（箱体碰撞）

均在 `vcpkg.json` 中声明，执行 `cmake --preset` 时自动安装。

Google Benchmark（`benchmarks/HazelBench`）通过 CMake FetchContent 获取，不在 `vcpkg.json` 中。

## 首次设置

1. 拉取 git submodules（vcpkg、ImGui、ImGuizmo）：

```
git submodule update --init --recursive
```

`vendor/imgui` 跟踪 **`docking`** 分支（见 `.gitmodules`）。脚本运行时是 `vendor/quickjs`。

脚本是 TypeScript，运行时嵌 QuickJS。编译脚本需要 Node.js，构建时用 `npx` 调用 `tsc`。不需要脚本时，把 CMake 选项 `HZ_SCRIPTING` 设为 `OFF`。

2. 初始化 vcpkg：

```
cd vendor/vcpkg
bootstrap-vcpkg.bat
cd ../..
```

3. 回到项目根目录配置和构建（不要在 `vendor/vcpkg` 里执行 cmake）：

```
cmake --preset=windows-msvc-debug
cmake --build --preset=debug
```

可选 CMake 选项（根 `CMakeLists.txt`）：

| 选项 | 默认 | 说明 |
|------|------|------|
| `HAZEL_BUILD_SANDBOX` | ON | 构建 Sandbox.exe |
| `HAZEL_BUILD_HAZELNUT` | ON | 构建编辑器 Hazelnut.exe |
| `HAZEL_BUILD_RUNTIME` | ON | 构建 Hazel-Runtime.exe |
| `HAZEL_BUILD_LAUNCHER` | ON | 构建 Hazel-Launcher.exe |
| `HAZEL_BUILD_SAMPLE_PACK_TOOL` | ON | 构建 AssetPack 命令行工具 |
| `HAZEL_BUILD_TESTS` | ON | 构建 Google Test（`HazelTests`） |
| `HAZEL_BUILD_BENCHMARKS` | ON | 构建 Google Benchmark（`HazelBench`） |
| `HZ_SCRIPTING` | ON | TypeScript 脚本（QuickJS + `tsc`） |
| `HZ_AUDIO` | ON | miniaudio 播放 |

首次执行 `cmake --preset` 时，vcpkg 会根据 `vcpkg.json` 自动安装 `spdlog`、`gtest` 等依赖。

`CMAKE_TOOLCHAIN_FILE` 已在 `CMakePresets.json` 中配置为：
`vendor/vcpkg/scripts/buildsystems/vcpkg.cmake`

## 添加新依赖

1. 编辑 `vcpkg.json`，在 `dependencies` 中加入包名，例如：

```json
{
  "dependencies": [
    "spdlog",
    "glfw3"
  ]
}
```

2. 在对应 `CMakeLists.txt` 中链接：

```cmake
find_package(glfw3 CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PUBLIC glfw)
```

3. 重新配置项目：

```
cmake --preset=windows-msvc-debug
```

## 运行

在 **exe 所在目录**启动。`DotNet` 和打包进去的 `SampleProject` 按 exe 所在目录查找，`assets/shaders/` 按当前工作目录查找，所以这两个目录要是同一个。

```powershell
# 沙盒
cd .\bin\Debug-windows-x86_64\Sandbox
.\Sandbox.exe

# 编辑器。不带参数时打开 exe 旁边的 SampleProject\Sample.hzproj
cd .\bin\Debug-windows-x86_64\Hazelnut
.\Hazelnut.exe SampleProject\Sample.hzproj

# 启动后直接进入 Play
.\Hazelnut.exe SampleProject\Sample.hzproj --play

# 独立运行时。不带参数时读 exe 旁边的 SampleProject
cd .\bin\Debug-windows-x86_64\Hazel-Runtime
.\Hazel-Runtime.exe

# 项目选择器，选中后启动旁边的 Hazel-Runtime.exe
cd .\bin\Debug-windows-x86_64\Hazel-Launcher
.\Hazel-Launcher.exe
```

给运行时传项目目录时，用该目录的路径，目录里要有一个 `.hzproj`：

```powershell
.\Hazel-Runtime.exe E:\project\cherno\Hazel\Hazelnut\SampleProject
```

`BuildSamplePack.exe` 把该项目的 `AssetPack.hap`、`Project.hdat` 和 `SoundBank.hsb` 写进项目的 `assets/`。参数用项目目录的绝对路径：

```powershell
.\bin\Debug-windows-x86_64\Tools\BuildSamplePack.exe E:\project\cherno\Hazel\Hazelnut\SampleProject
```

## 单元测试（Google Test）

测试代码在 `tests/`，可执行文件 `HazelTests`，用于验证引擎模块（Scene、Components、序列化等）。

```powershell
# 构建
cmake --build --preset=debug --target HazelTests

# 运行全部测试（CMakePresets 已配置 testPresets）
ctest --preset debug --output-on-failure

# 或直接运行
.\bin\Debug-windows-x86_64\Tests\HazelTests.exe
```

新增测试：在 `tests/` 添加 `*Tests.cpp`，并注册到 `tests/CMakeLists.txt`。

## 性能基准（Google Benchmark）

基准代码在 `benchmarks/SceneBench.cpp`，可执行文件 `HazelBench`。与单元测试不同，**不走 ctest**，结果打印在终端。

```powershell
# 建议用 Release 测性能
cmake --preset=windows-msvc-release
cmake --build --preset=release --target HazelBench

.\bin\Release-windows-x86_64\Benchmarks\HazelBench.exe --benchmark_min_time=0.5s

# 只跑某一个 benchmark
.\bin\Release-windows-x86_64\Benchmarks\HazelBench.exe --benchmark_filter=BM_SceneCreateEntity

# 导出 JSON
.\bin\Release-windows-x86_64\Benchmarks\HazelBench.exe --benchmark_out=bench.json --benchmark_out_format=json
```

输出列含义：**CPU** 为每次迭代 CPU 时间（优先参考），**Time** 为墙钟时间，**Iterations** 为自动迭代次数。

## 构建产物目录

构建产物目录（对齐 Premake）：

```
bin/<Config>-windows-x86_64/<ProjectName>/     # 最终 exe / lib / dll
bin-int/<Config>-windows-x86_64/<ProjectName>/ # 中间文件 .obj / .pdb
```

常见产物：

| 路径 | 说明 |
|------|------|
| `bin/.../Sandbox/Sandbox.exe` | 沙盒应用 |
| `bin/.../Hazelnut/Hazelnut.exe` | 编辑器，旁边带一份 SampleProject |
| `bin/.../Hazel-Runtime/Hazel-Runtime.exe` | 独立运行时 |
| `bin/.../Hazel-Launcher/Hazel-Launcher.exe` | 项目选择器 |
| `bin/.../Tools/BuildSamplePack.exe` | 给项目打 AssetPack |
| `bin/.../Hazel/hazel-engine.lib` | 引擎静态库 |
| `bin/.../Tests/HazelTests.exe` | 单元测试 |
| `bin/.../Benchmarks/HazelBench.exe` | 性能基准 |

## 打包和发布

Release 构建之后，CPack 把编辑器、运行时、启动器和沙盒收成一个 Windows ZIP：

```powershell
cmake --preset=windows-msvc-release
cmake --build --preset=release
ctest --preset=release
cpack --preset windows-release-zip
```

包在 `build/msvc-release/Hazel-1.0.0-Windows.zip`。解开后进入对应目录运行 `Hazelnut.exe` 或 `Hazel-Runtime.exe`。

推送 `v*` 标签会触发 `.github/workflows/release.yml`。Windows 上配置、构建、测试、打包之后，GitHub 会建一个同名 Release，附件是这个 ZIP。例如：

```powershell
git tag v1.0.0
git push origin v1.0.0
```
