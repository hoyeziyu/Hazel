# M23 — LD51 Dichotomy Shell

> 阶段 M：用 HazelGame 原版 11×11 关卡图，并补上海洋 / 沙漠 / 致命熔岩地块。

---

## Phase A–L

见 git 历史：`ebca7e1` → `1ed2573`。

Phase L 把 Bridge、Spike、Goal、PressurePlate、Axe、Grass、Lava 的 glTF 收成 `.hmesh/.hsm`，编辑器可以拖 TextComponent 的 OffsetY，**N** 在 A–Z 间循环。当时的字母图是简化布局，不是原版谜题。

---

## Phase M（本提交）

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

## Phase N（后续）

- glTF Albedo / Normal 进 Material，不再只用 Checkerboard + Color
- Player / Replicator 模型与动画
- 原版 `AxeRotator` 的正弦摆动（现在是平移闪避）

---

## 相关模块

- M22 Play-from-Pack — [module-22-play-from-pack.md](./module-22-play-from-pack.md)
