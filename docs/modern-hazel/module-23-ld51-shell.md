# M23 — LD51 Dichotomy Shell

> 阶段 N：glTF Albedo 材质、斧子正弦摆动、玩家蒙皮动画。

---

## Phase A–L

见 git 历史：`ebca7e1` → `1ed2573`。

Phase L 把 Bridge、Spike、Goal、PressurePlate、Axe、Grass、Lava 的 glTF 收成 `.hmesh/.hsm`，编辑器可以拖 TextComponent 的 OffsetY，**N** 在 A–Z 间循环。当时的字母图是简化布局，不是原版谜题。

---

## Phase M

原版关卡把每一格编码进一个像素（`LevelReader`）：

| 通道 | 含义 | 取值 |
|------|------|------|
| R | 地块 | 0 空、1 草、30 刺、60 熔岩、90 致命熔岩、120 海、150 致命海、180 沙漠、210 致命沙漠 |
| G | 道具 | 0 无、30 压力板、60 上下桥、150 左右桥、250 终点 |
| B | 陷阱 | 0 无、30 左右斧、80 上下斧 |

| 项 | 说明 |
|----|------|
| 关卡图 | `assets/Levels/A.png`–`Z.png` 换成 `HazelGame/LD51-main` 的原版 11×11 |
| 新网格 | LavaTile_Deadly、Ocean、Ocean_Deadly、DesertTile、Desert_Deadly |
| 新 Prefab | `LavaDeadlyTile` / `OceanTile` / `OceanDeadlyTile` / `DesertTile` / `DesertDeadlyTile` |
| 斧方向 | `AxeUpDown` 绕 Y 转 90°，对应原版 `AxeTrapRotated` |

`LevelManager` 按 R 通道选 Prefab。致命海、致命沙漠、致命熔岩会让玩家死亡；普通海和沙漠可以走。

材质仍是 Checkerboard + Color。glTF 自带的 Albedo 贴图留在 `assets/models/ld51/`，下一阶段再进材质管线。

### 学习时看哪里

1. `LevelReader.cs` — 像素怎么变成枚举  
2. `LevelManager.LoadLevel` — 枚举怎么变成 Prefab  
3. `tools/ImportLd51Meshes.cpp` — glTF 句柄和 `.hmesh` 的对应关系  
4. `tests/LevelImageTests.cpp` — 锁住「26 张图必须覆盖全部通道取值」

### 验证

```powershell
cmake --build --preset=debug --target ImportLd51Meshes hazel-engine HazelTests Hazelnut
.\bin\Debug-windows-x86_64\Tools\ImportLd51Meshes.exe
dotnet build Hazelnut\LD51Project\assets\Scripts\LD51.csproj -c Debug
ctest -C Debug --test-dir build\msvc-debug --output-on-failure
.\bin\Debug-windows-x86_64\Hazelnut\Hazelnut.exe Hazelnut\LD51Project\LD51.hzproj
```

Play 后按 **N** 切关。A 关应出现原版布局，而不再是以前的单列教学关。

### 这次测到的时间

| 项 | 结果 |
|----|------|
| `ctest` 41 项 | 全部通过，合计 4.99s |
| `LevelImageTest`（26 张 11×11） | 0.12s |
| `Ld51OceanGltfImports` | 0.13s |
| `ImportLd51Meshes` 12 个 glTF | 约 1s，最重的是 Axe（1847 顶点）和 Desert_Deadly（1428 顶点） |

最慢的单项仍是 `AudioTest.EngineInitializesAndShutsDown`（0.61s），和本阶段无关。关卡图本身很小，加载成本在 Prefab 实例化，不在 PNG 解码。

---

## Phase L（上一提交）

| 项 | 说明 |
|----|------|
| HazelGame glTF 导入 | Bridge / SpikeTile / Goal / PressurePlate / Axe / GrassTile / LavaTile |
| `ImportLd51Meshes` 工具 | `bin/.../Tools/ImportLd51Meshes.exe` |
| TextComponent Gizmo | Edit 模式选中实体：黄线 + 圆点拖拽 **OffsetY** |
| A–Z 关卡 | 26 字母 PNG；`LevelGallery` 按字母序；**N** 切换 |

### 网格来源

模型自 `HazelGame/LD51-main/Assets/Models/` 复制至 `assets/models/ld51/`，经 Assimp 导入为 `.hmesh/.hsm`。仍使用 Checkerboard 材质 + Color 着色。

Phase L 的字母图按 `index % 6` 生成简化谜题。Phase M 已用原版像素图替换，下面的操作键仍然有效。

### 操作

| 键 | 功能 |
|----|------|
| W/A/S/D | 沙盒移动 |
| **N** | 下一字母关卡 (A→Z 循环) |
| Edit 视口 | 选中 TextComponent 实体，拖拽黄色圆点调 OffsetY |

### 验证

```powershell
cmake --build --preset=debug --target ImportLd51Meshes hazel-engine HazelTests Hazelnut
.\bin\Debug-windows-x86_64\Tools\ImportLd51Meshes.exe
cd build\msvc-debug; ctest -C Debug --output-on-failure
.\bin\Debug-windows-x86_64\Hazelnut\Hazelnut.exe Hazelnut\LD51Project\LD51.hzproj
```

---

## Phase N（本提交）

| 项 | 说明 |
|----|------|
| Albedo | `AssimpMeshImporter::FindAlbedoTexture()` 找出 glTF 的反照率图，`ImportLd51Meshes` 写成 `.hmaterial` |
| Prefab | 地块和道具改绑各自材质，Color 设为白，避免再乘一层纯色 |
| 斧子 | `LevelManager` 用 `sin(time) * π/2` 摆动；相位大于 0.15 时判定致命。慢动作走已经缩放过的 `ts` |
| 玩家 | `Player.gltf` 导入为蒙皮网格。Move / Teleport 两个状态。没有骨骼实体时，采样姿态直接进蒙皮矩阵 |

学习时看：

1. `AssimpMeshImporter::FindAlbedoTexture` — 怎么从材质槽里挑 Albedo，跳过 Normal / Roughness  
2. `Mesh.glsl` — `albedo = u_AlbedoColor * texture`，所以 Prefab 的 Color 要保持白色  
3. `AnimationSystem::ComputeSkinnedBoneMatrices` — `sampledPose` 在没有 BoneEntity 时代替休息姿态  
4. `PlayerBase.PlayAnimation(0)` — 状态 0 是 Move

### 验证

```powershell
cmake --build --preset=debug --target ImportLd51Meshes hazel-engine HazelTests Hazelnut
.\bin\Debug-windows-x86_64\Tools\ImportLd51Meshes.exe
ctest -C Debug --test-dir build\msvc-debug --output-on-failure
.\bin\Debug-windows-x86_64\Hazelnut\Hazelnut.exe E:\project\cherno\Hazel\Hazelnut\LD51Project\LD51.hzproj --play
```

工作目录要在 `Hazelnut.exe` 旁边。`--play` 会打开工程并进入 Play。没有这个参数时，以前的命令行路径会被丢掉，编辑器仍打开 SampleProject。

Play 后走路应播放 Move。斧子在格子上方来回摆，而不是左右平移。

### 真机上修过的四件事

1. `dotnet build` 的输出路径如果以 `\` 结尾，cmd 会把后面的引号吃掉，脚本编译失败。`FormatBuildCommand` 改用正斜杠。
2. `SC_Click` 指向的 `click.wav` 没进 LD51 资源表，AssetPack 因此要求 SoundBank，Play 直接中止。已补上 wav 和注册项。
3. `System.Drawing.Common` 不会自动进 Coral 的程序集目录。脚本工程打开 `CopyLocalLockFileAssemblies`，编译后把依赖 dll 复制到 `DotNet`。
4. Prefab Handle `2040…` 和棋盘格材质 `1940…` 都大于 `uint64` 上限。`strtoull` 会饱和成 `18446744073709551615`，于是所有地块引用变成同一个非法句柄，关卡生成为 0 块。场景和 Prefab 已改成资源表里放得进 `uint64` 的 Handle；超出范围的数字现在读成 0，并打一条警告。
5. 脚本字段里的 Prefab、蒙皮网格和动画控制器原先不进 AssetPack。Play 里 `GetAsset` 找不到容器 Prefab。补进 `Scene::GetAssetList` 之后，Prefab 自己的 Handle 又会把依赖扫描递归死。`GetAssetList` 现在记下已经走过的 Prefab。
6. 贴图打进 AssetPack 时多写了 8 字节长度，读出来的开头不是 PNG。`WriteBuffer(..., false)` 只写文件字节，`PackedSize` 就是图片大小。

玩家网格脚底在原点，身高约 0.64，所以场景里缩放是 1、高度是 0。30 根骨骼，低于着色器 100 根的上限。导入还看到第三条剪辑 `Player.001`，控制器里只用 Move（循环）和 Teleport（不循环）。

### 这次测到的时间

| 项 | 结果 |
|----|------|
| `ctest` 46 项 | 全部通过，合计 5.24s |
| 真机 `Hazelnut.exe LD51.hzproj --play` | 窗口保持打开，进入 Play，关卡生成 121 块 |
| 草地 Albedo 路径测试 | 0.08s |
| 无骨骼实体的蒙皮矩阵测试 | 0.08s |
| 12 个地块 glTF + 玩家 | 约 1s。玩家 672 顶点、30 骨、3 段动画 |

音频初始化仍是最慢的单项（0.62s），和这次无关。

---

## Phase O（后续）

- Normal / Roughness 贴图
- 玩家网格比例和朝向若和格子不齐，再按导入时打印的 bounds 微调
- Fragile / Forest 仍等 M14 Jolt

---

## 相关模块

- M9 Material — [module-09-material.md](./module-09-material.md)
- M18 Animation — [module-18-animation.md](./module-18-animation.md)
- M22 Play-from-Pack — [module-22-play-from-pack.md](./module-22-play-from-pack.md)
