# M23 — LD51 Dichotomy Shell

> 阶段 L：HazelGame glTF 网格、TextComponent OffsetY Gizmo、A–Z 字母关卡集。

---

## Phase A–K

见 git 历史：`ebca7e1` → `b10835f`。

---

## Phase L（本提交）

| 项 | 说明 |
|----|------|
| HazelGame glTF 导入 | Bridge / SpikeTile / Goal / PressurePlate / Axe / GrassTile / LavaTile |
| `ImportLd51Meshes` 工具 | `bin/.../Tools/ImportLd51Meshes.exe` |
| TextComponent Gizmo | Edit 模式选中实体：黄线 + 圆点拖拽 **OffsetY** |
| A–Z 关卡 | 26 字母 PNG；`LevelGallery` 按字母序；**N** 切换 |

### 网格来源

模型自 `HazelGame/LD51-main/Assets/Models/` 复制至 `assets/models/ld51/`，经 Assimp 导入为 `.hmesh/.hsm`。仍使用 Checkerboard 材质 + Color 着色。

### 关卡模式（index % 6）

| 模式 | 内容 |
|------|------|
| 0 | Goal 入门 |
| 1 | Plate + BridgeUpDown |
| 2 | 十字 Spikes |
| 3 | Plate + Axe + BridgeLeftRight |
| 4 | 双列 Plate + BridgeLeftRight |
| 5 | Lava + Spikes 混合 |

D / S / E 保留 Phase K 手工关卡。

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

## Phase M（后续）

- glTF 材质 / 贴图管线
- 原版 LD51 关卡 PNG 精确还原
- Player / Replicator 模型与动画

---

## 相关模块

- M22 Play-from-Pack — [module-22-play-from-pack.md](./module-22-play-from-pack.md)
